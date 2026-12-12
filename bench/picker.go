package main

// #include "ui.h"
import "C"
import (
	"syscall"
	"unsafe"
)

func matches(row, query []byte) bool {
	for i := 0; i+len(query) <= len(row); i++ {
		j := 0
		for j < len(query) && row[i+j]|32 == query[j]|32 {
			j++
		}
		if j == len(query) {
			return true
		}
	}
	return false
}
func draw(i int, b []byte, selected int) {
	C.line(C.int(i), (*C.char)(unsafe.Pointer(unsafe.SliceData(b))), C.int(len(b)), C.int(selected))
}

var data [1 << 20]byte

func main() {
	n := 0
	for {
		count, err := syscall.Read(0, data[n:])
		if err != nil {
			syscall.Exit(2)
		}
		if count == 0 {
			break
		}
		n += count
		if n == len(data) {
			syscall.Exit(2)
		}
	}
	rows := make([][]byte, 0, 10000)
	start := 0
	for i, c := range data[:n] {
		if c == 10 {
			if len(rows) == cap(rows) {
				syscall.Exit(2)
			}
			rows = append(rows, data[start:i])
			start = i + 1
		}
	}
	if start != n {
		syscall.Exit(2)
	}
	query := make([]byte, 0, 64)
	hits := make([]int, 0, len(rows))
	C.open_menu()
	pos := 0
	dirty := true
	for {
		if dirty {
			hits = hits[:0]
			for i, row := range rows {
				if matches(row, query) {
					hits = append(hits, i)
				}
			}
			pos = 0
			dirty = false
		}
		draw(0, query, 0)
		first := max(0, pos-7)
		for i := first; i < min(first+8, len(hits)); i++ {
			selected := 0
			if i == pos {
				selected = 1
			}
			draw(i-first+1, rows[hits[i]], selected)
		}
		C.present()
		key := int(C.next_key())
		switch {
		case key == 0xff1b:
			syscall.Exit(1)
		case key == 0xff0d && len(hits) > 0:
			row := rows[hits[pos]]
			if _, err := syscall.Write(1, row[:len(row)+1]); err != nil {
				syscall.Exit(2)
			}
			return
		case key == 0xff52 && pos > 0:
			pos--
		case key == 0xff54 && pos+1 < len(hits):
			pos++
		case key == 0xff08 && len(query) > 0:
			query = query[:len(query)-1]
			dirty = true
		case key >= 32 && key <= 126 && len(query) < cap(query):
			query = append(query, byte(key))
			dirty = true
		}
	}
}
