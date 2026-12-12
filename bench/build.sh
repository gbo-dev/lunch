#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p out
export GOCACHE="$PWD/out/go-cache" ZIG_GLOBAL_CACHE_DIR="$PWD/out/zig-cache"
flags="$(pkg-config --cflags --libs wayland-client pixman-1 xkbcommon) -lfcft"
wayland-scanner client-header layer.xml out/layer.h
wayland-scanner private-code layer.xml out/layer.c
wayland-scanner private-code /usr/share/wayland-protocols/stable/xdg-shell/xdg-shell.xml out/xdg.c
cc -fPIC -O3 -Iout -shared -Wl,-soname,libpicker.so ui.c out/layer.c out/xdg.c $flags -o out/libpicker.so
sh trace.sh
CGO_LDFLAGS="-L$PWD/out -lpicker -Wl,-rpath,$PWD/out" go build -ldflags="-s -w" -o out/go picker.go
zig build-exe picker.zig -O ReleaseFast -lc -Lout -lpicker -rpath "$PWD/out" -fstrip -femit-bin=out/zig
