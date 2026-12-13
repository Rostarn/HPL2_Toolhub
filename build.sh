#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DEPS_ZIP="$SCRIPT_DIR/HPL2/dependencies.zip"
DEPS_DIR="$SCRIPT_DIR/HPL2/dependencies"
LIB64_DIR="$DEPS_DIR/lib/linux/lib64"
BUILD_DIR="$SCRIPT_DIR/build"

echo "==> HPL2 Toolhub V1 — Linux x86_64 Build"

# 1. Extract bundled HPL2 dependencies if not already present
if [ ! -d "$DEPS_DIR" ]; then
    if [ ! -f "$DEPS_ZIP" ]; then
        echo "Error: Missing $DEPS_ZIP"
        exit 1
    fi
    echo "==> Extracting HPL2/dependencies.zip..."
    mkdir -p "$DEPS_DIR"
    unzip -q "$DEPS_ZIP" -d "$DEPS_DIR"
fi

# 2. Ensure Linux .so symlinks exist inside lib64 (zip archives don't preserve symlinks)
if [ -d "$LIB64_DIR" ]; then
    echo "==> Verifying Linux x86_64 shared library symlinks..."
    pushd "$LIB64_DIR" >/dev/null
    [ -f libIL.so.1.1.0 ]         && ln -sf libIL.so.1.1.0 libIL.so.1         && ln -sf libIL.so.1.1.0 libIL.so
    [ -f libogg.so.0.8.1 ]        && ln -sf libogg.so.0.8.1 libogg.so.0       && ln -sf libogg.so.0.8.1 libogg.so
    [ -f libopenal.so.1.12.854 ]  && ln -sf libopenal.so.1.12.854 libopenal.so.1 && ln -sf libopenal.so.1 libopenal.so
    [ -f libSDL2-2.0.so.0.2.1 ]   && ln -sf libSDL2-2.0.so.0.2.1 libSDL2-2.0.so.0 && ln -sf libSDL2-2.0.so.0.2.1 libSDL2.so
    [ -f libtheora.so.0.3.10 ]    && ln -sf libtheora.so.0.3.10 libtheora.so.0 && ln -sf libtheora.so.0.3.10 libtheora.so
    [ -f libvorbis.so.0.4.6 ]     && ln -sf libvorbis.so.0.4.6 libvorbis.so.0 && ln -sf libvorbis.so.0.4.6 libvorbis.so
    [ -f libvorbisfile.so.3.3.5 ] && ln -sf libvorbisfile.so.3.3.5 libvorbisfile.so.3 && ln -sf libvorbisfile.so.3.3.5 libvorbisfile.so
    popd >/dev/null
fi

# 3. Configure and build HPL2_Toolhub
echo "==> Configuring CMake (Release)..."
cmake -S "$SCRIPT_DIR" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release

JOBS="$(nproc 2>/dev/null || echo 4)"
echo "==> Building HPL2_Toolhub with $JOBS threads..."
cmake --build "$BUILD_DIR" --target HPL2_Toolhub -j"$JOBS"

# 4. Create relative lib64 symlink next to the binary for $ORIGIN/lib64 RUNPATH
ln -sfn "../HPL2/dependencies/lib/linux/lib64" "$BUILD_DIR/lib64"

echo ""
echo "Build complete!"
echo "Binary: $BUILD_DIR/HPL2_Toolhub.bin.x86_64"
echo "Run:    ./run_toolhub.sh --gamedir \"/path/to/Amnesia - The Dark Descent\""
