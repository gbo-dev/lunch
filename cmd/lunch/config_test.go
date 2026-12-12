package main

import (
	"os"
	"path/filepath"
	"testing"
)

func TestPalette(t *testing.T) {
	dir := t.TempDir()
	t.Setenv("XDG_CONFIG_HOME", dir)
	defaults := readConfig().Theme.resolve()
	if defaults.Divider == defaults.Border {
		t.Fatal("divider should be softer than the border")
	}
	if err := os.Mkdir(filepath.Join(dir, "lunch"), 0700); err != nil {
		t.Fatal(err)
	}
	file := filepath.Join(dir, "lunch", "config.yaml")
	if err := os.WriteFile(file, []byte(`theme:
  background: "#ffffff"
  divider: "#505050"`), 0600); err != nil {
		t.Fatal(err)
	}
	light := readConfig().Theme.resolve()
	if light.Foreground == defaults.Foreground || light.Divider != 0xff505050 || light.Border == defaults.Border {
		t.Fatalf("light palette: %+v", light)
	}
	if light.Border != (theme{Background: 0xffffffff}).resolve().Border {
		t.Fatal("divider override changed the border")
	}
}

func TestCustomTheme(t *testing.T) {
	dir := t.TempDir()
	t.Setenv("XDG_CONFIG_HOME", dir)
	t.Setenv("XDG_STATE_HOME", dir)
	if err := os.Mkdir(filepath.Join(dir, "lunch"), 0700); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(filepath.Join(dir, "lunch", "themes.yaml"), []byte(`- name: Ocean
  background: "#102333"
  accent: "#75CFFF"
`), 0600); err != nil {
		t.Fatal(err)
	}
	if err := writeState(statePath("theme.yaml"), []byte("configured: Pine\nselected: Ocean\n")); err != nil {
		t.Fatal(err)
	}
	themes := themeOptions(themeSetting{name: "Pine"})
	if themes.options[0].Name != "Default" {
		t.Fatal("saved selection moved Default")
	}
	active := themes.current()
	if active.Name != "Ocean" || active.Colors.Background != 0xff102333 || active.Colors.Accent != 0xff75cfff {
		t.Fatalf("active theme: %+v", active)
	}
	if err := os.WriteFile(filepath.Join(dir, "lunch", "config.yaml"), []byte("theme: midnight\n"), 0600); err != nil {
		t.Fatal(err)
	}
	if got := themeOptions(readConfig().Theme).current().Name; got != "Midnight" {
		t.Fatalf("config change should override saved selection, got %s", got)
	}
}
