#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
dir="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
mkdir -p "$dir"
file="$dir/pixelwolf-editor.desktop"
cat > "$file" <<DESKTOP
[Desktop Entry]
Type=Application
Name=Pixelwolf Editor
Comment=Edit Wicked Engine scenes and test gameplay
Exec="$PWD/scripts/launch.sh"
Path=$PWD/build/Editor
Icon=$PWD/Editor/wicked.ico
Terminal=false
Categories=Development;
DESKTOP
if command -v desktop-file-validate >/dev/null; then
    desktop-file-validate "$file"
fi
