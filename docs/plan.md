# Open work

1. Bring resting memory and 10,000-row startup within the
   [performance budgets](requirements.md#performance-budgets). Check both
   metrics together when tuning Go heap page sizes.
2. Verify first-key handling, cold starts and physical presentation on niri
   at the target refresh rate. Check terminal and D-Bus activation, desktop
   entry overrides and session power inhibitors outside the stubbed tests.
3. Add a user-local install workflow once development no longer depends
   on running the checkout directly.
4. Evaluate the [extension proposal](adr/0002-extensions.md) with a real
   tool that outgrows plain dmenu input.

## Known limits

- Output sizing and configuration are read on open. Reopen after changes.
- Icon lookup covers PNG and SVG in common locations. Theme inheritance is incomplete.
- Editing works by Unicode code point. Full IME support, bidirectional editing,
  clipboard paste and mouse selection are omitted.
