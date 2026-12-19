# Open work

1. Verify first-key handling, focus changes and cold starts on niri.
   Check fractional scaling on a physical display, the configured terminal,
   installed D-Bus applications and session power inhibitors.
2. After refinement, run the [benchmarks](benchmark.md) against the
   [performance budgets](requirements.md#performance-budgets). Check
   resting memory, 10,000-row startup and physical presentation at the
   target refresh rate. Compare icons on and off, including oversized PNGs
   and time to first results in compact mode.
3. If decoding dominates, evaluate a bounded thumbnail cache under
   `$XDG_CACHE_HOME/lunch/` (default `~/.cache/lunch/`). Preserve originals,
   key by rendered size, invalidate stale entries and tolerate deletion.
   Compare empty and warm caches before adopting it.

## Later

- Evaluate the [extension proposal](adr/0002-extensions.md) with a real
  tool that outgrows plain dmenu input.
- Consider basic mouse support if its scope and performance cost are small.

## Current behavior

- Reopen Lunch to apply display and configuration changes.
- Icon decoding supports PNG and SVG.
- Editing works by Unicode code point. Full IME support, bidirectional editing
  and mouse selection are omitted.
