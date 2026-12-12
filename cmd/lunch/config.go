package main

import (
	"bytes"
	"errors"
	"io"
	"os"
	"path/filepath"
	"strconv"

	"go.yaml.in/yaml/v3"
)

type color uint32

func (c *color) UnmarshalYAML(node *yaml.Node) error {
	value := node.Value
	if node.Kind != yaml.ScalarNode || len(value) != 7 || value[0] != '#' {
		return errors.New("expected a color in #RRGGBB format")
	}
	rgb, err := strconv.ParseUint(value[1:], 16, 24)
	if err != nil {
		return err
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

type powerCommands struct{ Lock, Shutdown, Reboot, Logout []string }
type config struct {
	Compact bool
	Font    string
	Theme   themeSetting
	Power   powerCommands
}

func readConfig() config {
	var cfg config
	readYAML("config.yaml", &cfg)
	return cfg
}

func readYAML(file string, dst any) {
	dir, err := os.UserConfigDir()
	if err != nil {
		return
	}
	path := filepath.Join(dir, "lunch", file)
	data, err := os.ReadFile(path)
	if os.IsNotExist(err) {
		return
	}
	if err != nil {
		fail(err.Error())
	}
	decodeYAML(path, data, dst)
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
