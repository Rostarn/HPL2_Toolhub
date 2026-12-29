#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
VERSION="${1:-V1.5}"
PKG_NAME="HPL2_Toolhub_${VERSION}-linux-x86_64"
DIST_DIR="$ROOT_DIR/dist"
STAGE_DIR="$DIST_DIR/$PKG_NAME"
ARCHIVE="$DIST_DIR/${PKG_NAME}.tar.gz"
BIN="$ROOT_DIR/build/HPL2_Toolhub.bin.x86_64"
LIB64_SRC="$ROOT_DIR/HPL2/dependencies/lib/linux/lib64"

if [ ! -x "$BIN" ]; then
    echo "Error: $BIN not found. Run ./build.sh first."
    exit 1
fi

echo "==> Staging $PKG_NAME..."
rm -rf "$STAGE_DIR" "$ARCHIVE" "${ARCHIVE}.sha256"
mkdir -p "$STAGE_DIR/lib64"

# Copy main executable
cp "$BIN" "$STAGE_DIR/HPL2_Toolhub.bin.x86_64"
chmod +x "$STAGE_DIR/HPL2_Toolhub.bin.x86_64"

# Copy only the runtime shared libraries & symlinks (no static .a build archives)
cp -a "$LIB64_SRC"/libIL.so* "$STAGE_DIR/lib64/"
cp -a "$LIB64_SRC"/libogg.so* "$STAGE_DIR/lib64/"
cp -a "$LIB64_SRC"/libopenal.so* "$STAGE_DIR/lib64/"
cp -a "$LIB64_SRC"/libSDL2*.so* "$STAGE_DIR/lib64/"
cp -a "$LIB64_SRC"/libtheora.so* "$STAGE_DIR/lib64/"
cp -a "$LIB64_SRC"/libvorbis*.so* "$STAGE_DIR/lib64/"

# Copy bundled HiDPI fonts & studio icons
cp -a "$ROOT_DIR/assets" "$STAGE_DIR/"

# Copy launcher & docs
cp "$ROOT_DIR/run_toolhub.sh" "$STAGE_DIR/"
chmod +x "$STAGE_DIR/run_toolhub.sh"
cp "$ROOT_DIR/LICENSE" "$STAGE_DIR/"
cp "$ROOT_DIR/README.md" "$STAGE_DIR/"
[ -f "$ROOT_DIR/HOW_TO_INSTALL.txt" ] && cp "$ROOT_DIR/HOW_TO_INSTALL.txt" "$STAGE_DIR/"
[ -f "$ROOT_DIR/CHANGELOG.md" ] && cp "$ROOT_DIR/CHANGELOG.md" "$STAGE_DIR/"

echo "==> Creating archive: $ARCHIVE"
tar -C "$DIST_DIR" -czf "$ARCHIVE" "$PKG_NAME"

(cd "$DIST_DIR" && sha256sum "$(basename "$ARCHIVE")" > "$(basename "$ARCHIVE").sha256")
rm -rf "$STAGE_DIR"

echo ""
echo "Release package created:"
ls -lh "$ARCHIVE" "${ARCHIVE}.sha256"
cat "${ARCHIVE}.sha256"
