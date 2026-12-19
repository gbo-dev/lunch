# Requirements

- Run on Linux with Wayland layer-shell, independently of desktop settings
  services. No daemon, background indexer or extension execution on startup.
- Scale the panel, text and icons together for the active display. Allocate
  panel-sized buffers and resolve only visible icons. Share one theme across menus.
- Show application icons by default. Only an explicit `icons: false` disables
  them. Measure application startup and memory with icons enabled.
- Preview themes without writing to disk. Enter saves the selection without
  rewriting user configuration. Escape restores the previous theme and search.
- Preserve the first keystroke. Refilter on edits and keep the selected result
  when moving the cursor. Never activate a stale result or act on cancellation.
- Repeating the app or power command dismisses that menu on the same display.
  Dmenu calls are independent. Require confirmation for shutdown, reboot and logout.
- Match quality outranks usage. Persist only successful app activations in
  XDG state. Never store queries, power choices or dmenu input.

## Performance budgets

| Measure | Target |
| --- | --- |
| Warm start to first buffer commit p95 | 32 ms for installed apps, 20 ms for dmenu at 100 to 10,000 rows |
| Key to updated buffer commit p95 | 4 ms at 1,000 dmenu rows |
| Warm start to presentation p95 | At most one refresh interval slower than Fuzzel |
| Key to updated frame p95 | At most two refresh intervals at 1,000 rows |
| Resting proportional set size (PSS) | At most 2 MiB above Fuzzel |
| Idle and dismissal | No periodic redraws or surviving launcher process |

Use the [benchmark procedure](benchmark.md). Investigate regressions before
expanding scope. Missing measurements remain open checks.
