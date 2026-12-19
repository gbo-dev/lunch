package main

import (
	"slices"
	"strings"
	"unicode"
	"unicode/utf8"
)

type item struct {
	label, folded, keywords string
	app                     *desktop
}

func entry(name string) item { return item{label: name, folded: strings.ToLower(name)} }

const (
	exactMatch = iota
	prefixMatch
	wordMatch
	initialsMatch
	subsequenceMatch
	metadataMatch
)

func rank(text, query string) int {
	if query == "" || text == query {
		return exactMatch
	}
	if strings.HasPrefix(text, query) {
		return prefixMatch
	}
	rest := query
	next, width := utf8.DecodeRuneInString(rest)
	boundary := true
	for i, r := range text {
		if boundary && strings.HasPrefix(text[i:], query) {
			return wordMatch
		}
		boundary = !unicode.IsLetter(r) && !unicode.IsNumber(r)
		if r == next && width > 0 {
			rest = rest[width:]
			next, width = utf8.DecodeRuneInString(rest)
		}
	}
	if rest == "" {
		return subsequenceMatch
	}
	return -1
}

// Only promote consecutive word initials in application names. Dmenu
// keeps its original order for equally ranked subsequences.
func initials(text, query string) bool {
	boundary := true
	for _, r := range text {
		if !unicode.IsLetter(r) && !unicode.IsNumber(r) {
			boundary = true
			continue
		}
		if boundary {
			first, width := utf8.DecodeRuneInString(query)
			if r != first {
				return false
			}
			query = query[width:]
			if query == "" {
				return true
			}
			boundary = false
		}
	}
	return false
}

type picker struct {
	rows                       int
	compact                    bool
	items                      []item
	query                      []rune
	cursor, anchor, pos, first int
	hits                       []int
	buckets                    [metadataMatch + 1][]int
}

func (p *picker) collapsed() bool {
	return p.compact && len(p.query) == 0 && len(p.hits) == 0
}

func (p *picker) showAll() {
	if cap(p.hits) < len(p.items) {
		p.hits = make([]int, 0, len(p.items))
	}
	for i := range p.items {
		p.hits = append(p.hits, i)
	}
}

func (p *picker) filter() {
	p.pos, p.first = 0, 0
	p.hits = p.hits[:0]
	if len(p.query) == 0 {
		if !p.compact {
			p.showAll()
		}
		return
	}
	q := strings.ToLower(string(p.query))
	for k := range p.buckets {
		p.buckets[k] = p.buckets[k][:0]
	}
	for i, it := range p.items {
		k := rank(it.folded, q)
		if k == subsequenceMatch && it.app != nil && initials(it.folded, q) {
			k = initialsMatch
		}
		if k < 0 && it.keywords != "" && strings.Contains(it.keywords, q) {
			k = metadataMatch
		}
		if k >= 0 {
			p.buckets[k] = append(p.buckets[k], i)
		}
	}
	for _, b := range p.buckets {
		p.hits = append(p.hits, b...)
	}
}

func (p *picker) selectRow(row int) {
	p.pos = max(0, min(len(p.hits)-1, row))
	p.first = max(p.pos-p.rows+1, min(p.first, p.pos))
}

func (p *picker) selection() (int, int) {
	return min(p.cursor, p.anchor), max(p.cursor, p.anchor)
}

func wordChar(r rune) bool {
	return unicode.IsLetter(r) || unicode.IsNumber(r) || unicode.IsMark(r) || r == '_'
}

// Move past whitespace and one word or punctuation run in either direction.
func (p *picker) wordBoundary(step int) int {
	pos := p.cursor
	offset := min(step, 0)
	started, word := false, false
	for i := pos + offset; i >= 0 && i < len(p.query); i += step {
		r := p.query[i]
		if started {
			if unicode.IsSpace(r) || wordChar(r) != word {
				break
			}
		} else if !unicode.IsSpace(r) {
			started, word = true, wordChar(r)
		}
		pos += step
	}
	return pos
}

func (p *picker) edit(key int) bool {
	cursor, anchor := p.cursor, p.anchor
	extend := key < -shiftMask
	if extend {
		key += shiftMask
	}
	lo, hi := p.selection()
	switch key {
	case selectAll:
		p.anchor, p.cursor = 0, len(p.query)
		return cursor != p.cursor || anchor != p.anchor
	case left, right, wordLeft, wordRight, home, end:
		switch key {
		case left:
			p.cursor = max(0, p.cursor-1)
			if !extend && lo != hi {
				p.cursor = lo
			}
		case right:
			p.cursor = min(len(p.query), p.cursor+1)
			if !extend && lo != hi {
				p.cursor = hi
			}
		case wordLeft:
			p.cursor = p.wordBoundary(-1)
		case wordRight:
			p.cursor = p.wordBoundary(1)
		case home:
			p.cursor = 0
		case end:
			p.cursor = len(p.query)
		}
		if !extend {
			p.anchor = p.cursor
		}
		return cursor != p.cursor || anchor != p.anchor
	case up, down, pageUp, pageDown:
		if p.collapsed() && (key == down || key == pageDown) {
			p.showAll()
			return len(p.hits) > 0
		}
		delta := 1
		if key == pageUp || key == pageDown {
			delta = p.rows
		}
		if key == up || key == pageUp {
			delta = -delta
		}
		pos := p.pos
		p.selectRow(p.pos + delta)
		return pos != p.pos
	case clearQuery:
		lo, hi = 0, len(p.query)
	case deleteWord:
		if lo == hi {
			lo = p.wordBoundary(-1)
		}
	case deleteNextWord:
		if lo == hi {
			hi = p.wordBoundary(1)
		}
	case backspace:
		if lo == hi {
			lo = max(0, lo-1)
		}
	case deleteKey:
		if lo == hi {
			hi = min(len(p.query), hi+1)
		}
	default:
		if key < 32 || !unicode.IsPrint(rune(key)) {
			return false
		}
	}
	if lo == hi && key < 0 {
		return false
	}
	if key >= 0 {
		return p.replace(lo, hi, []rune{rune(key)})
	}
	return p.replace(lo, hi, nil)
}

func (p *picker) paste(text string) bool {
	line, _, _ := strings.Cut(text, "\n")
	runes := []rune(line)
	runes = slices.DeleteFunc(runes, func(r rune) bool { return !unicode.IsPrint(r) })
	if len(runes) == 0 {
		return false
	}
	lo, hi := p.selection()
	return p.replace(lo, hi, runes)
}

func (p *picker) replace(lo, hi int, text []rune) bool {
	p.query = slices.Replace(p.query, lo, hi, text...)
	p.cursor = lo + len(text)
	p.anchor = p.cursor
	p.filter()
	return true
}
