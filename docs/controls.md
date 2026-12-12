# Controls

| Command | Behavior |
| --- | --- |
| `lunch` | Toggle app search, ranked by match quality and usage |
| `lunch power` | Toggle the power menu |
| `printf 'One\nTwo\n' \| lunch --dmenu` | Print the selected line |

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
| Enter / Escape | Accept the selection or cancel |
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
