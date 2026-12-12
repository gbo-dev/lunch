package main

import (
	"os"
	"path/filepath"
	"testing"
)

func TestHistoryLocationAndDecay(t *testing.T) {
	home := t.TempDir()
	t.Setenv("HOME", home)
	t.Setenv("XDG_STATE_HOME", "relative")
	if err := recordLaunch("one.desktop"); err != nil {
		t.Fatal(err)
	}
	info, err := os.Stat(filepath.Join(home, ".local/state/lunch/usage.json"))
	if err != nil {
		t.Fatal(err)
	}
	if info.Mode().Perm()&0077 != 0 {
		t.Fatal("usage file must be private")
	}
	dir := t.TempDir()
	t.Setenv("XDG_STATE_HOME", dir)
	if err := recordLaunch("two.desktop"); err != nil {
		t.Fatal(err)
	}
	entries, err := loadUsage(filepath.Join(dir, "lunch/usage.json"))
	if err != nil {
		t.Fatal(err)
	}
	u := entries["two.desktop"]
	if len(entries) != 1 || u.weight(u.Last+14*86400) != .5 {
		t.Fatal("expected a single launch with a two-week half-life")
	}
}
