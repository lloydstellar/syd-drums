#!/bin/sh
# Builds the macOS installer Syd-Drums-<version>-macOS.pkg with six parts the
# user can pick: the VST3, the Audio Unit and the standalone app of Syd Drums
# and of Syd Drums Single (decision 16). The bundles get an ad-hoc signature;
# the package is not signed or notarized, INSTALL.txt explains how to open it.
#
#   packaging/macos/make-pkg.sh <build dir> <version> <output dir>
#   e.g. packaging/macos/make-pkg.sh build 0.9.0 "dist/Syd Drums 0.9.0"
#
# <build dir> holds SydDrums_artefacts/Release and SydDrumsSingle_artefacts/Release.
# Runs on macOS only (pkgbuild, productbuild, codesign).
set -eu

BUILD=$1
VERSION=$2
OUT=$3
HERE=$(cd "$(dirname "$0")" && pwd)
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$OUT"

MAIN="$BUILD/SydDrums_artefacts/Release"
SINGLE="$BUILD/SydDrumsSingle_artefacts/Release"

# part id (also the end of the package identifier), bundle, install location
set -- \
    syddrums.vst3 "$MAIN/VST3/Syd Drums.vst3" "/Library/Audio/Plug-Ins/VST3" \
    syddrums.au "$MAIN/AU/Syd Drums.component" "/Library/Audio/Plug-Ins/Components" \
    syddrums.app "$MAIN/Standalone/Syd Drums.app" "/Applications" \
    syddrumssingle.vst3 "$SINGLE/VST3/Syd Drums Single.vst3" "/Library/Audio/Plug-Ins/VST3" \
    syddrumssingle.au "$SINGLE/AU/Syd Drums Single.component" "/Library/Audio/Plug-Ins/Components" \
    syddrumssingle.app "$SINGLE/Standalone/Syd Drums Single.app" "/Applications"

while [ $# -gt 0 ]; do
    id=$1 bundle=$2 dest=$3
    shift 3
    if [ ! -d "$bundle" ]; then
        echo "error: $bundle is missing" >&2
        exit 1
    fi
    root="$WORK/root-$id"
    mkdir -p "$root"
    ditto "$bundle" "$root/$(basename "$bundle")"
    # Apple Silicon only runs signed code; an ad-hoc signature is enough for
    # an unsigned release. The AU's network.client resource usage (for the
    # update check in sandboxed hosts) is in its Info.plist and stays there.
    codesign --force --deep --sign - "$root/$(basename "$bundle")"
    # keep the installer from "relocating" to an older copy elsewhere on disk
    # (pkgbuild may list no bundle at all, for the VST3 for example; then
    # there is nothing to relocate)
    pkgbuild --analyze --root "$root" "$WORK/$id.plist"
    i=0
    while /usr/libexec/PlistBuddy -c "Print :$i" "$WORK/$id.plist" > /dev/null 2>&1; do
        /usr/libexec/PlistBuddy -c "Delete :$i:BundleIsRelocatable" "$WORK/$id.plist" > /dev/null 2>&1 || true
        /usr/libexec/PlistBuddy -c "Add :$i:BundleIsRelocatable bool false" "$WORK/$id.plist"
        i=$((i + 1))
    done
    pkgbuild --root "$root" --component-plist "$WORK/$id.plist" \
        --identifier "com.lloydstellar.$id" --version "$VERSION" \
        --install-location "$dest" "$WORK/$id.pkg"
done

mkdir -p "$WORK/resources"
cp "$HERE/../../LICENSE" "$WORK/resources/LICENSE.txt"
sed "s/@VERSION@/$VERSION/g" "$HERE/distribution.xml" > "$WORK/distribution.xml"
productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK" \
    --resources "$WORK/resources" "$OUT/Syd-Drums-$VERSION-macOS.pkg"
echo "$OUT/Syd-Drums-$VERSION-macOS.pkg"
