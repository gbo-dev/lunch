# Install Lunch

Lunch runs on Linux with a Wayland compositor that supports layer-shell.

## From a release

Download the [latest archive](https://github.com/gbo-dev/lunch/releases/latest)
and its matching `.sha256` file. Choose `amd64` for x86-64 or `arm64` for AArch64.

```sh
name=lunch-v0.1.0-linux-amd64
sha256sum -c "$name.tar.gz.sha256"
tar -xzf "$name.tar.gz"
install -Dm755 "$name/lunch" "$HOME/.local/bin/lunch"
```

The Ubuntu 26.04 builds need compatible system libraries for Wayland,
xkbcommon, fcft, Pixman, GLib, GIO and libpng. They include resvg.

## From source

Run either method from the repository root with the [build dependencies](#build-dependencies) installed.

### With just

```sh
just install
```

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
| Wayland client library, wayland-scanner and wayland-protocols | Generate bindings and communicate with the compositor |
| libxkbcommon | Keyboard input |
| fcft with text shaping | Font selection and text rendering |
| Pixman | Software rendering |
| GLib and GIO (`gio-unix-2.0`) | Desktop application discovery |
| libpng and resvg | PNG and SVG application icons |

Lunch also needs the `gio` command at runtime to open applications.

## Development

`just` is optional.

```sh
just          # List recipes
just build    # Build bin/lunch
just test     # Run Go tests
```
