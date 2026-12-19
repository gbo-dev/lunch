package main

import (
	"bytes"
	"os"
	"path/filepath"
	"reflect"
	"testing"
)

func TestPalette(t *testing.T) {
	dir := t.TempDir()
	t.Setenv("XDG_CONFIG_HOME", dir)
	defaults := readConfig().Theme.resolve()
	if defaults.Divider == defaults.Border {
		t.Fatal("divider should be softer than the border")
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

func TestBackgroundSettings(t *testing.T) {
	dir := t.TempDir()
	t.Setenv("XDG_CONFIG_HOME", dir)
	defaults := readConfig().Background
	if defaults.Search != (finish{"Graphite", 45, 1}) || defaults.List != (finish{"None", 55, 1}) {
		t.Fatalf("unexpected defaults: %+v", defaults)
	}
	if err := os.WriteFile(filepath.Join(dir, "lunch", "config.yaml"), []byte(`background:
  search: {glow: 0, grain: 0}
  list: {style: Violet, grain: 0.5}
`), 0600); err != nil {
		t.Fatal(err)
	}
	got := readConfig().Background
	if got.Search != (finish{"Graphite", 0, 0}) || got.List != (finish{"Violet", 55, .5}) {
		t.Fatalf("unexpected overrides: %+v", got)
	}
}

func TestBackgroundValidation(t *testing.T) {
	for _, f := range []finish{{"Unknown", 55, 1}, {"Dusk", -1, 1}, {"Graphite", 55, 101}} {
		if f.validate() == nil {
			t.Errorf("accepted %+v", f)
		}
	}
}

func TestConfigTemplate(t *testing.T) {
	dir := t.TempDir()
	t.Setenv("XDG_CONFIG_HOME", dir)
	defaults := readConfig()
	path := filepath.Join(dir, "lunch", "config.yaml")
	data, err := os.ReadFile(path)
	if err != nil || !bytes.Equal(data, configTemplate) {
		t.Fatalf("missing or incomplete config template: %v", err)
	}
	if !reflect.DeepEqual(readConfig(), defaults) {
		t.Fatal("generated config changed defaults")
	}
	if defaults.Mouse {
		t.Fatal("mouse should be disabled by default")
	}
	if !defaults.Icons {
		t.Fatal("icons should be enabled by default")
	}
	custom := []byte("compact: true # keep this comment\nicons: false\nmouse: true\n")
	if err := os.WriteFile(path, custom, 0600); err != nil {
		t.Fatal(err)
	}
	if cfg := readConfig(); !cfg.Compact || cfg.Icons || !cfg.Mouse {
		t.Fatal("ignored existing config")
	}
	if data, err := os.ReadFile(path); err != nil || !bytes.Equal(data, custom) {
		t.Fatal("rewrote existing config")
	}
}

func TestLayout(t *testing.T) {
	dir := t.TempDir()
	t.Setenv("XDG_CONFIG_HOME", dir)
	if got := readConfig().Layout; got != (layout{680, 8, 10, 19}) {
		t.Fatalf("unexpected defaults: %+v", got)
	}
	if err := os.WriteFile(filepath.Join(dir, "lunch", "config.yaml"), []byte("layout: {rows: 1, radius: 0}\n"), 0600); err != nil {
		t.Fatal(err)
	}
	if got := readConfig().Layout; got != (layout{680, 1, 10, 0}) {
		t.Fatalf("unexpected layout: %+v", got)
	}
	for _, bad := range []layout{{0, 8, 10, 19}, {680, 0, 10, 19}, {680, 8, -1, 19}, {680, 8, 10, 100}} {
		if bad.validate() == nil {
			t.Fatalf("accepted invalid layout: %+v", bad)
		}
	}
}
