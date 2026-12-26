#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/tmp
export TMPDIR="$PWD/build/tmp"
options=()
if ! pkg-config --exists sdl2; then
    # Ubuntu desktops often already have the runtime. Keep missing headers local.
    arch=$(gcc -print-multiarch)
    lib=/usr/lib/$arch/libSDL2-2.0.so.0
    [[ -e "$lib" ]] || { echo "Install libsdl2-dev first" >&2; exit 1; }
    if [[ ! -e build/deps/usr/lib/$arch/libSDL2.so ]]; then
        mkdir -p build/deps
        (
            cd build/deps
            apt-get download libsdl2-dev
            dpkg-deb -x libsdl2-dev_*.deb .
            cp usr/include/"$arch"/SDL2/_real_SDL_config.h usr/include/SDL2/
            ln -sf "$lib" usr/lib/"$arch"/libSDL2.so
        )
    fi
    options+=("-DCMAKE_PREFIX_PATH=$PWD/build/deps/usr")
fi
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DWICKED_TESTS=OFF \
    -DWICKED_IMGUI_EXAMPLE=OFF -DWICKED_LINUX_TEMPLATE=OFF "${options[@]}"
cmake --build build --target Editor -j "${JOBS:-3}"
