#!/bin/bash
# Run from the existing source root with ANDROID_NDK_HOME and adb configured.
set -eu
cc="$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/darwin-x86_64/bin/aarch64-linux-android28-clang++"
temp=$(mktemp -d)
target=$(adb shell 'mktemp -d /data/local/tmp/giants27.XXXXXX' | tr -d '\r')
[[ "$target" =~ ^/data/local/tmp/giants27\.[a-zA-Z0-9]{6}$ ]]
"$cc" -std=c++20 -O2 -Ilib/SDL/include -static-libstdc++ -Wl,-z,max-page-size=16384 tests/giants_back_test.cpp -ldl -o "$temp/back"
adb push "$temp/back" "$target/back"
adb shell "chmod 700 $target/back && $target/back"
rm "$temp/back"
for t in saves portal wardrobe equipment motion journal; do
    "$cc" -std=c++20 -O3 -Isrc -static-libstdc++ -Wl,-z,max-page-size=16384 "tests/giants_${t}_test.cpp" -o "$temp/$t"
    adb push "$temp/$t" "$target/$t"
    adb shell "chmod 700 $target/$t"
    rm "$temp/$t"
done
rmdir "$temp"
adb shell "cd /sdcard/Arkeyan/Giants && $target/saves saves saves-backup && $target/journal && $target/portal launcher-cache/portal && $target/equipment launcher-cache/portal && $target/wardrobe launcher-cache/portal && $target/motion launcher-cache/portal"
adb shell "cd $target && rm back saves portal wardrobe equipment motion journal && rmdir $target"
