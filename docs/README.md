# Lunch documentation

| Guide | Topics |
| --- | --- |
| [Install](install.md) | Build dependencies and installation |
| [Controls](controls.md) | Keyboard shortcuts, ranking and dmenu |
| [Configuration](configuration.md) | Compact mode, fonts, themes and power commands |
| [Benchmarks](benchmark.md) | Startup, filtering and memory measurements |
| [Open work](plan.md) | Planned work and known limitations |

## Architecture decisions

[Requirements](requirements.md) define what Lunch must meet. [ADRs](adr/) explain architectural choices and their trade-offs.

| Record | Status |
| --- | --- |
| [Go and native rendering](adr/0001-go.md) | Accepted |
| [On-demand extensions](adr/0002-extensions.md) | Proposed |
| [Process lifetime and local state](adr/0003-lifetime.md) | Accepted |

## Screenshots

Run `just screenshots` with `headless-desktop` installed to refresh the two
[README images](images/). Pass a wallpaper path as the first argument to
choose a different background. The script uses a temporary app catalog and
local icons, so missing icons may appear as placeholders.
