# Install Lunch

Requires Linux and a Wayland compositor with layer-shell support
(`zwlr_layer_shell_v1`). Install the [dependencies](#dependencies), then run

```sh
git clone https://github.com/gbo-dev/lunch.git
cd lunch
just install
```

Run `~/.local/bin/lunch` or [bind a shortcut](guide.md#shortcuts).
To update, run `git pull --ff-only && just install` in the checkout.

## Without just

Replace `just install` with

```sh
sh scripts/bindings.sh
GOBIN="$HOME/.local/bin" go install -trimpath -ldflags="-s -w" ./cmd/lunch
```

## Dependencies

Include development headers if packaged separately.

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

```sh
just          # List recipes
just build    # Build bin/lunch
just test     # Run Go and native icon tests
```
