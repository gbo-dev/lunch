package main

import (
	"bufio"
	"os"
	"os/exec"
	"strings"
	"syscall"
)

const usageText = "Usage: lunch [--dmenu | power | --help]\n"

func fail(msg string) {
	os.Stderr.WriteString("lunch: " + msg + "\n")
	os.Exit(2)
}

func pick(items []item, prompt string, confirm bool) int {
	p := picker{items: items}
	p.filter()
	id := p.choose(prompt, confirm, nil)
	if id < 0 {
		os.Exit(1)
	}
	return id
}

func (p *picker) choose(prompt string, confirm bool, preview func(int)) int {
	for {
		if preview != nil && len(p.hits) > 0 {
			preview(p.hits[p.pos])
		}
		draw(p, prompt)
		switch k := nextKey(); k {
		case escape:
			return -1
		case accept:
			if len(p.hits) > 0 {
				return p.hits[p.pos]
			}
		default:
			if !confirm || k == up || k == down {
				p.edit(k)
			}
		}
	}
}

func dmenu(cfg config) {
	var items []item
	in := bufio.NewScanner(os.Stdin)
	in.Buffer(nil, 16<<20)
	for in.Scan() {
		items = append(items, entry(in.Text()))
	}
	if err := in.Err(); err != nil {
		fail(err.Error())
	}
	openMenu(themeOptions(cfg.Theme).current().Colors, cfg.Font)
	i := pick(items, "Search", false)
	if _, err := os.Stdout.WriteString(items[i].label + "\n"); err != nil {
		fail(err.Error())
	}
}

func power(cfg config) {
	cmd := cfg.Power
	if cmd.Lock == nil {
		cmd.Lock = []string{"swaylock", "-f"}
	}
	if cmd.Shutdown == nil {
		cmd.Shutdown = []string{"systemctl", "poweroff"}
	}
	if cmd.Reboot == nil {
		cmd.Reboot = []string{"systemctl", "reboot"}
	}
	// Only use a compositor-specific exit request inside its own session.
	if cmd.Logout == nil && os.Getenv("NIRI_SOCKET") != "" {
		cmd.Logout = []string{"niri", "msg", "action", "quit", "--skip-confirmation"}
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
	openMenu(themeOptions(cfg.Theme).current().Colors, cfg.Font)
	index := pick(items, "Power", false)
	name := items[index].label
	if name != "Lock" && pick([]item{entry("Cancel"), entry(name)}, name+"?", true) == 0 {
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
	go func() { catalog <- applications() }()
	openMenu(themes.current().Colors, cfg.Font)
	apps := <-catalog
	p := picker{items: append(apps, entry("Change Theme")), compact: cfg.Compact}
	p.filter()
	for {
		choice := p.choose("Search applications", false, nil)
		if choice < 0 {
			os.Exit(1)
		}
		if choice == len(apps) {
			if themes.changeTheme() {
				return
			}
			continue
		}
		launchApp(apps[choice].app)
		return
	}
}

func launchApp(app *desktop) {
	closeMenu()
	cmd := exec.Command("gio", "launch", app.path)
	cmd.Stdin, cmd.Stdout, cmd.Stderr = os.Stdin, os.Stdout, os.Stderr
	if err := cmd.Run(); err != nil {
		fail(err.Error())
	}
	if err := recordLaunch(app.id); err != nil {
		os.Stderr.WriteString("lunch: could not save usage: " + err.Error() + "\n")
	}
}
