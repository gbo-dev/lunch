# Lunch Launcher

A keyboard launcher for Linux and Wayland. Search installed apps, filter a
list or open the power menu. No daemon or background indexer.

With the [build dependencies](docs/usage.md#build) installed, run `just install`
to install or update `~/.local/bin/lunch`. Use `just build` for development.

| Command | Behavior |
| --- | --- |
| `lunch` | Toggle application search, ranked by match quality and usage |
| `lunch power` | Toggle the power menu |
| `printf 'One\nTwo\n' \| lunch --dmenu` | Print the selected line |

Type to filter, ↑ and ↓ to select, Enter to accept, Escape to cancel.
Search for **Change Theme** to preview and save a palette.

[Controls and configuration](docs/usage.md) · [Requirements](docs/requirements.md) · [Benchmarks](docs/benchmark.md) · [Open work](docs/plan.md)

## Architecture decisions

| Record | Status |
| --- | --- |
| [Go and native rendering](docs/adr/0001-go.md) | Accepted |
| [On-demand extensions](docs/adr/0002-extensions.md) | Proposed |
| [Process lifetime and local state](docs/adr/0003-lifetime.md) | Accepted |
