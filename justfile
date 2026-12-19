default:
    @just --list

# Report launcher dependencies and available benchmark tools
doctor:
    @go version
    @wayland-scanner --version
    @for lib in wayland-client wayland-protocols xkbcommon pixman-1 fcft gio-unix-2.0 libpng; do version=$(pkg-config --modversion "$lib") || exit 1; echo "$lib $version"; done
    @if command -v sway >/dev/null; then sway --version; fi
    @if pkg-config --exists wlroots-0.20; then echo "wlroots $(pkg-config --modversion wlroots-0.20)"; fi
    @if command -v fuzzel >/dev/null; then fuzzel --version; fi

# Generate deterministic picker input on stdout for both launchers
fixture rows="1000":
    @awk -v n={{ quote(rows) }} 'BEGIN { if (n !~ /^[1-9][0-9]*$/ || n > 10000) exit 2; split("Browser Calendar Editor Files Music Notes Settings Terminal", names); for (i=1; i<=n; i++) printf "%s %05d\n", names[1+(i-1)%8], i }'

# Generate the client protocol bindings
bindings:
    @sh scripts/bindings.sh

# Build the development executable at bin/lunch
build: bindings
    go build -trimpath -ldflags="-s -w" -o bin/lunch ./cmd/lunch

# Build and install Lunch for the current user
install: build
    install -Dm755 bin/lunch "$HOME/.local/bin/lunch"

# Open installed applications, or pass power or --dmenu
[positional-arguments]
run *args: build
    @./bin/lunch "$@"

# Run Go and native icon tests
test: bindings test-icons
    go test ./...

[private]
test-icons:
    #!/bin/sh
    set -eu
    dir=$(mktemp -d)
    trap 'rm -rf "$dir"' EXIT
    cc bench/icons.c -o "$dir/test" $(pkg-config --cflags --libs glib-2.0 pixman-1 libpng) -lresvg
    cd "$dir"
    HOME="$dir" XDG_CONFIG_HOME="$dir" XDG_DATA_HOME="$dir" XDG_DATA_DIRS="$dir/empty" ./test

# Run the real CLI on a private display with stubbed power commands
smoke: build
    sh bench/trace.sh
    python3 bench/run.py smoke

# Compare Lunch and Fuzzel in dmenu mode
bench runs="100": build
    sh bench/trace.sh
    python3 bench/run.py {{ quote(runs) }}

# Summarize the last full dmenu comparison
bench-report:
    python3 bench/report.py

# Measure startup and memory with the installed application catalog
bench-apps: build
    sh bench/trace.sh
    python3 bench/run.py apps

# Capture both README images on a private desktop
screenshots wallpaper="": build
    bash scripts/screenshots.sh {{ quote(wallpaper) }}

# Build a native Linux archive and a matching SHA-256 file
package version: bindings
    python3 scripts/release/package.py {{ quote(version) }}

# Test main and publish both Linux archives to GitHub Releases
release version:
    gh workflow run package.yml --ref main -f publish=true -f version={{ quote(version) }}
