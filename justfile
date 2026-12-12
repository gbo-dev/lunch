default:
    @just --list

# Report launcher dependencies and available benchmark tools
doctor:
    @go version
    @wayland-scanner --version
    @for lib in wayland-client wayland-protocols xkbcommon pixman-1 fcft gio-unix-2.0 libpng; do version=$(pkg-config --modversion "$lib") || exit 1; echo "$lib $version"; done
    @if command -v zig >/dev/null; then zig version; fi
    @if command -v sway >/dev/null; then sway --version; fi
    @if pkg-config --exists wlroots-0.20; then echo "wlroots $(pkg-config --modversion wlroots-0.20)"; fi
    @if command -v fuzzel >/dev/null; then fuzzel --version; fi

# Generate the client protocol bindings
bindings:
    @wayland-scanner client-header bench/layer.xml cmd/lunch/layer.h
    @wayland-scanner private-code bench/layer.xml cmd/lunch/layer.c
    @wayland-scanner private-code "$(pkg-config --variable=pkgdatadir wayland-protocols)/stable/xdg-shell/xdg-shell.xml" cmd/lunch/xdg.c
    @wayland-scanner client-header "$(pkg-config --variable=pkgdatadir wayland-protocols)/stable/viewporter/viewporter.xml" cmd/lunch/viewport.h
    @wayland-scanner private-code "$(pkg-config --variable=pkgdatadir wayland-protocols)/stable/viewporter/viewporter.xml" cmd/lunch/viewport.c
    @wayland-scanner client-header "$(pkg-config --variable=pkgdatadir wayland-protocols)/staging/fractional-scale/fractional-scale-v1.xml" cmd/lunch/fractional.h
    @wayland-scanner private-code "$(pkg-config --variable=pkgdatadir wayland-protocols)/staging/fractional-scale/fractional-scale-v1.xml" cmd/lunch/fractional.c

# Build the development executable at bin/lunch
build: bindings
    go build -trimpath -ldflags="-s -w" -o bin/lunch ./cmd/lunch

# Lunch installed applications, or pass power or --dmenu
[positional-arguments]
run *args: build
    @./bin/lunch "$@"

# Run Go tests
test: bindings
    go test ./...
