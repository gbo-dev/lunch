package main

import (
	"bufio"
	"os"
	"os/exec"
	"strings"
	"syscall"
	"time"
)

const usageText = "Usage: lunch [--dmenu | power | --help]\n"

func fail(msg string) {
	os.Stderr.WriteString("lunch: " + msg + "\n")
	os.Exit(2)
}

func pick(items []item, rows int, prompt string, confirm bool) int {
	p := picker{items: items, rows: rows}
	p.filter()
	draw(&p, prompt)
	id := p.choose(prompt, confirm, nil)
	if id < 0 {
		os.Exit(1)
	}
	return id
}

func (p *picker) choose(prompt string, confirm bool, preview func(int)) int {
	// A double-click opening confirmation must not also confirm it.
	var allowClick time.Time
	keyboardConfirm := false
	if confirm {
		allowClick = time.Now().Add(400 * time.Millisecond)
	}
	for {
		first := p.first
		k := nextKey()
		changed := false
		switch {
		case k == outside:
			os.Exit(1)
		case k >= clickRow:
			pos := first + k - clickRow
			if pos < len(p.hits) && (!confirm || pos == 0 || time.Now().After(allowClick)) {
				return p.hits[pos]
			}
		case k >= hoverRow:
			pos := first + k - hoverRow
			if pos < len(p.hits) && pos != p.pos {
				keyboardConfirm = false
				p.selectRow(pos)
				changed = true
			}
		case k == escape:
			return -1
		case k == accept:
			// Pointer movement alone must never arm Enter for a power action.
			if confirm && !keyboardConfirm {
				return p.hits[0]
			}
			if len(p.hits) > 0 {
				return p.hits[p.pos]
			}
		case k == paste:
			if !confirm {
				changed = p.paste(clipboardText())
			}
		case !confirm || k == up || k == down:
			keyboardConfirm = confirm && k == down
			changed = p.edit(k)
		}
		if changed {
			if preview != nil && len(p.hits) > 0 {
				preview(p.hits[p.pos])
			}
			navigation := k == up || k == down || k == pageUp || k == pageDown || k >= hoverRow
			redraw(p, prompt, !navigation || first != p.first)
		}
	}
}

func dmenu(cfg config) {
	var labels []string
	in := bufio.NewScanner(os.Stdin)
	in.Buffer(nil, 16<<20)
	for in.Scan() {
		labels = append(labels, in.Text())
	}
	if err := in.Err(); err != nil {
		fail(err.Error())
	}
	// Wait for EOF before connecting, then prepare search keys during setup.
	ready := make(chan []item, 1)
	go func() {
		items := make([]item, len(labels))
		for i, label := range labels {
			items[i] = entry(label)
		}
		ready <- items
	}()
	openMenu(themeOptions(cfg.Theme).current().Colors, cfg)
	items := <-ready
	i := pick(items, cfg.Layout.Rows, "Search", false)
	if _, err := os.Stdout.WriteString(items[i].label + "\n"); err != nil {
		fail(err.Error())
	}
}

func power(cfg config) {
	cmd := cfg.Power
	if cmd.Shutdown == nil {
		cmd.Shutdown = []string{"systemctl", "poweroff"}
	}
	if cmd.Reboot == nil {
		cmd.Reboot = []string{"systemctl", "reboot"}
	}

	actions := []struct {
		name string
		args []string
	}{
		{"Lock", cmd.Lock}, {"Shutdown", cmd.Shutdown}, {"Reboot", cmd.Reboot}, {"Logout", cmd.Logout},
	}
	var items []item
	var available [][]string
	for _, a := range actions {
		if len(a.args) == 0 {
			continue
		}
		if _, err := exec.LookPath(a.args[0]); err != nil {
			continue
		}
		items = append(items, entry(a.name))
		available = append(available, a.args)
	}
	if len(items) == 0 {
		fail("no power commands available")
	}
	rows := cfg.Layout.Rows
	if cfg.Mouse {
		// Reserve space for both confirmation buttons even in a one-row layout.
		cfg.Layout.Rows = max(rows, 2)
	}
	openMenu(themeOptions(cfg.Theme).current().Colors, cfg)
	index := pick(items, rows, "Power", false)
	name := items[index].label
	if name != "Lock" && pick([]item{entry("Cancel"), entry(name)}, cfg.Layout.Rows, name+"?", true) == 0 {
		os.Exit(1)
	}
	run(available[index]...)
}

func run(args ...string) {
	path, err := exec.LookPath(args[0])
	if err != nil {
		fail(err.Error())
	}
	closeMenu()
	fail(syscall.Exec(path, args, os.Environ()).Error())
}

func main() {
	initLocale()
	if len(os.Args) > 2 {
		fail(strings.TrimSpace(usageText))
	}
	if len(os.Args) == 2 {
		switch os.Args[1] {
		case "--help", "-h":
			os.Stdout.WriteString(usageText)
		case "--dmenu":
			dmenu(readConfig())
		case "power":
			toggle("power")
			power(readConfig())
		default:
			fail(strings.TrimSpace(usageText))
		}
		return
	}
	toggle("apps")
	cfg := readConfig()
	themes := themeOptions(cfg.Theme)
	// Desktop discovery and the initial Wayland handshake are independent.
	catalog := make(chan []item, 1)
	go func() { catalog <- applications(cfg.Icons) }()
	openMenu(themes.current().Colors, cfg)
	const prompt = "Search applications"
	p := picker{compact: cfg.Compact, rows: cfg.Layout.Rows}
	// Map compact search immediately so the compositor can deliver input
	// while discovery finishes. Never process Enter against a partial list.
	if p.compact {
		draw(&p, prompt)
	}
	apps := <-catalog
	p.items = append(apps, entry("Change Theme"))
	p.filter()
	if !p.compact {
		draw(&p, prompt)
	}
	for {
		choice := p.choose(prompt, false, nil)
		if choice < 0 {
			os.Exit(1)
		}
		if choice == len(apps) {
			if themes.changeTheme(cfg.Layout.Rows) {
				return
			}
			draw(&p, prompt)
			continue
		}
		launchApp(apps[choice].app)
		return
	}
}

func launchApp(app *desktop) {
	closeMenu()
	launchDesktop(app.path)
	if err := recordLaunch(app.id); err != nil {
		os.Stderr.WriteString("lunch: could not save usage: " + err.Error() + "\n")
	}
}
