package main

import (
	"slices"
	"strings"
	"testing"
)

func TestSearchOrder(t *testing.T) {
	p := picker{items: []item{
		entry("Tearoom"), entry("Terminal"), entry("New terminal"),
		entry("Term"), entry("Terminal"), entry("Calculator"),
	}}
	for _, r := range "teRM" {
		p.edit(int(r))
	}
	// The exact name comes first. Identical prefixes retain their source IDs.
	if !slices.Equal(p.hits, []int{3, 1, 4, 2, 0}) {
		t.Fatalf("ranked choices %v", p.hits)
	}
}

func TestEditAfterScrolling(t *testing.T) {
	p := picker{rows: 3, items: []item{entry("Blåbär")}}
	for i := 0; i < 15; i++ {
		p.items = append(p.items, entry("Blueberry"))
	}
	p.filter()
	p.edit(pageDown)
	if p.hits[p.pos] != 3 || p.first != 1 {
		t.Fatal("expected second page")
	}
	for _, key := range []int{'Å', 'x'} {
		p.edit(key)
	}
	if len(p.hits) != 0 {
		t.Fatal("stale selection on empty results")
	}
	p.edit(backspace)
	if len(p.hits) != 1 || p.hits[p.pos] != 0 || p.first != 0 {
		t.Fatal("edited result should be visible and selected")
	}
	p.edit(left)
	p.edit(deleteKey)
	if len(p.hits) != len(p.items) {
		t.Fatal("deleting the accented character should restore the list")
	}
}

func TestQuerySelection(t *testing.T) {
	for _, k := range []int{deleteKey, backspace, 'b'} {
		p := picker{items: []item{entry("Blå"), entry("Apple")}}
		for _, r := range "å🍊" {
			p.edit(int(r))
		}
		p.edit(selectAll)
		if lo, hi := p.selection(); lo != 0 || hi != 2 {
			t.Fatal("expected whole query")
		}
		p.edit(k)
		if k == 'b' {
			if string(p.query) != "b" || !slices.Equal(p.hits, []int{0}) {
				t.Fatal("replacement did not refilter")
			}
		} else if len(p.query) != 0 || len(p.hits) != 2 {
			t.Fatal("clearing selection should restore both rows")
		}
	}
	p := picker{}
	for _, r := range "abc" {
		p.edit(int(r))
	}
	p.edit(left - shiftMask)
	p.edit(left - shiftMask)
	p.edit('X')
	if string(p.query) != "aX" {
		t.Fatal("partial selection replacement")
	}
	p.edit(selectAll)
	p.edit(left)
	p.edit('Y')
	if string(p.query) != "YaX" {
		t.Fatal("left should collapse to start")
	}
}

func TestDeleteWord(t *testing.T) {
	for _, tc := range []struct {
		input          string
		cursor, anchor int
		want           string
	}{
		{"", 0, 0, ""},
		{"  ", 2, 2, ""},
		{"åäö café  ", 10, 10, "åäö "},
		{"one two three", 7, 7, "one  three"},
		{"foo/bar", 7, 7, "foo/"},
		{"foo/", 4, 4, "foo"},
		{"x a_b", 5, 5, "x "},
		{"word", 3, 1, "wd"},
	} {
		p := picker{query: []rune(tc.input), cursor: tc.cursor, anchor: tc.anchor}
		p.edit(deleteWord)
		if string(p.query) != tc.want || p.anchor != p.cursor {
			t.Errorf("%q became %q, want %q", tc.input, p.query, tc.want)
		}
	}
}

func TestWordNavigation(t *testing.T) {
	p := picker{query: []rune("åäö  foo/bar")}
	for _, want := range []int{3, 8, 9, 12, 12} {
		p.edit(wordRight)
		if p.cursor != want || p.anchor != want {
			t.Fatalf("right: got %d, want %d", p.cursor, want)
		}
	}
	p.edit(wordLeft - shiftMask)
	p.edit('X')
	if string(p.query) != "åäö  foo/X" {
		t.Fatal("expected to replace only the last word")
	}
	for _, want := range []int{9, 8, 5, 0, 0} {
		p.edit(wordLeft)
		if p.cursor != want || p.anchor != want {
			t.Fatalf("left: got %d, want %d", p.cursor, want)
		}
	}
}

func TestDeleteNextWord(t *testing.T) {
	for _, tc := range []struct {
		input          string
		cursor, anchor int
		want           string
	}{
		{"", 0, 0, ""},
		{"one   två 🍊", 3, 3, "one 🍊"},
		{"foo/bar", 3, 3, "foobar"},
		{"word", 4, 4, "word"},
		{"word", 1, 3, "wd"},
		{"word", 3, 1, "wd"},
	} {
		p := picker{query: []rune(tc.input), cursor: tc.cursor, anchor: tc.anchor}
		p.edit(deleteNextWord)
		if string(p.query) != tc.want || p.anchor != p.cursor {
			t.Errorf("%q became %q, want %q", tc.input, p.query, tc.want)
		}
	}
}

func TestRedrawOnlyOnChange(t *testing.T) {
	p := picker{rows: 8, compact: true, items: []item{entry("Alpha")}}
	for _, step := range []struct {
		key     int
		changed bool
	}{
		{up, false}, {down, true}, {down, false}, {backspace, false},
		{'a', true}, {right, false}, {selectAll, true}, {selectAll, false},
		{'b', true}, {backspace, true}, {clearQuery, false},
	} {
		if p.edit(step.key) != step.changed {
			t.Fatalf("key %d: expected changed=%t", step.key, step.changed)
		}
	}
}

func TestPaste(t *testing.T) {
	p := picker{query: []rune("Br"), cursor: 1, anchor: 1, items: []item{entry("Blåbär")}}
	if !p.paste("låbä\r\nignore") || string(p.query) != "Blåbär" || p.cursor != 5 || len(p.hits) != 1 {
		t.Fatal("paste should insert one line at the caret and refilter")
	}
	p.edit(selectAll)
	if p.paste("") || !p.paste("🍇") || string(p.query) != "🍇" || p.cursor != 1 || p.anchor != 1 || len(p.hits) != 0 {
		t.Fatal("paste should replace the selection without accepting stale results")
	}
}

func TestAppInitialsAndMetadata(t *testing.T) {
	// Catalog order represents descending usage.
	items := []item{entry("Editor"), entry("Video Scanner"), entry("Visual Studio Code"), entry("VSCodium")}
	items[0].keywords = "vsc"
	for i := range items {
		items[i].app = &desktop{}
	}
	p := picker{items: items, query: []rune("VSC")}
	p.filter()
	if !slices.Equal(p.hits, []int{3, 2, 1, 0}) {
		t.Fatalf("app order %v", p.hits)
	}
	p.items = []item{entry("Video Scanner"), entry("Visual Studio Code")}
	p.filter()
	if !slices.Equal(p.hits, []int{0, 1}) {
		t.Fatalf("dmenu order %v", p.hits)
	}
}

func TestDisplayLabel(t *testing.T) {
	prefix := strings.Repeat("a", 1023)
	if displayLabel(prefix+"🍇") != prefix || displayLabel(prefix+"b🍇") != prefix+"b" {
		t.Fatal("label cutoff split a character or dropped a complete one")
	}
}
