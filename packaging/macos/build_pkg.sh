#!/bin/bash
# The macOS installer package: ModuleDrum and the Monomodule plugins (VST3 + AU), the standalone apps and the Library app.
#   packaging/macos/build_pkg.sh <staged folder> <version> <output .pkg>
# <staged folder> is what cmake/stage_release.cmake collects. Used by .github/workflows/build.yml.
# Everything goes where hosts look for it for every user: /Library/Audio/Plug-Ins and /Applications.
# The package isn't signed by Apple (no Developer ID): macOS asks once to allow it (System Settings > Privacy &
# Security > Open Anyway). What it installs carries no quarantine flag, so the plugins then load without asking.
set -euo pipefail
STAGE="$(cd "$1" && pwd)"; VERSION="$2"; OUT="$3"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"; trap 'rm -rf "$WORK"' EXIT

put() {   # $1 id, $2 folder under its root, $3 bundle: copied in and given a local signature (arm64 loads nothing unsigned)
    mkdir -p "$WORK/root-$1/$2"
    ditto "$3" "$WORK/root-$1/$2/$(basename "$3")"
    codesign --force --deep --sign - "$WORK/root-$1/$2/$(basename "$3")"
}
pack() {   # $1 id, $2 install location, $3... extra pkgbuild options
    local id="$1" dest="$2"; shift 2
    pkgbuild --analyze --root "$WORK/root-$id" "$WORK/$id.plist" >/dev/null
    local n=0   # every bundle stays where it is put (not "relocated" to a copy found elsewhere on the disk)
    while /usr/libexec/PlistBuddy -c "Print :$n" "$WORK/$id.plist" >/dev/null 2>&1; do
        /usr/libexec/PlistBuddy -c "Set :$n:BundleIsRelocatable false" "$WORK/$id.plist" 2>/dev/null ||
            /usr/libexec/PlistBuddy -c "Add :$n:BundleIsRelocatable bool false" "$WORK/$id.plist"   # (plugin bundles come without it)
        n=$((n + 1))
    done
    pkgbuild --root "$WORK/root-$id" --component-plist "$WORK/$id.plist" --identifier "world.shnolk.mnm.pkg.$id" \
             --version "$VERSION" --install-location "$dest" "$@" "$WORK/$id.pkg"
}

put md VST3 "$STAGE/VST3/ModuleDrum.vst3"; put md Components "$STAGE/AU/ModuleDrum.component"
pack md /Library/Audio/Plug-Ins --scripts "$HERE/pkg-scripts"   # (postinstall: old copies out, the AU list refreshed)
for p in "Monomodule One" "Monomodule Six" "Monomodule FX"; do put mnm VST3 "$STAGE/VST3/$p.vst3"; put mnm Components "$STAGE/AU/$p.component"; done
pack mnm /Library/Audio/Plug-Ins
put mdapp . "$STAGE/Standalone/ModuleDrum.app"; pack mdapp /Applications
put mnmapp . "$STAGE/Standalone/Monomodule One.app"; put mnmapp . "$STAGE/Standalone/Monomodule Six.app"; pack mnmapp /Applications
put lib . "$STAGE/Library/Monomodule Library.app"; pack lib /Applications

mkdir -p "$WORK/res"
cp "$STAGE/LICENSE" "$WORK/res/LICENSE.txt"
cat > "$WORK/res/welcome.html" <<EOF
<html><body style="font-family:-apple-system,sans-serif;font-size:13px">
<h2>ModuleDrum $VERSION</h2>
<p>The Elektron Machinedrum, running its own program, as a VST3 and Audio Unit plugin.</p>
<p>This installs the plugins for every user of this Mac, in /Library/Audio/Plug-Ins, and the apps in /Applications.
Choose <b>Customize</b> to leave out the Monomodule plugins or the apps.</p>
<p>The first time it opens, ModuleDrum asks for the Machinedrum OS file (Elektron_SPS1-1UW_OS1.63.syx), a free
download from elektron.se.</p></body></html>
EOF
cat > "$WORK/res/conclusion.html" <<EOF
<html><body style="font-family:-apple-system,sans-serif;font-size:13px">
<h2>Done</h2><p>Restart your DAW and let it rescan its plugins. ModuleDrum is listed under Shnolk.</p>
<p>Your kits, patterns and settings stay in your user folder. To remove ModuleDrum, delete it from
/Library/Audio/Plug-Ins/VST3, /Library/Audio/Plug-Ins/Components and /Applications.</p></body></html>
EOF
{
cat <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>ModuleDrum $VERSION</title>
  <welcome file="welcome.html"/>
  <license file="LICENSE.txt"/>
  <conclusion file="conclusion.html"/>
  <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64" rootVolumeOnly="true"/>
  <domains enable_localSystem="true"/>
  <os-version min="12.0"/>
  <choices-outline>
    <line choice="md"/><line choice="mdapp"/><line choice="mnm"/><line choice="mnmapp"/><line choice="lib"/>
  </choices-outline>
  <choice id="md" title="ModuleDrum" description="The plugin, VST3 and Audio Unit." enabled="false" selected="true"><pkg-ref id="world.shnolk.mnm.pkg.md"/></choice>
  <choice id="mdapp" title="ModuleDrum app" description="ModuleDrum on its own, without a DAW."><pkg-ref id="world.shnolk.mnm.pkg.mdapp"/></choice>
  <choice id="mnm" title="Monomodule One, Six and FX" description="The Monomachine plugins, by Shnolk."><pkg-ref id="world.shnolk.mnm.pkg.mnm"/></choice>
  <choice id="mnmapp" title="Monomodule One and Six apps" description="The Monomachine plugins on their own."><pkg-ref id="world.shnolk.mnm.pkg.mnmapp"/></choice>
  <choice id="lib" title="Monomodule Library" description="The app for your kits, patterns and sounds."><pkg-ref id="world.shnolk.mnm.pkg.lib"/></choice>
EOF
for id in md mdapp mnm mnmapp lib; do echo "  <pkg-ref id=\"world.shnolk.mnm.pkg.$id\" version=\"$VERSION\">$id.pkg</pkg-ref>"; done
echo "</installer-gui-script>"
} > "$WORK/dist.xml"

productbuild --distribution "$WORK/dist.xml" --resources "$WORK/res" --package-path "$WORK" "$OUT"
echo "built $OUT"
