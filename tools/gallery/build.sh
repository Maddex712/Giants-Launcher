#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
src=$PWD
work=$src/build-android/gallery
deps=${GALLERY_DEPS:-$work/deps}
out=$src/build-android/giants/pack
bin=$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/darwin-x86_64/bin
libs=$out/lib/arm64-v8a
mkdir -p "$deps" "$libs" "$out/assets"
cd "$deps"
while read -r sha name; do
    if [[ ! -f "$name" ]]; then
        case "$name" in
            target-*) base=https://repo.maven.apache.org/maven2/com/chaquo/python/target/3.13.16-0 ;;
            ffmpeg-*) base=https://ffmpeg.org/releases ;;
            *) project=${name%%-*}; base="https://chaquo.com/pypi-13.1/${project//_/-}" ;;
        esac
        curl -fLsS --retry 3 "$base/$name" -o "$name.tmp"
        mv "$name.tmp" "$name"
    fi
done < "$src/tools/gallery/dependencies.sha256"
shasum -a256 -c "$src/tools/gallery/dependencies.sha256"
if [[ ! -x ffmpeg-7.1.3/ffmpeg || "$src/tools/gallery/audio.sh" -nt ffmpeg-7.1.3/ffmpeg ]]; then
    tar -xf ffmpeg-7.1.3.tar.xz
    (cd ffmpeg-7.1.3 && bash "$src/tools/gallery/audio.sh")
fi
cp ffmpeg-7.1.3/ffmpeg "$libs/libgallery-audio.so"
rm -rf "$work/home"
home=$work/home
py=$home/lib/python3.13
mkdir -p "$py/lib-dynload" "$home/tools" "$home/native"
unzip -oq target-3.13.16-0-stdlib.zip -d "$py"
unzip -oq target-3.13.16-0-arm64-v8a.zip -d "$work/runtime"
cp "$work/runtime/lib-dynload/arm64-v8a/"*.so "$py/lib-dynload/"
cp "$work/runtime/jniLibs/arm64-v8a/"*.so "$home/native/"
cp "$bin/../sysroot/usr/lib/aarch64-linux-android/libc++_shared.so" "$home/native/"
while read -r sha name; do
    case "$name" in
        *.whl) unzip -oq "$name" -d "$py/site-packages" ;;
    esac
done < "$src/tools/gallery/dependencies.sha256"
cp "$py/site-packages/chaquopy/lib/"*.so* "$home/native/"
cp ffmpeg-7.1.3/COPYING.LGPLv2.1 "$home/FFmpeg-LGPL.txt"
cd "$src"
cp -R tools/gallery/licenses "$home/"
cp "$ANDROID_NDK_HOME/NOTICE" "$home/licenses/Android-NDK.txt"
cp tools/giants-{portal,cues,hats}.py tools/giants_equipment.py tools/gallery/*.py "$home/tools/"
cp lib/forge/tools/shaders/xdvdfs.py "$home/tools/"
"$bin/aarch64-linux-android28-clang" -O2 -Wl,-z,max-page-size=16384 tools/gallery/main.c -L"$home/native" -lpython3.13 -o "$libs/libgallery.so"
cc=("$bin/aarch64-linux-android28-clang++" -std=c++20 -O3 -static-libstdc++ -Wl,-z,max-page-size=16384 -Isrc/shared/art -Isrc/launcher/ui -Isrc -Ilib/stb)
"${cc[@]}" tools/giants-textures.cpp src/shared/art/{alchemy_archive,xenos_texture,lux_images}.cpp -o "$libs/libgallery-textures.so"
"${cc[@]}" tools/giants-hat-preview.cpp -o "$libs/libgallery-hat.so"
"${cc[@]}" tools/giants-poses.cpp -o "$libs/libgallery-poses.so"
rm -f "$out/assets/gallery.zip"
(cd "$home" && zip -qr -1 "$out/assets/gallery.zip" .)
"$bin/llvm-strip" "$libs"/libgallery*.so
