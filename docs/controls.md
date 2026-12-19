# Controls

| Command | Behavior |
| --- | --- |
| `lunch` | Toggle app search, ranked by match quality and usage |
| `lunch power` | Toggle the power menu |
| `printf 'One\nTwo\n' \| lunch --dmenu` | Print the selected line |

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
| Backspace / Delete, Ctrl+U | Delete the selection or one character, or clear the query |
| Ctrl+W / Ctrl+Backspace, Ctrl+Delete | Delete a word backward or forward |

## Mouse

Mouse support is off by default. Set `mouse: true` in [config.yaml](configuration.md)
and reopen Lunch to enable it. Hover to highlight a result and left-click
to activate it. The wheel is ignored. Use Page Up and Page Down to navigate.
Typing and arrow keys work immediately, even if the pointer rests on a row.

Click outside the panel on the active output to dismiss Lunch. This uses
Wayland subcompositing and viewporter support. Escape works everywhere.
Power confirmations ignore hover and guard against an accidental double-click.

## Search and history

App names rank by exact match, prefix, word start, initials and then
subsequence. For example, `vsc` matches the initials of Visual Studio Code.
Keywords, generic names and executables rank after name matches. Usage orders an empty
query and breaks ties within a match class, then names sort alphabetically.

Each successful app launch adds a point. Its weight halves every 14 days.
Remove `$XDG_STATE_HOME/lunch/usage.json` (default
`~/.local/state/lunch/usage.json`) to reset ranking.

## Dmenu

```sh
fc-list --format='%{family[0]}\n' | sort -u | lunch --dmenu
```

Provide finite, newline-separated input with lines shorter than 16 MiB.
Ties retain input order. Selection prints the chosen line with a newline
and exits 0. Cancellation prints nothing and exits 1. Input errors exit 2.
