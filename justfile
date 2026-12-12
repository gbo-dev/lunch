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

# Generate deterministic picker input on stdout for both launchers
fixture rows="1000":
    @awk -v n={{ quote(rows) }} 'BEGIN { if (n !~ /^[1-9][0-9]*$/ || n > 10000) exit 2; split("Browser Calendar Editor Files Music Notes Settings Terminal", names); for (i=1; i<=n; i++) printf "%s %05d\n", names[1+(i-1)%8], i }'

# Build Go and Zig against the same native renderer
bench-build:
    sh bench/build.sh

# Compare both pickers with Fuzzel on a private headless display
bench runs="100": bench-build
    python bench/run.py {{ quote(runs) }}

# Summarize the original Go versus Zig comparison
bench-report:
    python bench/report.py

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

# Build and install Lunch for the current user
install: build
    install -Dm755 bin/lunch "$HOME/.local/bin/lunch"

# Lunch installed applications, or pass power or --dmenu
[positional-arguments]
run *args: build
    @./bin/lunch "$@"

# Run Go tests
test: bindings
    go test ./...

# Run the real CLI on a private display with stubbed power commands
smoke: build
    sh bench/trace.sh
    python bench/run.py smoke

# Benchmark the Go launcher against Fuzzel
bench-lunch runs="100": build
    sh bench/trace.sh
    python bench/run.py lunch {{ quote(runs) }}

# Measure startup and memory with the installed application catalog
bench-apps: build
    sh bench/trace.sh
    python bench/run.py apps

# Capture both README images on a private desktop
screenshots wallpaper="": build
    bash scripts/screenshots.sh {{ quote(wallpaper) }}
