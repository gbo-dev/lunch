package main

/*
#cgo pkg-config: wayland-client xkbcommon pixman-1 gio-unix-2.0 libpng
#cgo LDFLAGS: -lfcft -lresvg -lm
#include "ui.h"
#include "icons.h"
#include <locale.h>
#include <stdlib.h>
static void init_locale(void) { setlocale(LC_ALL, ""); }
#include <xkbcommon/xkbcommon-keysyms.h>
*/
import "C"
import (
	"slices"
	"strings"
	"unicode/utf8"
	"unsafe"
)

// Printable input is a Unicode scalar. Editing commands use negative keysyms.
const (
	hoverRow       = C.HOVER_ROW
	clickRow       = C.CLICK_ROW
	outside        = C.OUTSIDE
	escape         = -C.XKB_KEY_Escape
	accept         = -C.XKB_KEY_Return
	up             = -C.XKB_KEY_Up
	down           = -C.XKB_KEY_Down
	left           = -C.XKB_KEY_Left
	right          = -C.XKB_KEY_Right
	wordLeft       = -C.WORD_LEFT
	wordRight      = -C.WORD_RIGHT
	deleteNextWord = -C.DELETE_NEXT_WORD
	deleteWord     = -C.DELETE_WORD
	backspace      = -C.XKB_KEY_BackSpace
	deleteKey      = -C.XKB_KEY_Delete
	home           = -C.XKB_KEY_Home
	end            = -C.XKB_KEY_End
	paste          = -C.XKB_KEY_XF86Paste
	selectAll      = -C.XKB_KEY_Select
	shiftMask      = C.SHIFT_MASK
	clearQuery     = -C.XKB_KEY_Clear
	pageUp         = -C.XKB_KEY_Page_Up
	pageDown       = -C.XKB_KEY_Page_Down
)

type desktop struct {
	path, id string
	score    float64
	icon     *C.char
}

func applications(icons bool) []item {
	var enabled C.int
	if icons {
		enabled = 1
	}
	scores := usageScores()
	var items []item
	for a := C.applications(enabled); a != nil; a = C.next_application(a) {
		it := entry(C.GoString(a.name))
		it.keywords = strings.ToLower(C.GoString(a.keywords))
		id := C.GoString(a.id)
		it.app = &desktop{path: C.GoString(a.path), icon: a.icon, id: id, score: scores[id]}
		items = append(items, it)
	}
	slices.SortFunc(items, func(a, b item) int {
		if a.app.score > b.app.score {
			return -1
		}
		if a.app.score < b.app.score {
			return 1
		}
		if c := strings.Compare(a.folded, b.folded); c != 0 {
			return c
		}
		return strings.Compare(a.app.path, b.app.path)
	})
	return items
}

func launchDesktop(path string) {
	file := C.CString(path)
	C.launch_application(file)
	C.free(unsafe.Pointer(file))
}

func toggle(mode string) {
	name := C.CString(mode)
	C.toggle_menu(name)
	C.free(unsafe.Pointer(name))
}
func initLocale() { C.init_locale() }
func fontPattern(family string) string {
	family = strings.TrimSpace(family)
	switch {
	case family == "":
		return "Inter,sans-serif"
	case strings.EqualFold(family, ".System"), strings.EqualFold(family, "sans-serif"):
		return "sans-serif"
	}
	// Escape Fontconfig separators so a family cannot override size or weight.
	var pattern strings.Builder
	for _, r := range family {
		if strings.ContainsRune(`\-:,`, r) {
			pattern.WriteByte('\\')
		}
		pattern.WriteRune(r)
	}
	pattern.WriteString(",sans-serif")
	return pattern.String()
}

func (f finish) native() C.finish {
	result := C.finish{grain: C.float(f.Grain / 100)}
	switch strings.ToLower(f.Style) {
	case "off":
		return C.finish{}
	case "graphite":
		result.style, result.glow = C.GRAPHITE, C.float(.035*f.Glow/100)
	case "dusk":
		result.style, result.glow = C.DUSK, C.float(.105*f.Glow/100)
	case "violet":
		result.style, result.glow = C.VIOLET, C.float(.095*f.Glow/100)
	}
	return result
}

func openMenu(t theme, cfg config) {
	if cfg.Icons && cfg.IconTheme != "" {
		theme := C.CString(cfg.IconTheme)
		C.set_icon_theme(theme)
		C.free(unsafe.Pointer(theme))
	}
	name := C.CString(fontPattern(cfg.Font))
	l := cfg.Layout
	C.open_menu(name, cfg.Background.Search.native(), cfg.Background.List.native(), C.layout{
		width: C.int(l.Width), rows: C.int(l.Rows), padding: C.int(l.Padding), radius: C.int(l.Radius),
	}, C.bool(cfg.Mouse))
	C.free(unsafe.Pointer(name))
	applyTheme(t)
}

func applyTheme(t theme) {
	t = t.resolve()
	C.apply_palette(C.palette{
		background: C.uint32_t(t.Background), foreground: C.uint32_t(t.Foreground), accent: C.uint32_t(t.Accent),
		border: C.uint32_t(t.Border), divider: C.uint32_t(t.Divider), muted: C.uint32_t(t.Muted),
		highlight: C.uint32_t(t.Highlight), selection: C.uint32_t(t.Selection),
		keycap: C.uint32_t(t.Highlight.mix(t.Foreground, 10)), symbol: C.uint32_t(t.Highlight.mix(t.Foreground, 86)),
	})
}
func closeMenu()   { C.close_menu() }
func nextKey() int { return int(C.next_key()) }
func text(row int, runes []rune, cursor, anchor, selected, muted int, icon *C.char) {
	C.draw_text(C.int(row), (*C.uint32_t)(unsafe.Pointer(unsafe.SliceData(runes))), C.int(len(runes)), C.int(cursor), C.int(anchor), C.int(selected), C.int(muted), icon)
}
func draw(p *picker, prompt string) { redraw(p, prompt, true) }
func redraw(p *picker, prompt string, remap bool) {
	n := min(p.rows, len(p.hits)-p.first)
	noResults := n == 0 && !p.collapsed()
	rows := n
	if noResults {
		rows = 1
	}
	C.begin(C.int(rows))
	if len(p.query) == 0 {
		text(0, []rune(prompt), 0, 0, 0, 1, nil)
	} else {
		text(0, p.query, p.cursor, p.anchor, 0, 0, nil)
	}
	if noResults {
		text(1, []rune("No results"), -1, -1, 0, 1, nil)
	}
	for row, id := range p.hits[p.first : p.first+n] {
		it := p.items[id]
		var icon *C.char
		if it.app != nil {
			icon = it.app.icon
		}
		sel := 0
		if row+p.first == p.pos {
			sel = 1
		}
		text(row+1, []rune(displayLabel(it.label)), -1, -1, sel, 0, icon)
	}
	var reset C.int
	if remap {
		reset = 1
	}
	C.present(reset)
}

// Limit shaping work without splitting a multibyte character. Keep the
// original label intact for matching and dmenu output.
func displayLabel(label string) string {
	const limit = 1024
	if len(label) <= limit {
		return label
	}
	end := limit
	for end > 0 && !utf8.RuneStart(label[end]) {
		end--
	}
	return label[:end]
}

func clipboardText() string {
	var data [16<<10 + 1]byte
	n := C.paste_clipboard((*C.char)(unsafe.Pointer(&data[0])), C.int(len(data)))
	return string(data[:n])
}
