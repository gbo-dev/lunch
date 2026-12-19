# Configuration

On first launch, Lunch creates [a commented template](../cmd/lunch/config.yaml)
at `~/.config/lunch/config.yaml` if the file is missing and the directory is
writable. Existing files are left untouched. Uncomment the settings you want
and reopen Lunch. All settings are optional.

```yaml
theme: Midnight
font: SF Pro Text
compact: true
```

| Setting | Default | Options |
| --- | --- | --- |
| `theme` | `Default` | A theme name or [inline colors](#inline-colors) |
| `font` | `Inter` | Any family or `.System` for system sans-serif, also used for missing fonts |
| [`mouse`](controls.md#mouse) | `false` | Set to `true` for hover and left-click. Wheel input is ignored. |
| `icons` | `true` | Set to `false` for text-only application results |
| `icon_theme` | `""` | Installed icon theme directory name, such as `Adwaita` or `breeze` |
| [`layout`](#layout) | 680 wide, 8 rows | Width, visible rows, padding and corner radius |
| [`background`](#background-effects) | Graphite on search, grain only on list | Separate glow and grain controls for each area |
| `compact` | `false` | `true` opens app search with only the input field |

In compact mode, type to search or press ↓ or Ctrl+N to show all apps.
Clearing the query hides the list. Enter only activates visible results.

## Application icons

Set `icons: false` to skip icon lookup and decoding and use the full row
for text. This affects only the application list.

`icon_theme` overrides desktop settings. Otherwise Lunch checks the local
GTK 4 and GTK 3 `settings.ini` files and `kdeglobals` under the XDG config
directory, checking KDE first on Plasma. No settings service is required.

For named icons, Lunch searches the theme, its inherited themes and then
`hicolor`. It reads `index.theme` from `~/.icons` and the XDG data directories,
preferring sizes close to the rendered icon. It checks directories as needed
and falls back to common locations if no theme or match is found. Absolute
icon paths take priority.

Lunch caches resized PNGs larger than twice the rendered icon size in
`$XDG_CACHE_HOME/lunch/icons/` (default `~/.cache/lunch/icons/`). It keeps
up to 256 thumbnails, checks for source changes and leaves originals alone.
You can delete this directory at any time. A missing or unwritable cache
doesn't prevent icons from displaying.

## Layout

Dimensions use whole numbers and scale together to fit the display. All
menus share these defaults. Compact mode hides the list until needed.

```yaml
layout:
  width: 680   # 320 to 1600
  rows: 8      # 1 to 16, also sets the Page Up and Page Down step
  padding: 10  # 6 to 32, around the list and along the sides of the search field
  radius: 19   # 0 to 24, use 0 for square corners
```

## Background effects

The defaults apply to every menu and stay in place when switching themes.

```yaml
background:
  search:
    style: Graphite
    glow: 45
    grain: 1
  list:
    style: None
    glow: 55
    grain: 1
```

| Style | Effect |
| --- | --- |
| `Dusk` | Blue glow from the upper left |
| `Graphite` | Neutral light fading from top to bottom |
| `Violet` | Purple glow from the lower right |
| `None` | Grain only |
| `Off` | Plain theme background, ignoring both controls |

Both controls take percentages from 0 to 100, including fractions.
`glow` scales the style's subtle gradient. `grain` sets the opacity of a
fixed noise pattern. Set either to zero to disable it. To add a subtle glow to the list
while keeping the search defaults, set just the list section.

```yaml
background:
  list: {style: Graphite, glow: 40, grain: 0.5}
```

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

Defaults for `lunch power`

```yaml
power:
  shutdown: [systemctl, poweroff]
  reboot: [systemctl, reboot]
```

Lock and logout are opt-in. This example uses swaylock and niri.

```yaml
power:
  lock: [swaylock]
  logout: [niri, msg, action, quit]
  reboot: []  # Hide Reboot
```

Omitted actions keep their defaults. Use one list item per argument.
Lunch hides missing executables and skips shell expansion.

Lock runs immediately. For other actions, press ↓ then Enter to confirm.
