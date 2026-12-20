# Using Lunch

[Install](install.md) · [Shortcuts](#shortcuts) · [Settings](#settings) · [Themes](#themes) · [Power](#power) · [Dmenu](#dmenu)

| Command | Action |
| --- | --- |
| `lunch` | Toggle app search |
| `lunch power` | Toggle the power menu |
| `lunch --dmenu` | Pick a line from standard input |
| `lunch -h` or `lunch --help` | Show usage |

Search by name, initials (`vsc` for Visual Studio Code), keyword or executable.
Match quality comes first. Usage breaks ties and sets the order before you type.
To reset ranking, remove `~/.local/state/lunch/usage.json`.

## Shortcuts

Example bindings for niri in `~/.config/niri/config.kdl`

```kdl
binds {
    Mod+Space repeat=false { spawn "lunch"; }
    Mod+Shift+Escape repeat=false { spawn "lunch" "power"; }
}
```

Use the full path if `lunch` is outside your compositor’s `PATH`.

| Keys | Action |
| --- | --- |
| Enter / Escape | Accept / cancel |
| ↓ / ↑ or Ctrl+N / Ctrl+P | Next / previous result |
| Page Up / Page Down | Move by a page |
| ← / → or Home / End | Move by character or jump to either end |
| Ctrl+← / → | Move by word |
| Shift + movement / Ctrl+A | Extend selection / select all |
| Ctrl+V | Paste the first line (up to 16 KiB) |
| Backspace / Delete | Delete backward / forward |
| Ctrl+Backspace or Ctrl+W / Ctrl+Delete | Delete previous / next word |
| Ctrl+U | Clear search |

## Settings

Edit [`~/.config/lunch/config.yaml`](../cmd/lunch/config.yaml) and reopen Lunch.
Lunch creates a commented template on first launch. Set only what you want to change.

| Setting | Default | Options |
| --- | --- | --- |
| `mouse` | `false` | Set to `true` for mouse support |
| `compact` | `false` | Start with just the search field. Press ↓ to show all apps |
| `icons` | `true` | Show app icons (PNG and SVG) |
| `icon_theme` | `""` | Follow desktop settings or name an installed theme such as `Adwaita` |
| `font` | `Inter` | Installed family or `.System` for system sans-serif |
| [`theme`](#themes) | `Default` | Preset or custom colors |
| [`layout`](#layout) | 680 wide, 8 rows | Size, spacing and corners |
| [`background`](#background) | Graphite search, grain-only list | Style, glow and grain |
| [`power`](#power) | Shutdown and Reboot | Add, replace or hide commands |

Paths follow `XDG_CONFIG_HOME` and `XDG_STATE_HOME`.

### Layout

```yaml
layout:
  width: 680   # 320 to 1600
  rows: 8      # 1 to 16, also the page size
  padding: 10  # 6 to 32
  radius: 19   # 0 to 24, 0 for square corners
```

### Background

```yaml
background:
  search: {style: Graphite, glow: 45, grain: 1}
  list: {style: None, glow: 55, grain: 1}
```

Choose `Graphite`, `Dusk`, `Violet`, `None` (grain only) or `Off` (plain).
Glow and grain take percentages from 0 to 100, including fractions.

## Themes

Search for **Change Theme** to preview presets. Enter saves your choice
without editing `config.yaml`. Escape restores your previous theme and search.
The saved choice applies until you change the configured theme name.

```yaml
theme: Deep Blue  # Default, Midnight, Pine, Deep Blue or Violet
```

For custom colors, replace the name with a palette. Lunch fills in omitted colors.

```yaml
theme:
  background: "#102333"
  foreground: "#E2ECF4"
  accent: "#75CFFF"     # Caret
  border: "#203342"
  divider: "#1B2D3D"
  muted: "#96A9B8"      # Hints
  highlight: "#233748"  # Active row
  selection: "#315979"  # Selected text
```

To add presets, create `themes.yaml` beside `config.yaml`. Use unique names
other than `Configured` and the built-in names.

```yaml
- name: Ocean
  background: "#102333"
  accent: "#75CFFF"
```

## Power

**Lock runs immediately.** Shutdown, Reboot and Logout require confirmation
(↓ then Enter).

```yaml
power:
  lock: []     # Enable with [swaylock]
  shutdown: [systemctl, poweroff]
  reboot: [systemctl, reboot]
  logout: []   # Enable with [niri, msg, action, quit]
```

Use one list item per argument. Lunch skips shell expansion and hides
actions with missing executables or empty lists.

## Dmenu

```sh
fc-list --format='%{family[0]}\n' | sort -u | lunch --dmenu
```

Lunch reads until EOF, then prints the chosen line. Keep each line under
16 MiB. Exit codes are 0 for selection, 1 for cancellation (no output)
and 2 for errors.
