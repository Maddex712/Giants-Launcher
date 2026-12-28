#!/bin/bash
# Minimal, standalone LGPL FFmpeg executable. Run from the unpacked source tree.
set -eu
toolchain=$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/darwin-x86_64/bin
export PATH="$toolchain:$PATH"
./configure --enable-cross-compile --arch=aarch64 --target-os=android \
  --cc=aarch64-linux-android28-clang --cxx=aarch64-linux-android28-clang++ \
  --ar=llvm-ar --ranlib=llvm-ranlib --strip=llvm-strip --nm=llvm-nm \
  --extra-ldflags="-Wl,-z,max-page-size=16384" --enable-pic --disable-autodetect \
  --disable-everything --disable-doc --disable-debug --disable-network --disable-ffplay --disable-ffprobe \
  --enable-ffmpeg --enable-protocol=file,pipe --enable-demuxer=wav --enable-muxer=wav \
  --enable-decoder=xma2,pcm_s16le --enable-parser=xma --enable-encoder=pcm_s16le \
  --enable-filter=volume,afade,aresample,aformat,atrim,anull
make -j8 ffmpeg
