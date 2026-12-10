#!/usr/bin/env bash
#
# fetch_rime.sh — Fetch + build + install vendored librime 1.5.3 into ./librime/
#
# The tree `librime/` (80 MB: librime.so.1.5.3 + share/rime-data) is intentionally
# NOT tracked by git (see .gitignore) and is not committed to this repo.
# Run this script once per clone to (re)produce it:
#
#     ./scripts/fetch_rime.sh
#
# It clones rime/librime @ 1.5.3, builds the shared library with cmake,
# and lays the result out as:
#
#     librime/lib/librime.so.1.5.3 (+ .so.1 / .so symlinks)
#     librime/include/<C API headers>
#     librime/share/rime-data/...      (schemas, opencc, build/*.bin, ...)
#     librime/lib/pkgconfig/rime.pc
#     librime/share/cmake/rime/RimeConfig.cmake
#
# Requires (Linux, Ubuntu 22.04 tested):
#   git, cmake (>=3.10), g++, make, and the rime build dependencies:
#   libboost-all-dev libglog-dev libleveldb-dev libmarisa-dev
#   libopencc-dev libyaml-cpp-dev  (glog/leveldb/marisa/opencc/yaml-cpp dev)
#
#   apt-get install -y libboost-all-dev libglog-dev libleveldb-dev \
#       libmarisa-dev libopencc-dev libyaml-cpp-dev
#
# Note: the build generates the compiled table files (luna_pinyin.prism.bin /
# table.bin / reverse.bin, cangjie5.*, and the build/ schema copies) into the
# source `data/build/` directory; those are copied into librime/share/rime-data/build/.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" >/dev/null 2>&1 && pwd)"
PROJECT_DIR="$(cd "$SCRIPT_DIR/.." >/dev/null 2>&1 && pwd)"

REPO="https://github.com/rime/librime.git"
TAG="1.5.3"
SRC_DIR="${PROJECT_DIR}/.rime-src"          # cloned source
BUILD_DIR="${SRC_DIR}/build"
PREFIX="${PROJECT_DIR}/.rime-install"      # cmake install prefix
OUT_DIR="${PROJECT_DIR}/librime"           # final layout CMake expects

echo "==> Fetching librime ${TAG} (${REPO})"
rm -rf "$SRC_DIR"
if git ls-remote --refs --heads --tags "$REPO" "refs/tags/${TAG}" >/dev/null 2>&1; then
    git clone --depth 1 --branch "$TAG" "$REPO" "$SRC_DIR"
else
    git clone "$REPO" "$SRC_DIR"
    git -C "$SRC_DIR" checkout "$TAG"
fi
echo "    source: $SRC_DIR"

echo "==> Configuring cmake (Release, shared libs, data on, tests/sample off)"
cmake \
  -S "$SRC_DIR" \
  -B "$BUILD_DIR" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$PREFIX" \
  -DBUILD_SHARED_LIBS=ON \
  -DBUILD_STATIC=OFF \
  -DBUILD_DATA=ON \
  -DBUILD_TEST=OFF \
  -DBUILD_SAMPLE=OFF

echo "==> Building"
cmake --build "$BUILD_DIR" -j"$(nproc)"

echo "==> Installing to $PREFIX"
cmake --install "$BUILD_DIR" --prefix "$PREFIX"

# ---------------------------------------------------------------------------
# Lay the result into the project layout CMake expects (LIBRIME_DIR = ./librime).
# ---------------------------------------------------------------------------
echo "==> Installing into $OUT_DIR"
rm -rf "$OUT_DIR"
mkdir -p \
  "$OUT_DIR/lib/pkgconfig" \
  "$OUT_DIR/include" \
  "$OUT_DIR/share/rime-data" \
  "$OUT_DIR/share/cmake/rime"

# Shared library + soname symlinks (rime builds soname librime.so.1)
LIBS="$PREFIX/lib"
for lib in "librime.so.1.5.3" "librime.so.1"; do
  if [[ -f "$LIBS/$lib" ]]; then
    cp "$LIBS/$lib" "$OUT_DIR/lib/"
  fi
done
[[ -f "$OUT_DIR/lib/librime.so.1.5.3" ]] || { echo "FATAL: librime.so.1.5.3 missing after install" >&2; exit 1; }
ln -sf librime.so.1.5.3 "$OUT_DIR/lib/librime.so.1"
ln -sf librime.so.1.5.3 "$OUT_DIR/lib/librime.so"

# C API headers (src/*.h -> include/)
cp "$SRC_DIR"/src/*.h "$OUT_DIR/include/" 2>/dev/null || {
  echo "WARNING: no src/*.h found; checking installed include instead" >&2;
}
if [[ -f "$PREFIX/include/rime_api.h" ]]; then
  cp "$PREFIX/include"/rime_api.h "$PREFIX/include"/rime_levers_api.h "$OUT_DIR/include/" 2>/dev/null || true
fi

# rime-data: copy the (post-build) source data dir so we get both the flattened
# preset schemas and the generated build/*.bin + opencc/ + essay.txt + symbols.yaml.
# Then flatten data/preset/*.yaml to the data root, matching how rime expects
# to find <schema>.schema.yaml / <schema>.dict.yaml at runtime.
cp -a "$SRC_DIR"/data/. "$OUT_DIR/share/rime-data/"
if [[ -d "$OUT_DIR/share/rime-data/preset" ]]; then
  cp "$OUT_DIR/share/rime-data/preset"/*.yaml "$OUT_DIR/share/rime-data"/
  rm -rf "$OUT_DIR/share/rime-data/preset"
fi

# pkgconfig + cmake config
[[ -f "$LIBS/pkgconfig/rime.pc" ]] && cp "$LIBS/pkgconfig/rime.pc" "$OUT_DIR/lib/pkgconfig/"
[[ -f "$PREFIX/share/cmake/rime/RimeConfig.cmake" ]] && \
  cp "$PREFIX/share/cmake/rime/RimeConfig.cmake" "$OUT_DIR/share/cmake/rime/"

# ---------------------------------------------------------------------------
# Verification.
# ---------------------------------------------------------------------------
echo
if [[ -f "$OUT_DIR/lib/librime.so.1.5.3" \
      && -f "$OUT_DIR/include/rime_api.h" \
      && -f "$OUT_DIR/share/rime-data/build/luna_pinyin.table.bin" \
      && -f "$OUT_DIR/share/rime-data/luna_pinyin.schema.yaml" \
      && -f "$OUT_DIR/share/rime-data/luna_pinyin.dict.yaml" ]]; then
  echo "OK: librime/ laid out successfully"
  du -sh "$OUT_DIR"
else
  echo
  echo "ERROR: some expected artifacts are missing from $OUT_DIR. Listing what exists:" >&2
  find "$OUT_DIR" -maxdepth 3 \( -name "librime.so*" -o -name "rime_api.h" -o -name "*.bin" \) | sort >&2
  echo "Check that all rime build dependencies were installed, then re-run." >&2
  exit 1
fi
