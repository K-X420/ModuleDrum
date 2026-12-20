#!/bin/sh
# Installs ModuleDrum and the Monomodule plugins, the standalone apps and the Library app from this folder.
#   sh install.sh              for you: ~/.vst3, ~/.local/bin, and the apps in your menu
#   sudo sh install.sh --system  for everyone: /usr/local/lib/vst3, /usr/local/bin
#   sh install.sh --uninstall  (with --system too, for a system install) takes them out again
# Your kits, patterns and settings (~/.config/Shnolk) are never touched.
set -e
cd "$(dirname "$0")"
system=0; remove=0
for a in "$@"; do
    case "$a" in
        --system) system=1 ;;
        --uninstall) remove=1 ;;
        *) echo "usage: sh install.sh [--system] [--uninstall]"; exit 2 ;;
    esac
done
if [ $system = 1 ]; then
    VST3=/usr/local/lib/vst3; BIN=/usr/local/bin; MENU=/usr/local/share/applications
    [ "$(id -u)" = 0 ] || { echo "--system needs root: sudo sh install.sh --system"; exit 1; }
else
    VST3="$HOME/.vst3"; BIN="$HOME/.local/bin"; MENU="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
fi
PLUGINS="ModuleDrum|Monomodule One|Monomodule Six|Monomodule FX"
APPS="ModuleDrum|Monomodule One|Monomodule Six|Monomodule Library"

each() {   # $1 the list, $2 a command run with each name
    old="$IFS"; IFS='|'
    for n in $1; do IFS="$old"; "$2" "$n"; IFS='|'; done
    IFS="$old"
}
desktop() { echo "moduledrum-$(echo "$1" | tr 'A-Z ' 'a-z-').desktop"; }

if [ $remove = 1 ]; then
    out_plugin() { rm -rf "$VST3/$1.vst3"; }
    out_app() { rm -f "$BIN/$1" "$MENU/$(desktop "$1")"; }
    each "$PLUGINS" out_plugin; each "$APPS" out_app
    echo "Removed from $VST3 and $BIN."
    exit 0
fi

mkdir -p "$VST3" "$BIN" "$MENU"
rm -rf "$VST3/Monomodule MD.vst3"   # ModuleDrum's name up to 1.3.0
in_plugin() { [ -d "VST3/$1.vst3" ] || return 0; rm -rf "$VST3/$1.vst3"; cp -R "VST3/$1.vst3" "$VST3/"; echo "  $VST3/$1.vst3"; }
in_app() {
    src="Standalone/$1"; [ -f "$src" ] || src="Library/$1"; [ -f "$src" ] || return 0
    cp "$src" "$BIN/$1"; chmod 755 "$BIN/$1"
    printf '[Desktop Entry]\nType=Application\nName=%s\nExec="%s"\nTerminal=false\nCategories=AudioVideo;Audio;Music;\n' "$1" "$BIN/$1" > "$MENU/$(desktop "$1")"
    echo "  $BIN/$1"
}
echo "Installing ModuleDrum and Monomodule..."
each "$PLUGINS" in_plugin; each "$APPS" in_app
echo
echo "Done. Restart your DAW and rescan plugins."
echo "The first time it opens, ModuleDrum asks for the Machinedrum OS file (Elektron_SPS1-1UW_OS1.63.syx),"
echo "a free download from elektron.se (Support > Downloads)."
case ":$PATH:" in *":$BIN:"*) ;; *) [ $system = 1 ] || echo "($BIN is not on your PATH: open the apps from your menu.)" ;; esac
