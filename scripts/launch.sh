#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/../build/Editor"
export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-x11}"
exec ./Editor "$@"
