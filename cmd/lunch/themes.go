package main

import (
	_ "embed"
	"os"
	"path/filepath"
	"strings"

	"go.yaml.in/yaml/v3"
)

//go:embed themes.yaml
var bundledThemes []byte

type namedTheme struct {
	Name   string
	Colors theme `yaml:",inline"`
}

type themeChoice struct {
	Configured string
	Selected   string
}

type themeList struct {
	options    []namedTheme
	active     int
	configured string
}

func (l themeList) current() namedTheme { return l.options[l.active] }

func themeOptions(setting themeSetting) themeList {
	indexes := map[string]int{"default": 0}
	options := []namedTheme{{Name: "Default"}}
	active := 0
	if setting.theme != (theme{}) {
		options = append(options, namedTheme{"Configured", setting.theme})
		indexes["configured"] = 1
		active = 1
	}
	var presets, custom []namedTheme
	decodeYAML("bundled themes", bundledThemes, &presets)
	readYAML("themes.yaml", &custom)
	for _, t := range append(presets, custom...) {
		key := strings.ToLower(t.Name)
		if _, exists := indexes[key]; exists || key == "configured" || key == "" || key != strings.TrimSpace(key) || strings.ContainsAny(key, "\r\n") {
			fail("themes.yaml: invalid, reserved or duplicate theme name: " + t.Name)
		}
		indexes[key] = len(options)
		options = append(options, t)
	}
	if setting.name != "" {
		i, ok := indexes[strings.ToLower(setting.name)]
		if !ok {
			fail("config.yaml: unknown theme: " + setting.name)
		}
		active = i
	}
	// A picker selection belongs to the configured theme it was made against.
	var saved themeChoice
	if data, err := os.ReadFile(statePath("theme.yaml")); err == nil && yaml.Unmarshal(data, &saved) == nil && saved.Configured == setting.name {
		if i, ok := indexes[strings.ToLower(saved.Selected)]; ok && options[i].Name == saved.Selected {
			active = i
		}
	}
	return themeList{options, active, setting.name}
}

func (l themeList) changeTheme(rows int) bool {
	options := l.options
	p := picker{rows: rows}
	for _, t := range options {
		p.items = append(p.items, entry(t.Name))
	}
	p.filter()
	p.selectRow(l.active)
	active := l.active
	draw(&p, "Change Theme")
	choice := p.choose("Change Theme", false, func(i int) {
		if active != i {
			applyTheme(options[i].Colors)
			active = i
		}
	})
	if choice < 0 {
		applyTheme(l.current().Colors)
		return false
	}
	path := statePath("theme.yaml")
	if path == "" {
		fail("no XDG state directory available")
	}
	if err := os.MkdirAll(filepath.Dir(path), 0700); err != nil {
		fail(err.Error())
	}
	data, err := yaml.Marshal(themeChoice{Configured: l.configured, Selected: options[choice].Name})
	if err != nil {
		fail(err.Error())
	}
	if err := writeState(path, data); err != nil {
		fail(err.Error())
	}
	return true
}
