package main

import (
	"bytes"
	_ "embed"
	"errors"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"strconv"
	"strings"

	"go.yaml.in/yaml/v3"
)

type color uint32

func (c *color) UnmarshalYAML(node *yaml.Node) error {
	value := node.Value
	if node.Kind != yaml.ScalarNode || len(value) != 7 || value[0] != '#' {
		return fmt.Errorf("line %d: expected a quoted color like \"#123456\"", node.Line)
	}
	rgb, err := strconv.ParseUint(value[1:], 16, 24)
	if err != nil {
		return fmt.Errorf("line %d: invalid hex color %q, expected #RRGGBB", node.Line, value)
	}
	*c = color(rgb) | 0xff000000
	return nil
}

func (c color) mix(other color, percent uint32) color {
	result := color(0xff000000)
	for shift := 0; shift < 24; shift += 8 {
		a, b := uint32(c>>shift)&255, uint32(other>>shift)&255
		result |= color((a*(100-percent)+b*percent+50)/100) << shift
	}
	return result
}

type theme struct {
	Background, Foreground, Accent               color
	Border, Divider, Muted, Highlight, Selection color
}

func (t theme) resolve() theme {
	if t.Background == 0 {
		t.Background = 0xff0d0d0d
	}
	r, g, b := (t.Background>>16)&255, (t.Background>>8)&255, t.Background&255
	light := 299*r+587*g+114*b >= 128000
	if t.Foreground == 0 {
		t.Foreground = 0xffe6e6e6
		if light {
			t.Foreground = 0xff19191b
		}
	}
	if t.Accent == 0 {
		t.Accent = 0xff8299e6
		if light {
			t.Accent = 0xff884e40
		}
	}
	// Derive siblings independently so a local override stays local.
	for _, v := range []struct {
		dst     *color
		target  color
		percent uint32
	}{
		{&t.Border, t.Foreground, 7},
		{&t.Divider, t.Foreground, 5},
		{&t.Muted, t.Foreground, 63},
		{&t.Highlight, t.Foreground, 9},
		{&t.Selection, t.Accent, 42},
	} {
		if *v.dst == 0 {
			*v.dst = t.Background.mix(v.target, v.percent)
		}
	}
	return t
}

type themeSetting struct {
	name string
	theme
}

func (s *themeSetting) UnmarshalYAML(decode func(any) error) error {
	if err := decode(&s.name); err == nil {
		return nil
	}
	return decode(&s.theme)
}

type finish struct {
	Style       string
	Glow, Grain float64
}

type background struct {
	Search, List finish
}

func (f finish) validate() error {
	switch strings.ToLower(f.Style) {
	case "off", "none", "graphite", "dusk", "violet":
	default:
		return errors.New("style must be Off, None, Graphite, Dusk or Violet")
	}
	if !(f.Glow >= 0 && f.Glow <= 100 && f.Grain >= 0 && f.Grain <= 100) {
		return errors.New("glow and grain must be percentages from 0 to 100")
	}
	return nil
}

type layout struct {
	Width, Rows, Padding, Radius int
}

func (l layout) validate() error {
	switch {
	case l.Width < 320 || l.Width > 1600:
		return errors.New("width must be 320 to 1600")
	case l.Rows < 1 || l.Rows > 16:
		return errors.New("rows must be 1 to 16")
	case l.Padding < 6 || l.Padding > 32:
		return errors.New("padding must be 6 to 32")
	case l.Radius < 0 || l.Radius > 24:
		return errors.New("radius must be 0 to 24")
	}
	return nil
}

type powerCommands struct{ Lock, Shutdown, Reboot, Logout []string }
type config struct {
	Layout     layout
	Background background
	Compact    bool
	Mouse      bool
	Icons      bool
	Font       string
	IconTheme  string `yaml:"icon_theme"`
	Theme      themeSetting
	Power      powerCommands
}

func readConfig() config {
	cfg := config{
		Icons:  true,
		Layout: layout{Width: 680, Rows: 8, Padding: 10, Radius: 19},
		Background: background{
			Search: finish{Style: "Graphite", Glow: 45, Grain: 1},
			List:   finish{Style: "None", Glow: 55, Grain: 1},
		},
	}
	path := readYAML("config.yaml", &cfg)
	if strings.ContainsAny(cfg.IconTheme, "/\x00") || cfg.IconTheme == "." || cfg.IconTheme == ".." {
		fail(path + ": icon_theme must be a directory name, such as Adwaita")
	}
	if err := cfg.Layout.validate(); err != nil {
		fail(path + ": layout." + err.Error())
	}
	if err := cfg.Background.Search.validate(); err != nil {
		fail(path + ": background.search: " + err.Error())
	}
	if err := cfg.Background.List.validate(); err != nil {
		fail(path + ": background.list: " + err.Error())
	}
	return cfg
}

//go:embed config.yaml
var configTemplate []byte

// A read-only config directory should still allow Lunch to run with defaults.
func createConfig(path string) {
	if os.MkdirAll(filepath.Dir(path), 0700) != nil {
		return
	}
	file, err := os.OpenFile(path, os.O_WRONLY|os.O_CREATE|os.O_EXCL, 0600)
	if err != nil {
		return
	}
	defer file.Close()
	file.Write(configTemplate)
}

func readYAML(file string, dst any) string {
	dir, err := os.UserConfigDir()
	if err != nil {
		return file
	}
	path := filepath.Join(dir, "lunch", file)
	data, err := os.ReadFile(path)
	if os.IsNotExist(err) {
		if file == "config.yaml" {
			createConfig(path)
		}
		return path
	}
	if err != nil {
		fail(err.Error())
	}
	decodeYAML(path, data, dst)
	return path
}

func decodeYAML(path string, data []byte, dst any) {
	decoder := yaml.NewDecoder(bytes.NewReader(data))
	decoder.KnownFields(true)
	if err := decoder.Decode(dst); err != nil && err != io.EOF {
		fail(path + ": " + err.Error())
	}
	if decoder.Decode(new(any)) != io.EOF {
		fail(path + ": expected a single YAML document")
	}
}
