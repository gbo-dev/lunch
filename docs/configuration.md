# Configuration

Lunch reads `$XDG_CONFIG_HOME/lunch/config.yaml` on each invocation,
defaulting to `~/.config/lunch/config.yaml`. All settings are optional.

```yaml
theme: Midnight
font: SF Pro Text
compact: true
power:
  lock: [swaylock, -f]
```

## Compact mode

Set `compact: true` to open app search with only the input.
Type to search or press ↓ or Ctrl+N to reveal ranked apps. Clearing the
query hides the list again. Enter does nothing while the list is hidden. The default
is `false`. Other menus always show their lists.

## Font

Set `font` to a family name for all menus. The default is Inter.
Use `.System` for the system sans-serif font. Lunch also uses that fallback
when the requested family is unavailable.

## Themes

Use a theme name or supply colors directly under `theme`. Omit it for Default.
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

## Power menu

Each command is an executable and arguments, without shell expansion.
An empty array or unavailable executable hides the action. Lock runs immediately.
Other actions default to Cancel. Press Down then Enter to confirm.

| Setting | Default |
| --- | --- |
| `lock` | `swaylock -f` |
| `shutdown` | `systemctl poweroff` |
| `reboot` | `systemctl reboot` |
| `logout` | Quit niri when `NIRI_SOCKET` is set. Configure explicitly elsewhere |
