#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
bin=${ANDROID_NDK_HOME:-$HOME/Library/Android/sdk/ndk/29.0.14206865}/toolchains/llvm/prebuilt/darwin-x86_64/bin
b=build-android/odin
d=$b/host/toybox
mkdir -p "$d"
rev=945b5dc2818ab34ddb0d12c46eb8ab22169db89f
git -C lib/forge cat-file -e "$rev^{commit}" 2>/dev/null || git -C lib/forge fetch --depth=1 origin "$rev"
mkdir -p build-android/forge-giants
git -C lib/forge archive "$rev" runtime | tar -x -C build-android/forge-giants
src=build-android/forge-giants/runtime/host/toybox
cp "$src"/{draw.cpp,look.h,model.cpp} "$d/"
# Compile only the pause panel from the pinned SDK. Video settings and rendering stay in the installed game.
{
    echo '#include "host/toybox/model.h"'
    echo '#include "host/gamemenu.h"'
    echo '#include <SDL3/SDL.h>'
    echo 'namespace toybox { namespace {'
    sed -n '/^        std::string LevelLabel(/,/^        }$/p' "$src/menu.cpp"
    echo '}'
    sed -n '/^    std::vector<MenuRow> Model::MainRows()/,/^    }$/p; /^    void Model::FocusMenuRow(/,/^    }$/p; /^    void Model::MainStep(/,/^    }$/p; /^    void Model::RunMenu(/,/^    }$/p' "$src/menu.cpp"
    echo '}'
} > "$d/menu.cpp"
patch -s -d "$d" -p1 < android/giants-toybox.patch
unzip -p "$1" lib/arm64-v8a/libgame.so > "$b/libgame.so"
app=$(adb shell pm path org.arkeyan.game.giants | head -1 | cut -d: -f2 | tr -d '\r')
[[ "$app" == /data/app/*/base.apk ]]
"$bin/aarch64-linux-android28-clang++" -std=c++20 -O2 -fPIC -Isrc -I$b -Ibuild-android/forge-giants/runtime -Ilib/SDL/include -Ilib/imgui -Ilib/stb -shared -static-libstdc++ -Wl,--no-undefined -Wl,-z,max-page-size=16384 -Wl,-rpath,"$app!/lib/arm64-v8a" "$d/draw.cpp" "$d/model.cpp" "$d/menu.cpp" "$b/libgame.so" -o "$2"
