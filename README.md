# Lunch Launcher

![Lunch in compact mode with the Default theme](docs/images/compact.png)

![Lunch showing eight applications with Blender selected](docs/images/applications.png)

A keyboard launcher for Linux and Wayland. No daemon or background indexer.

Install the [build dependencies](docs/usage.md#build), then run `just install`
to install or update `~/.local/bin/lunch`.

| Command | Behavior |
| --- | --- |
| `lunch` | Toggle app search, ranked by match quality and usage |
| `lunch power` | Toggle the power menu |
| `printf 'One\nTwo\n' \| lunch --dmenu` | Print the selected line |

[Documentation](docs/README.md) · [Controls and configuration](docs/usage.md) · [Benchmarks](docs/benchmark.md)
