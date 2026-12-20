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
| `just smoke` | Test keyboard and mouse input, nested menus, toggling, ranking and desktop activation with temporary state and stubbed power commands |
| `just bench` | Compare dmenu at 100, 1,000 and 10,000 rows in `lunch.csv` |
| `just bench-apps` | Compare installed app menus with icons in `apps.csv`. Escape closes each menu |
| `just bench-report` | Review the last full dmenu comparison without rerunning it |

Use `just bench 1` for a quick check at each list size. Short runs write
`lunch-trial.csv` and leave the full results intact.

The smoke suite uses 125% output scaling and sends a compact-mode key
at the first buffer commit. It also checks clipboard paste when `wl-copy`
is installed and private bus activation when both `dbus-daemon` and
`dbus-test-tool` are available. Timing runs use 100% scaling.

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

Font choice can shift resting PSS by several MiB. Record the resolved font
when comparing runs. Dmenu uses your Lunch configuration, while the app
benchmark uses a temporary configuration with the default font.

Headless timing is a proxy. Verify the [budgets](requirements.md#performance-budgets)
on the target compositor at its actual refresh rate with matched display
settings. Measure first launches after login separately and check input
during startup. Automated typing begins after the first frame.
