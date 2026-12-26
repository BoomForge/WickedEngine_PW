#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/../build/Editor"
export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-x11}"
# FIFO presentation can throttle XWayland to one frame per second on PiHard.
# Seed only a fresh editor config. The Graphics panel owns subsequent changes.
if [[ ! -e config.ini ]]; then
    printf '[graphics]\nvsync = false\n' > config.ini
fi
exec ./Editor "$@"
