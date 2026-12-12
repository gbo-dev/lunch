# Install Lunch

Lunch runs on Linux with a Wayland compositor that supports layer-shell.
Install the [build dependencies](#build-dependencies), then choose one
method below. Run the commands from the repository root.

## With just

```sh
just install
```

## Without just

```sh
sh scripts/bindings.sh
GOBIN="$HOME/.local/bin" go install -trimpath -ldflags="-s -w" ./cmd/lunch
```

Both methods install or update `~/.local/bin/lunch`. Run `lunch` to try it,
then [bind a shortcut](controls.md#shortcuts). If the directory is missing
from your compositor’s `PATH`, use the absolute path to the executable.

## Build dependencies

Install the development headers as well as the libraries if your distribution
packages them separately.

| Dependency | Used for |
| --- | --- |
| Go 1.24+ with cgo enabled | Build Lunch and its native renderer |
| C compiler and pkg-config | Compile and link native code |
| Wayland client library, wayland-scanner and wayland-protocols | Generate bindings and communicate with the compositor |
| libxkbcommon | Keyboard input |
| fcft with text shaping | Font selection and text rendering |
| Pixman | Software rendering |
| GLib and GIO (`gio-unix-2.0`) | Desktop application discovery |
| libpng and resvg | PNG and SVG application icons |

Lunch also needs the `gio` command at runtime to open applications.

The `just` command runner is optional. Run `just` to list recipes, `just build` for a development binary in `bin/lunch`, or `just test`
to run the Go tests.
