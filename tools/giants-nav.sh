#!/bin/bash
# Run the fork's actual UI in temporary data roots with ImGui gamepad events.
set -eu
app=${1:?Pass the path to the host launcher executable}
for size in 1920x1080 1024x680; do
    root=$(mktemp -d)
    mkdir "$root/home" "$root/shots"
    echo "Window $size"
    status=0
    env -u ARKEYAN_GAMES_DIR SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy HOME="$root/home" \
        ARKEYAN_DATA="$root/data" ARKEYAN_LAUNCHER_DATA="$root/launcher" ARKEYAN_COLLECTION="$root/collection" \
        ARKEYAN_SAVE_DIR="$root/saves" ARKEYAN_LAUNCHER_INI="$root/config.ini" ARKEYAN_LAUNCHER_NO_UPDATE_CHECK=1 \
        ARKEYAN_LAUNCHER_SHOTS="$root/shots" ARKEYAN_LAUNCHER_TEST_SIZE="$size" \
        ARKEYAN_LAUNCHER_TEST_PADWALK=giants "$app" > "$root/run.log" 2>&1 || status=$?
    cat "$root/run.log"
    if [ -n "${GIANTS_NAV_CAPTURE:-}" ]; then
        mkdir -p "$GIANTS_NAV_CAPTURE/$size"
        cp "$root/shots/"*.png "$GIANTS_NAV_CAPTURE/$size/"
    fi
    test "$status" = 0 && grep -q '^Giants navigation .* steps, 0 failures' "$root/run.log" || exit 1
    rm -rf "$root"
done
