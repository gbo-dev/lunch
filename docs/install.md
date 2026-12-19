# Install Lunch

## Runtime requirements

Lunch needs Linux and a Wayland compositor that supports layer-shell
(`zwlr_layer_shell_v1`).

## Build from source

Install the [build dependencies](#build-dependencies), then run

```sh
git clone https://github.com/gbo-dev/lunch.git
cd lunch
just install
```

To update from the main branch, run `git pull --ff-only` and `just install`
in the checkout.

### Without just

```sh
sh scripts/bindings.sh
GOBIN="$HOME/.local/bin" go install -trimpath -ldflags="-s -w" ./cmd/lunch
```

Both methods install or update `~/.local/bin/lunch`. Try it, then
[bind a shortcut](controls.md#shortcuts).

```sh
~/.local/bin/lunch
```

## Build dependencies

Install the development headers as well as the libraries if your distribution
packages them separately.

| Dependency | Used for |
| --- | --- |
| Go 1.24+ with cgo enabled | Build Lunch and its native renderer |
| C compiler and pkg-config | Compile and link native code |
| Wayland client library, wayland-scanner and wayland-protocols with cursor-shape-v1 | Generate bindings and communicate with the compositor |
| libxkbcommon | Keyboard input |
| fcft with text shaping | Font selection and text rendering |
| Pixman | Software rendering |
| GLib and GIO (`gio-unix-2.0`) | Desktop application discovery and launch |
| libpng and resvg | PNG and SVG application icons |

On Arch Linux the packages are `git go gcc pkgconf wayland wayland-protocols
libxkbcommon fcft pixman glib2 libpng resvg` and optionally `just`.

## Development

`just` is optional.

```sh
just          # List recipes
just build    # Build bin/lunch
just test     # Run Go and native icon tests
```
