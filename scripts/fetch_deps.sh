#!/usr/bin/env bash
# Downloads what the build needs and is not kept in the repository as source:
# Dear ImGui (pinned tag), stb_image.h (pinned commit), two fonts and the background picture of the demo.
# Every downloaded file is checked against a SHA-256, so a changed or broken download stops the build.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CPP="$ROOT/app/src/main/cpp"
ASSETS="$ROOT/app/src/main/assets"
UA="Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/126.0 Safari/537.36"

# fetch <file> <sha256> <url>
fetch() {
    local file="$1" sum="$2" url="$3"
    if [ ! -s "$file" ]; then
        mkdir -p "$(dirname "$file")"
        curl -fL --retry 3 --retry-delay 2 -A "$UA" -o "$file" "$url"
    fi
    if ! echo "$sum  $file" | sha256sum -c --status; then
        echo "Unexpected content in $file (downloaded from $url)" >&2
        rm -f "$file"
        exit 1
    fi
    echo "ok: ${file#"$ROOT"/} ($(wc -c < "$file") bytes)"
}

# --- Dear ImGui
IMGUI_TAG="v1.91.9b"
IMGUI_DIR="$CPP/third_party/imgui"
if [ ! -f "$IMGUI_DIR/imgui.h" ]; then
    rm -rf "$IMGUI_DIR"
    mkdir -p "$(dirname "$IMGUI_DIR")"
    git clone --depth 1 --branch "$IMGUI_TAG" https://github.com/ocornut/imgui.git "$IMGUI_DIR"
    rm -rf "$IMGUI_DIR/.git"
fi
echo "ok: Dear ImGui $IMGUI_TAG"

# --- stb_image.h v2.34 (JPEG / PNG decoder, only used for the background picture)
fetch "$CPP/third_party/stb/stb_image.h" \
    dfc2aadda6295f67f677587773f25e5bf8c8ad427ed0db7c518525c91e72e020 \
    "https://raw.githubusercontent.com/nothings/stb/1da9ade1e66195252114f5da497f244704a6c58d/stb_image.h"

# --- fonts: Inter Medium for text, Doto Black (dot matrix) for page titles
fetch "$ASSETS/fonts/Inter-Medium.ttf" \
    30cb9eeb11fe406902b1b4220101d5242a4e4c887b4adc1429e1961ef9c1cc4c \
    "https://cdn.jsdelivr.net/fontsource/fonts/inter@5.2.5/latin-500-normal.ttf"
fetch "$ASSETS/fonts/Doto-Black.ttf" \
    95066f66927d8c63d98dd61c9d732eca18f84016621123a71a4bd67b79f040e3 \
    "https://cdn.jsdelivr.net/fontsource/fonts/doto@5.3.1/latin-900-normal.ttf"

# --- background of the demo: night city by ArseniXC, 1920x1080
# (the build workflow commits it to the repository after the first download)
fetch "$ASSETS/img/background.jpg" \
    eb6f15940ed4a9fd041e1301bd4a613d8cfd636645392d5aea70c022fd5adcc9 \
    "https://w.wallhaven.cc/full/49/wallhaven-498m61.jpg"
