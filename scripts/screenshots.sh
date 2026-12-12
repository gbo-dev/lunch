#!/bin/bash
set -eu
wallpaper=${1:-default}
if [[ -z ${1:-} && -f "$HOME/.dotfiles/assets/wallpapers/night_blue.png" ]]; then
  wallpaper="$HOME/.dotfiles/assets/wallpapers/night_blue.png"
fi
mkdir -p docs/images
headless-desktop --quiet --size 1920x1280 --scale 2 --wallpaper "$wallpaper" \
  --env "ROOT=$PWD" <<'DESKTOP'
# Keep the real renderer and keyboard flow, but isolate discovery and ranking.
data=${XDG_DATA_HOME:-"$HOME/.local/share"}
export XDG_DATA_HOME="$TMPDIR/data" XDG_DATA_DIRS="$TMPDIR/system"
export XDG_CONFIG_HOME="$TMPDIR/config" XDG_STATE_HOME="$TMPDIR/state"
mkdir -p "$XDG_DATA_HOME/applications" "$XDG_DATA_DIRS" "$XDG_CONFIG_HOME/lunch"
ln -s /usr/share/icons "$XDG_DATA_DIRS/icons"
ln -s "$data/icons" "$XDG_DATA_HOME/icons"
printf 'compact: true\n' > "$XDG_CONFIG_HOME/lunch/config.yaml"

app() {
  printf '[Desktop Entry]\nType=Application\nName=%s\nIcon=%s\nExec=/usr/bin/true\n' \
    "$1" "$2" > "$XDG_DATA_HOME/applications/$1.desktop"
}
app Firefox firefox
app Blender blender
app 'OBS Studio' com.obsproject.Studio
app Godot godot
app Helium helium
app Disks org.gnome.DiskUtility
app Neovim nvim
app Obsidian obsidian

run --name lunch -- "$ROOT/bin/lunch"
wait-screen
shot "$ROOT/docs/images/compact.png" --region 0,0,960x236
key Down
shot "$ROOT/docs/images/applications.png"
key Escape
wait-exit lunch --code 1
DESKTOP
chmod 644 docs/images/{compact,applications}.png
