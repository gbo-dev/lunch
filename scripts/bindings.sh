#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
protocols=$(pkg-config --variable=pkgdatadir wayland-protocols)

generate() {
    wayland-scanner client-header "$1" "cmd/lunch/$2.h"
    wayland-scanner private-code "$1" "cmd/lunch/$2.c"
}

generate bench/layer.xml layer
generate "$protocols/stable/viewporter/viewporter.xml" viewport
generate "$protocols/staging/fractional-scale/fractional-scale-v1.xml" fractional
wayland-scanner private-code "$protocols/stable/xdg-shell/xdg-shell.xml" cmd/lunch/xdg.c
generate "$protocols/staging/cursor-shape/cursor-shape-v1.xml" cursor
wayland-scanner private-code "$protocols/unstable/tablet/tablet-unstable-v2.xml" cmd/lunch/tablet.c
