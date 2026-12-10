#!/usr/bin/env bash
#
# test-installed.sh — verify the installed plugin layout.
#
# Copies the built plugin (plus its librime.so.1 and rime-data directory) into
# a temporary Qt plugin tree, runs the smoke test from a *different* temporary
# application directory, and leaves SOMCO_RIME_DATA_DIR unset. This proves the
# plugin resolves rime-data relative to itself, not via the build tree or an
# environment override.
#
# Usage:
#     ./scripts/test-installed.sh [build-dir]
#
# build-dir defaults to ./build (the CMake build tree). The Qt plugin directory
# is taken from QT_PLUGINS_DIR, or from `qmake6`/`qmake -query` when unset.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" >/dev/null 2>&1 && pwd)"
PROJECT_DIR="$(cd "$SCRIPT_DIR/.." >/dev/null 2>&1 && pwd)"
BUILD_DIR="${1:-$PROJECT_DIR/build}"

if [[ "$BUILD_DIR" != /* ]]; then
    BUILD_DIR="$PWD/$BUILD_DIR"
fi

PLUGIN_SRC="$BUILD_DIR/bin/platforminputcontexts"
SMOKE_BIN="$BUILD_DIR/bin/SomcoKeyboard_smoketest"

fail()
{
    echo "ERROR: $*" >&2
    exit 1
}

[[ -d "$PLUGIN_SRC" ]] || fail "plugin output directory not found: $PLUGIN_SRC"
[[ -x "$SMOKE_BIN" ]] || fail "smoke test binary not found: $SMOKE_BIN"
[[ -f "$PLUGIN_SRC/rime-data/default.yaml" ]] || \
    fail "rime-data missing from the build-tree plugin layout: $PLUGIN_SRC/rime-data"
compgen -G "$PLUGIN_SRC/libsomcokeyboard*.so" >/dev/null || \
    fail "keyboard plugin not found in $PLUGIN_SRC"

QT_PLUGINS_DIR="${QT_PLUGINS_DIR:-}"
if [[ -z "$QT_PLUGINS_DIR" ]]; then
    for qmake_cmd in qmake qmake6; do
        if command -v "$qmake_cmd" >/dev/null 2>&1; then
            QT_PLUGINS_DIR="$("$qmake_cmd" -query QT_INSTALL_PLUGINS)"
            break
        fi
    done
fi
if [[ -z "$QT_PLUGINS_DIR" ]]; then
    for qt_dir_var in Qt6_DIR Qt5_DIR; do
        qt_dir="${!qt_dir_var:-}"
        if [[ -n "$qt_dir" ]]; then
            QT_PLUGINS_DIR="$(cd "$qt_dir/../../.." && pwd)/plugins"
            break
        fi
    done
fi
[[ -n "$QT_PLUGINS_DIR" ]] || \
    fail "cannot locate the Qt plugin directory; set QT_PLUGINS_DIR"

STAGE="$(mktemp -d "${TMPDIR:-/tmp}/somco-installed.XXXXXX")"
trap 'rm -rf "$STAGE"' EXIT

# Mimic an installation: the plugin lives in a Qt plugin tree, the application
# lives somewhere else, and the build tree is not used for plugin discovery.
mkdir -p "$STAGE/plugins/platforminputcontexts" "$STAGE/app"
cp -a "$PLUGIN_SRC"/. "$STAGE/plugins/platforminputcontexts/"
cp "$SMOKE_BIN" "$STAGE/app/"

LOG="$STAGE/smoketest.log"
unset SOMCO_RIME_DATA_DIR || true

set +e
QT_PLUGIN_PATH="$STAGE/plugins:$QT_PLUGINS_DIR" \
QT_QPA_PLATFORM=offscreen \
DISPLAY="${DISPLAY:-:0}" \
QT_IM_MODULE=somcokeyboard \
"$STAGE/app/SomcoKeyboard_smoketest" 2>&1 | tee "$LOG"
status=${PIPESTATUS[0]}
set -e

if [[ $status -ne 0 ]] || ! grep -q "ALL_OK= true" "$LOG"; then
    echo "FAILED: installed-layout smoke test (exit $status)" >&2
    echo "        plugin: $STAGE/plugins/platforminputcontexts" >&2
    exit 1
fi

echo "OK: installed plugin found librime + rime-data relative to itself"
