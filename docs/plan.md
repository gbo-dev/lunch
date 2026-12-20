# Open work

1. Verify first-key handling, focus changes and cold starts on niri.
   Check fractional scaling on a physical display, the configured terminal,
   installed D-Bus applications and session power inhibitors.
2. Check physical presentation and time to first compact results at the
   target refresh rate. Compare [measurements](benchmark.md) against the
   [performance budgets](requirements.md#performance-budgets).
3. Verify mouse hover, click and outside dismissal on niri, including theme
   previews and power confirmations. Use stub commands for power actions.

## Later

- Evaluate the [extension proposal](adr/0002-extensions.md) with a real
  tool that outgrows plain dmenu input.

## Current behavior

- Reopen Lunch to apply display and configuration changes.
- Icon decoding supports PNG and SVG.
- Editing works by Unicode code point. Full IME support, bidirectional editing
  and mouse text selection are omitted.
