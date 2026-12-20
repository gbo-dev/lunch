# Lunch documentation

| Guide | Topics |
| --- | --- |
| [Install](install.md) | Build dependencies and installation |
| [User guide](guide.md) | Commands, keyboard and mouse controls, search, themes, power, dmenu and all settings |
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

Requires `headless-desktop`. Both commands replace the [README images](images/)
using temporary app entries and local icons.

```sh
just screenshots
just screenshots ~/Pictures/night.png
```
