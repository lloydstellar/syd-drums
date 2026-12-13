#!/bin/sh
# Builds the Linux package in an Ubuntu 22.04 container (packaging/linux):
#   dist/Syd-Drums-<version>-Linux-x86_64.tar.gz
# with a folder "Syd Drums <version>": the VST3, LV2 and standalone app of Syd
# Drums and Syd Drums Single, INSTALL.txt, LICENSE.txt, THIRD-PARTY-NOTICES.txt
# and the manual. Needs Docker.
#
#   scripts/package-linux.sh                          release package
#   scripts/package-linux.sh --allow-missing-manual   test run while the manual
#                                                     PDF does not exist yet
#
# JUCE and the update check are taken from local copies when they are there
# (SYD_JUCE_SRC and SYD_UPDATE_CHECK_SRC, else the ones out/plugin uses), so
# nothing has to be downloaded twice; their git tags must match CMakeLists.txt.
set -eu

ALLOW_MISSING_MANUAL=0
for arg in "$@"; do
    case $arg in
        --allow-missing-manual) ALLOW_MISSING_MANUAL=1 ;;
        -h|--help) sed -n '2,14p' "$0"; exit 0 ;;
        *) echo "error: unknown option $arg" >&2; exit 2 ;;
    esac
done

ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"
VERSION=$(sed -n 's/^project(SydDrums VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
[ -n "$VERSION" ] || { echo "error: no version in CMakeLists.txt" >&2; exit 1; }
IMAGE=syd-drums-linux-build
BUILD=out/linux-release   # out/ is ignored by git
MANUAL=docs/manual/Syd-Drums-Manual.pdf

# check the files that go into the package before the long build
for f in packaging/INSTALL.txt THIRD-PARTY-NOTICES.txt LICENSE; do
    [ -f "$f" ] || { echo "error: $f is missing" >&2; exit 1; }
done
if [ ! -f "$MANUAL" ]; then
    if [ "$ALLOW_MISSING_MANUAL" = 1 ]; then
        echo "warning: $MANUAL does not exist; this package is for testing only" >&2
    else
        echo "error: $MANUAL does not exist. Build the manual first, or pass" >&2
        echo "       --allow-missing-manual for a test package without it." >&2
        exit 1
    fi
fi

# local source copies: from the environment, else from the out/plugin build
cached() {
    sed -n "s/^FETCHCONTENT_SOURCE_DIR_$1:PATH=//p" out/plugin/CMakeCache.txt 2>/dev/null
}
JUCE_SRC=${SYD_JUCE_SRC:-$(cached JUCE)}
[ -n "$JUCE_SRC" ] || { [ -d out/plugin/_deps/juce-src ] && JUCE_SRC=$ROOT/out/plugin/_deps/juce-src; } || true
UC_SRC=${SYD_UPDATE_CHECK_SRC:-$(cached LLOYDSTELLAR_UPDATE_CHECK)}
[ -n "$UC_SRC" ] || { [ -d out/plugin/_deps/lloydstellar_update_check-src ] && UC_SRC=$ROOT/out/plugin/_deps/lloydstellar_update_check-src; } || true

# the tag a FetchContent_Declare in CMakeLists.txt asks for
wanted_tag() {
    awk -v name="$1" '$0 ~ "FetchContent_Declare\\(" name "$" { f = 1 } f && /GIT_TAG/ { print $2; exit }' CMakeLists.txt
}
MOUNTS=""
DEPS=""
use_local() { # <source dir> <FetchContent name> <CMake name> <mount point>
    [ -n "$1" ] && [ -d "$1" ] || return 0
    want=$(wanted_tag "$2")
    have=$(git -C "$1" describe --tags --exact-match 2>/dev/null || echo "unknown")
    if [ "$have" != "$want" ]; then
        echo "error: $1 is at $have, CMakeLists.txt wants $want" >&2
        exit 1
    fi
    echo "using $1 ($have)"
    MOUNTS="$MOUNTS -v $1:$4:ro"
    DEPS="$DEPS -DFETCHCONTENT_SOURCE_DIR_$3=$4"
}
use_local "$JUCE_SRC" juce JUCE /deps/juce
use_local "$UC_SRC" lloydstellar_update_check LLOYDSTELLAR_UPDATE_CHECK /deps/update-check

docker build -q -t "$IMAGE" packaging/linux > /dev/null

# shellcheck disable=SC2086  # MOUNTS and DEPS are word lists on purpose
docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp -e LLOYDSTELLAR_NO_UPDATE_CHECK=1 \
    -v "$ROOT:/src" $MOUNTS -w /src "$IMAGE" sh -c "
    set -e
    cmake -S . -B $BUILD -G Ninja -DCMAKE_BUILD_TYPE=Release -DSYD_BUILD_PLUGIN=ON $DEPS
    cmake --build $BUILD -j 6
    xvfb-run -a ctest --test-dir $BUILD --output-on-failure"

NAME="Syd Drums $VERSION"
DIR="dist/$NAME"
rm -rf "$DIR"
mkdir -p "$DIR"
for target in "SydDrums:Syd Drums" "SydDrumsSingle:Syd Drums Single"; do
    art="$BUILD/${target%%:*}_artefacts/Release"
    product=${target#*:}
    cp -r "$art/VST3/$product.vst3" "$art/LV2/$product.lv2" "$art/Standalone/$product" "$DIR/"
done

BINARIES=$(find "$DIR" -type f \( -name "*.so" -o -name "Syd Drums" -o -name "Syd Drums Single" \))
# the update check loads libcurl when it runs; the plug-ins must not need it to load
echo "$BINARIES" | while IFS= read -r f; do
    if readelf -d "$f" | grep -q "NEEDED.*libcurl"; then
        echo "error: $f links libcurl" >&2
        exit 1
    fi
done
echo "$BINARIES" | while IFS= read -r f; do strip --strip-unneeded "$f"; done

cp packaging/INSTALL.txt THIRD-PARTY-NOTICES.txt "$DIR/"
cp LICENSE "$DIR/LICENSE.txt"
[ -f "$MANUAL" ] && cp "$MANUAL" "$DIR/Syd Drums Manual.pdf"

OUT="dist/Syd-Drums-$VERSION-Linux-x86_64.tar.gz"
tar -C dist --sort=name --owner=0 --group=0 --numeric-owner -czf "$OUT" "$NAME"
echo "$OUT"
