# Using Lunch

[Install](install.md) · [Shortcuts](#shortcuts) · [Mouse](#mouse) · [Settings](#settings) · [Themes](#themes) · [Power menu](#power-menu) · [Dmenu](#dmenu)

| Command | Behavior |
| --- | --- |
| `lunch` | Toggle app search, ranked by match quality and usage |
| `lunch power` | Toggle the power menu |
| `printf 'One\nTwo\n' \| lunch --dmenu` | Print the selected line |
| `lunch --help` or `lunch -h` | Print command usage |

## Shortcuts

Example niri bindings in `~/.config/niri/config.kdl`

```kdl
binds {
    Mod+Space repeat=false { spawn "lunch"; }
    Mod+Shift+Escape repeat=false { spawn "lunch" "power"; }
}
```

Use the absolute path if `lunch` is outside your compositor’s `PATH`.
Press the same shortcut again to dismiss that menu on the current display.
The second invocation exits 0 and the dismissed menu exits 1.

| Keys | Action |
| --- | --- |
| Enter / Escape | Accept the selection or cancel |
| ↓ / ↑ or Ctrl+N / Ctrl+P | Move to the next or previous result |
| Page Up / Down | Move by a page |
| ← / →, Home / End | Move the cursor. Ctrl+← / → jumps by word |
| Shift with cursor movement, Ctrl+A | Extend the selection or select all |
| Ctrl+V | Paste the first line of clipboard text, replacing the selection (up to 16 KiB) |
| Backspace / Delete | Delete the selection or one character backward or forward |
| Ctrl+U | Clear the query |
| Ctrl+W / Ctrl+Backspace, Ctrl+Delete | Delete a word backward or forward |

In **compact mode**, app search opens with just the input field. Type to
search, or press ↓, Ctrl+N or Page Down to show all apps. Clearing the query
hides the list again. Enter only activates a visible result.

## Mouse

Set `mouse: true` in [settings](#settings) and reopen Lunch. Hover to highlight
a row and left-click to choose it. This works in app search, dmenu, the
[theme picker](#themes) and [power confirmations](#power-menu). A stationary
pointer won’t override keyboard navigation. Use Page Up and Page Down to
move through long lists. Lunch ignores the wheel.

Click outside the panel on the active output to dismiss Lunch. This requires
Wayland subcompositing and viewporter support. Escape also works and lets
you back out of a theme preview without closing app search.

## Search and history

Search is case-insensitive. App names rank by exact match, prefix, word start, initials and then
subsequence. For example, `vsc` matches the initials of Visual Studio Code.
Keywords, generic names and executables rank after name matches. Usage orders an empty
query and breaks ties within a match class, then names sort alphabetically.

Each successful app launch adds a point. Its weight halves every 14 days.
Lunch never saves queries, power choices or dmenu input.
Remove `$XDG_STATE_HOME/lunch/usage.json` (default
`~/.local/state/lunch/usage.json`) to reset ranking.

## Settings

Edit `~/.config/lunch/config.yaml` (or `$XDG_CONFIG_HOME/lunch/config.yaml`)
and reopen Lunch. On first launch Lunch creates a [commented template](../cmd/lunch/config.yaml)
if the directory is writable. Existing files are left untouched. If your copy
predates a setting, add it directly. All settings are optional.

```yaml
compact: true
mouse: true
theme: Midnight
```

| Setting | Default | Options |
| --- | --- | --- |
| `theme` | `Default` | A [theme name](#themes) or [inline colors](#inline-colors) |
| `font` | `Inter` | Installed font family, with system sans-serif as fallback. Use `.System` for system sans-serif |
| [`mouse`](#mouse) | `false` | Set to `true` for hover and left-click. Wheel input is ignored. |
| [`icons`](#application-icons) | `true` | Set to `false` for text-only application results |
| [`icon_theme`](#application-icons) | `""` | Installed icon theme directory name, such as `Adwaita` or `breeze` |
| [`layout`](#layout) | 680 wide, 8 rows | Width, visible rows, padding and corner radius |
| [`background`](#background-effects) | Graphite on search, grain only on list | Separate glow and grain controls for each area |
| `compact` | `false` | `true` opens app search with only the input field |
| [`power`](#power-menu) | Shutdown and Reboot | Override commands, enable Lock or Logout, or hide actions |

## Application icons

Lunch displays PNG and SVG icons in app search. Set `icons: false` to skip
icon lookup and decoding and use the full row for text.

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
menus share these defaults. Reopen Lunch after changing display settings.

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

Search for **Change Theme**. Type to filter presets. Use ↑ and ↓ or hover to preview a theme.
Press Enter or click to save. Escape restores the previous theme and search.

### By name

```yaml
theme: Deep Blue  # Default, Midnight, Pine, Deep Blue or Violet
```

### Inline colors

Set just the background or override any combination of colors. Lunch derives
missing colors. Quote values as `"#RRGGBB"`. Inline themes appear as **Configured**.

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

The picker saves your choice in `$XDG_STATE_HOME/lunch/theme.yaml` (default
`~/.local/state/lunch/theme.yaml`) and leaves `config.yaml` untouched. Your
selection takes precedence until the configured theme name changes.

## Power menu

Run `lunch power` and type to filter actions. **Lock runs immediately.**
Shutdown, Reboot and Logout open a confirmation with Cancel selected.

- **Keyboard** Press ↓ or Ctrl+N, then Enter to confirm. Escape cancels.
- **Mouse** Click the action again after 400 ms. Lunch ignores earlier
  confirmation clicks to prevent accidental double-clicks. Cancel works
  immediately. Hover highlights a row, but pressing Enter after hovering
  alone cancels. Both rows are visible even with `layout.rows: 1`.

| Setting | Default | Example override |
| --- | --- | --- |
| `power.lock` | `[]` | `[swaylock]` |
| `power.shutdown` | `[systemctl, poweroff]` | `[]` |
| `power.reboot` | `[systemctl, reboot]` | `[]` |
| `power.logout` | `[]` | `[niri, msg, action, quit]` |

Use one list item per argument. Lunch skips shell expansion and hides
actions with missing executables or empty lists. Omitted actions keep
their defaults. This example adds Lock and Logout and hides Reboot.

```yaml
power:
  lock: [swaylock]
  logout: [niri, msg, action, quit]
  reboot: []
```

## Dmenu

Pipe a list into `lunch --dmenu` to choose a line in a script. Each call
opens an independent picker. For example, pick an installed font family.

```sh
fc-list --format='%{family[0]}\n' | sort -u | lunch --dmenu
```

Provide finite, newline-separated input with lines shorter than 16 MiB.
Ties retain input order. Selection prints the chosen line with a newline
and exits 0. Cancellation prints nothing and exits 1. Input errors exit 2.
