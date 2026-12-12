#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p out
wayland-scanner server-header layer.xml out/wlr-layer-shell-unstable-v1-protocol.h
cc -fPIC -O2 -Iout -shared trace.c $(pkg-config --cflags --libs wlroots-0.20 wayland-server) -o out/trace.so
