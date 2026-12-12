# Using Lunch

## Build

Use Linux with a Wayland compositor supporting layer-shell. Building requires
Go 1.24+, cgo, a C compiler, just, pkg-config, wayland-scanner and
wayland-protocols. Native dependencies are Wayland, xkbcommon, fcft with
text shaping, Pixman, GIO (gio-unix), libpng and resvg. App activation
uses the `gio` executable.

| Command | Result |
| --- | --- |
| `just install` | Build and install or update `~/.local/bin/lunch` |
| `just build` | Generate Wayland bindings and build `bin/lunch` in the checkout |
| `just test` | Generate bindings and run Go tests |

To use Go’s configured bin directory, run `just bindings` followed by
`go install ./cmd/lunch`. A fresh checkout needs the generated bindings
before Go can compile the native renderer.

## Shortcuts

Use `lunch` if the install directory is on your compositor’s `PATH`.
For development, substitute the absolute path to `bin/lunch` in your
checkout so `just build` updates both shortcuts. The following example goes inside
niri’s `binds` block.

```kdl
Mod+Space repeat=false { spawn "lunch"; }
Mod+Shift+Escape repeat=false { spawn "lunch" "power"; }
```

Press the same shortcut again to dismiss. The second invocation exits 0
and the dismissed menu exits 1. Each menu toggles separately per display.

| Keys | Action |
| --- | --- |
| ↓ / ↑ or Ctrl+N / Ctrl+P | Move to the next or previous result |
| Page Up / Down | Move by a page |
| ← / →, Home / End | Move the cursor. Ctrl+← / → jumps by word |
| Shift with cursor movement, Ctrl+A | Extend the selection or select all |
| Backspace / Delete, Ctrl+U | Delete the selection or one character, or clear the query |
| Ctrl+W / Ctrl+Backspace, Ctrl+Delete | Delete a word backward or forward |

## Search and history

App names rank by exact match, prefix, word start and subsequence. Keywords,
generic names and executables are also searchable. Usage orders an empty
query and breaks ties within a match class, then names sort alphabetically.

Each successful `gio launch` adds a point. Its weight halves every 14 days.
Remove `$XDG_STATE_HOME/lunch/usage.json` (default
`~/.local/state/lunch/usage.json`) to reset ranking.

## Dmenu

```sh
fc-list --format='%{family[0]}\n' | sort -u | lunch --dmenu
```

Provide finite, newline-separated input with lines shorter than 16 MiB.
Ties retain input order. Selection prints the chosen line with a newline
and exits 0. Cancellation prints nothing and exits 1. Input errors exit 2.

## Configuration

Lunch reads `$XDG_CONFIG_HOME/lunch/config.yaml` on each invocation,
defaulting to `~/.config/lunch/config.yaml`. All settings are optional.

```yaml
theme: Midnight
font: SF Pro Text
compact: true
power:
  lock: [swaylock, -f]
```

**Compact mode.** Set `compact: true` to open app search with only the input.
Type to search or press ↓ or Ctrl+N to reveal ranked apps. Clearing the
query hides the list again. Enter does nothing while the list is hidden. The default
is `false`. Other menus always show their lists.

**Font.** Set `font` to a family name for all menus. The default is Inter.
Use `.System` for the system sans-serif font. Lunch also uses that fallback
when the requested family is unavailable.

**Theme.** Use a theme name or supply colors directly under `theme`. Omit it for Default.
Add optional palettes in `themes.yaml` alongside `config.yaml`. Choose unique
names distinct from the [bundled themes](../cmd/lunch/themes.yaml), Default
and Configured. Quote hex colors because YAML treats `#` as a comment.

```yaml
- name: Ocean
  background: "#102333"
  accent: "#75CFFF"
```

**Change Theme.** Search for this command in the app list. Default stays first.
The active theme is highlighted. Type or use ↑ and ↓ to preview, Enter to save,
or Escape to restore the previous theme and search. Lunch remembers your choice in
`$XDG_STATE_HOME/lunch/theme.yaml` until the configured theme name changes.
Inline colors appear as **Configured**.

Use `#RRGGBB` colors. Set `background` alone for automatic light or
dark `foreground` and `accent`, or supply all three. The accent colors the
caret. Override individual roles with `border`, `divider`, `highlight`
(active row), `selection` (query text background) or `muted` (hints).

**Power.** Each command is an executable and arguments, without shell expansion.
An empty array or unavailable executable hides the action. Lock runs immediately.
Other actions default to Cancel. Press Down then Enter to confirm.

| Setting | Default |
| --- | --- |
| `lock` | `swaylock -f` |
| `shutdown` | `systemctl poweroff` |
| `reboot` | `systemctl reboot` |
| `logout` | Quit niri when `NIRI_SOCKET` is set. Configure explicitly elsewhere |
