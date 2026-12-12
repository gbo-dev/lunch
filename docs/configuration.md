# Configuration

Edit `~/.config/lunch/config.yaml` and reopen Lunch. All settings are optional.

```yaml
theme: Midnight
font: SF Pro Text
compact: true
```

| Setting | Default | Options |
| --- | --- | --- |
| `theme` | `Default` | A theme name or [inline colors](#inline-colors) |
| `font` | `Inter` | Any family or `.System` for system sans-serif, also used for missing fonts |
| `compact` | `false` | `true` opens app search with only the input field |

In compact mode, type to search or press ↓ or Ctrl+N to show all apps.
Clearing the query hides the list. Enter only activates visible results.

## Themes

Search for **Change Theme**. Use ↑ and ↓ to preview, Enter to save or Escape
to restore the previous theme and search.

### By name

```yaml
theme: Deep Blue  # Default, Midnight, Pine, Deep Blue or Violet
```

### Inline colors

Lunch derives the other colors from the background. Quote hex values.

```yaml
theme:
  background: "#102333"
```

Override any combination of colors. Inline themes appear as **Configured**.

```yaml
theme:
  background: "#102333"
  foreground: "#E2ECF4"
  accent: "#75CFFF"     # Caret
  border: "#203342"
  divider: "#1B2D3D"
  muted: "#96A9B8"      # Hints
  highlight: "#233748"  # Active row
  selection: "#315979"  # Selected text background
```

### Custom presets

Add `themes.yaml` beside `config.yaml` to make palettes available in **Change Theme**.

```yaml
- name: Ocean
  background: "#102333"
  accent: "#75CFFF"
- name: Ember
  background: "#201918"
  accent: "#ECA487"
```

Use unique names. Default, Configured and the [bundled names](../cmd/lunch/themes.yaml)
are reserved. Select a preset in `config.yaml` or through the picker.

```yaml
theme: Ocean
```

The picker saves your choice in `~/.local/state/lunch/theme.yaml` until the
configured theme name changes. Lunch respects `XDG_CONFIG_HOME` and `XDG_STATE_HOME`.

## Power menu

```yaml
power:
  lock: [swaylock, -f]
  shutdown: [systemctl, poweroff]
  reboot: [systemctl, reboot]
  logout: []  # Hide this action
```

Use one list item per argument. No shell expansion. Missing commands are hidden.
Lock runs immediately. Confirm other actions with ↓ then Enter.

The first three commands are defaults. If omitted, logout runs
`niri msg action quit --skip-confirmation` when `NIRI_SOCKET` is set and is hidden elsewhere.
