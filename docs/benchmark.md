# Benchmarks

Run the recipes from the repository root. The [harness](../bench/run.py)
starts a private Sway display at 1280 × 720 and 60 Hz to measure frame
presentation consistently. Your desktop session stays untouched.

Install the [build dependencies](install.md#build-dependencies), just,
Python 3, wtype and Sway linked against wlroots 0.20. The tracing helper
needs matching wlroots and Wayland server headers. Comparisons also need
Fuzzel. Results go to `bench/out/`.

| Recipe | Purpose |
| --- | --- |
| `just smoke` | Test keyboard input, toggling, ranking and desktop activation with temporary state and stubbed power commands |
| `just bench-lunch` | Compare dmenu at 100, 1,000 and 10,000 rows in `lunch.csv` |
| `just bench-apps` | Compare installed app menus with icons in `apps.csv`. Escape closes each menu |
| `just bench` | Reproduce the original Go versus Zig experiment in `samples.csv`. Requires Zig |

```sh
just bench-lunch 1                        # Quick check at each list size
just bench-lunch                          # Full run
python3 bench/report.py bench/out/lunch.csv  # Review saved results
```

`just bench-report` summarizes the Go and Zig prototypes, which share a
renderer and use bounded ASCII input.

## Interpretation

Each full comparison randomizes order, discards two warmups per variant, times 100
launches and takes ten separate memory samples. Record versions, revision,
display settings and raw samples when reporting results.

We time startup from process creation and filtering from compositor key
dispatch. Commit and Draw measure elapsed milliseconds until the compositor
receives the first corresponding buffer. Start and Key include the wait for
headless presentation. The millisecond budgets apply to buffer commits.

Dmenu types `ter`, Backspace and Return. Lunch prefers `Terminal 00008`
for `te`. Unsorted Fuzzel returns `Notes 00006`. Their typography, layout,
matching and app order differ. Memory reports median PSS in MiB. The idle
check observes ten seconds at 1,000 rows.

Headless timing is a proxy. Verify the [budgets](requirements.md#performance-budgets)
on the target compositor at its actual refresh rate with matched display
settings. Measure first launches after login separately and check input
during startup. Automated typing begins after the first frame.
