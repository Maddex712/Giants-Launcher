#!/bin/bash
# Package our native frontend alongside the user's unmodified toolchain and install kit.
set -euo pipefail
cd "$(dirname "$0")/.."
sdk=${ANDROID_HOME:-$HOME/Library/Android/sdk}
ndk=${ANDROID_NDK_HOME:-$sdk/ndk/29.0.14206865}
bt="$sdk/build-tools/36.0.0"
jar="${ANDROID_JAR:-$sdk/platforms/android-34/android.jar}"
b="$PWD/build-android"
w="$b/giants"
stock=${1:-../original/launcher.apk}
mkdir -p "$w/classes" "$w/pack/lib/arm64-v8a" private dist
if [[ ! -e "$w/pack/assets/kit.zip" ]]; then
  "$bt/apksigner" verify "$stock"
  "$bt/aapt" dump badging "$stock" | grep -E "^package: name='org.arkeyan.launcher'.*versionName='0.10.1'" >/dev/null
  unzip -oq "$stock" 'lib/arm64-v8a/*.so' assets/kit.zip -x 'lib/arm64-v8a/libmain.so' -d "$w/pack"
fi
# Pin the native code used to link the menu, independent of device and signing key.
"$bt/apksigner" verify "${2:-../original/game.apk}"
# Build a clean class tree so deleted fallback activities never reach the APK.
classes=$(mktemp -d "$w/classes.XXXXXX")
trap 'rm -rf "$classes"' EXIT
mkdir -p "$classes/redirect" "$classes/dex" "$classes/launcher"
javac --release 11 -classpath "$jar" -d "$classes/redirect" android/game/*.java
"$bt/d8" --release --min-api 28 --lib "$jar" --output "$classes/dex" "$classes/redirect/org/arkeyan/game/"*.class
# Only replace the generated game icon's Java entry points. Keep the native kit intact.
python3 tools/giants-entry.py "$w/pack/assets/kit.zip" "$classes/dex/classes.dex"
"$ndk/toolchains/llvm/prebuilt/darwin-x86_64/bin/aarch64-linux-android28-clang++" -std=c++17 -O2 -fPIC -shared -static-libstdc++ -Wl,-z,max-page-size=16384 -Ilib/SDL/include android/giants_back.cpp -ldl -o "$w/pack/lib/arm64-v8a/libgiantsback.so"
ANDROID_NDK_HOME="$ndk" bash tools/gallery/build.sh
bash tools/giants-ui.sh "${2:-../original/game.apk}" "$w/pack/lib/arm64-v8a/libgiantsui.so"
runtime="$b/odin/libgame.so"
sha=$(shasum -a 256 "$runtime" | cut -d' ' -f1)
[[ "$sha" =~ ^[0-9a-f]{64}$ ]]
printf 'package org.arkeyan.launcher; final class RuntimeBuild { static final long SIZE = %sL; static final String SHA256 = "%s"; }\n' "$(wc -c < "$runtime" | tr -d ' ')" "$sha" > "$w/RuntimeBuild.java"
javac -nowarn --release 11 -encoding utf-8 -classpath "$jar" -d "$classes/launcher" lib/SDL/android-project/app/src/main/java/org/libsdl/app/*.java android/src/org/arkeyan/launcher/*.java "$w/RuntimeBuild.java"
find "$classes/launcher" -name '*.class' -print0 | xargs -0 "$bt/d8" --release --min-api 28 --lib "$jar" --output "$w/pack"
mkdir -p "$w/res"
cp -R android/res/. "$w/res/"
if [[ -f private/giants-icon.png ]]; then
  cp private/giants-icon.png "$w/res/mipmap-xxxhdpi/ic_launcher.png"
fi
"$bt/aapt2" compile --dir "$w/res" -o "$w/res.zip"
"$bt/aapt2" link -o "$w/base.apk" -I "$jar" --manifest android/AndroidManifest.xml -R "$w/res.zip" --version-code "$(( $(date +%s) - 1735689600 ))" --version-name "0.10.1-giants.51"
"$ndk/toolchains/llvm/prebuilt/darwin-x86_64/bin/llvm-strip" -o "$w/pack/lib/arm64-v8a/libmain.so" "$b/libmain.so"
(cd "$w/pack" && zip -q -1 "$w/base.apk" classes.dex lib/arm64-v8a/lib{gallery,gallery-audio,gallery-hat,gallery-poses,gallery-textures,arkeyan-builder,clang,dxcompiler,giantsback,giantsui,lld-gnu-ld,main,xenonrecomp,xenosrecomp}.so && zip -q -0 "$w/base.apk" assets/kit.zip assets/gallery.zip)
"$bt/zipalign" -f -P 16 4 "$w/base.apk" "$w/aligned.apk"
if [[ ! -e private/giants.jks ]]; then
  umask 077
  openssl rand -hex 24 > private/giants.pass
  keytool -genkeypair -keystore private/giants.jks -storepass:file private/giants.pass -keypass:file private/giants.pass -alias launcher -keyalg EC -groupname secp256r1 -validity 10000 -dname CN=Giants
fi
apk=dist/Giants-Launcher.apk
"$bt/apksigner" sign --ks private/giants.jks --ks-pass file:private/giants.pass --ks-key-alias launcher --out "$apk" "$w/aligned.apk"
"$bt/apksigner" verify --verbose "$apk"
"$bt/zipalign" -c -P 16 4 "$apk"
