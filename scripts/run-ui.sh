#!/usr/bin/env bash
# Start the TalkBoxer window for a local test.
# Uses an existing talkbox-ui executable when one is already built.
# Otherwise configures build/ as Release and builds talkbox-ui.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"

candidates=(
    build/talkbox-ui_artefacts/talkbox-ui
    build/talkbox-ui_artefacts/Release/talkbox-ui
    build-ui/talkbox-ui_artefacts/talkbox-ui
    build-ui/talkbox-ui_artefacts/Release/talkbox-ui
)
for relative in "${candidates[@]}"; do
    if [[ -x "$root/$relative" ]]; then
        exec "$root/$relative"
    fi
done

if [[ ! -f build/CMakeCache.txt ]]; then
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
fi
cmake --build build --target talkbox-ui

exe="$root/build/talkbox-ui_artefacts/talkbox-ui"
if [[ ! -x "$exe" && -x "$root/build/talkbox-ui_artefacts/Release/talkbox-ui" ]]; then
    exe="$root/build/talkbox-ui_artefacts/Release/talkbox-ui"
fi
exec "$exe"
