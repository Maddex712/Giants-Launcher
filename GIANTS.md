# Giants Launcher for Android handhelds

Start with the [APK and first-run instructions](README.md#play-on-your-handheld). The build instructions below are for developers and players who want to compile the drawer against a different compatible runtime. You can skip them if you just want to play.

## Compatibility

| Component | Build 49 |
| --- | --- |
| Device | Android 9+ with an ARM64 user space and graphics drivers compatible with Arkeyan Giants |
| Base launcher | [Arkeyan Launcher 0.10.1](https://github.com/mflr0/Arkeyan-Launcher/tree/997ebf32ac23c205324bde395bfc5a18f02fab3b) |
| Installed game | Giants 0.9.7, package `org.arkeyan.game.giants` |
| Menu source | [Forge 945b5dc](https://github.com/arkeyan-forge/forge/tree/945b5dc2818ab34ddb0d12c46eb8ab22169db89f) |
| Launcher package | `dev.maddex.giants` |

Android assigns a different install folder to each copy of the game. Build 49 asks Android for the current location at launch. It checks the actual uncompressed `lib/arm64-v8a/libgame.so` before loading it with the menu. The public APK targets SHA-256 `9472bf28fbc7d6f90ac722bdf210cba4ce884a38fca69b1012f13575d75967f0`. The game APK's signing key and install location can vary.

Other game builds run in their own app with the standard Arkeyan menus. Grant storage access to that app too if prompted. The custom drawer, its solo controls, quick swap and launcher-specific chapter and movie hooks require the matching runtime. A local build can target another compatible binary, provided it exports the same Forge menu API and uses the same layout. Never build against an untrusted APK.

## Build the launcher

The scripts use macOS, Bash, Git, CMake, Ninja, JDK 17, Android SDK platform 34, build tools 36.0.0, NDK 29.0.14206865 and ADB. Connect one device with USB debugging authorized. Make sure Giants already runs through Arkeyan with your own disc.

```sh
git clone --branch v0.10.1-giants.49 https://github.com/Maddex712/Giants-Launcher.git
cd Giants-Launcher
git submodule update --init --depth 1
git -C lib/XenonRecomp submodule update --init --depth 1
export ANDROID_HOME="${ANDROID_HOME:-$HOME/Library/Android/sdk}"
export ANDROID_NDK_HOME="$ANDROID_HOME/ndk/29.0.14206865"
export PATH="$ANDROID_HOME/platform-tools:$ANDROID_HOME/build-tools/36.0.0:$PATH"
adb devices
mkdir -p private
```

Copy the original launcher and game APKs from your own installation. Check the package names and versions first. After copying the files you can disconnect the device.

```sh
adb shell dumpsys package org.arkeyan.launcher | grep versionName
adb shell dumpsys package org.arkeyan.game.giants | grep versionName
pull_base() {
    local apk
    apk=$(adb shell pm path "$1" | tr -d '\r' | sed -n 's/^package:\(.*\/base\.apk\)$/\1/p' | head -1)
    test -n "$apk" && adb pull "$apk" "$2"
}
pull_base org.arkeyan.launcher private/launcher.apk &&
pull_base org.arkeyan.game.giants private/game.apk &&
bash tools/giants-build.sh &&
bash tools/giants-pack.sh private/launcher.apk private/game.apk
```

The packager reuses the original launcher toolchain and kit, links the overlay against the native game library and records its size and SHA-256. The first run creates a signing key and password in `private/`. Keep both backed up privately for future updates. A local build signed with your key cannot update an APK signed with a different key.

### Install

Save and quit Giants first. Back up your shared `Arkeyan` folder and avoid running both launchers together. Grant **All files access** to Giants Launcher when Android prompts you. It uses that access for your existing game, figure collection and save data.

```sh
apksigner verify --verbose --print-certs dist/Giants-Launcher.apk
zipalign -c -P 16 4 dist/Giants-Launcher.apk
adb install --no-incremental -r dist/Giants-Launcher.apk
```

Open **Giants Launcher** and select **Play**. Opening the standalone game icon skips the custom in-game menu. If an update changes the native game code, the launcher will use the standalone game until a compatible overlay is available.

## Prepare the preview library

These optional commands assume a local clone with submodules initialized, Android platform tools on your PATH and one connected handheld with USB debugging enabled. You can skip compiling the APK.

The launcher reads `/sdcard/Arkeyan/Giants/launcher-cache/`. A clean installation needs locally prepared assets for animated models, gear, backgrounds, voice lines and movies. Keep the game closed and use your own Giants Xbox 360 image on the handheld. The commands below assume one file matching `/sdcard/Roms/xb360/*Giants*.iso`. They require Python 3.13, a C++20 compiler and FFmpeg.

### Models, scenes and hats

```sh
python3.13 -m venv private/portal-env
source private/portal-env/bin/activate
python -m pip install numpy scipy Pillow colorama soulstruct-havok==1.5.0
mkdir -p private/hats private/poses
clang++ -std=c++20 -O2 -Isrc/shared/art tools/giants-textures.cpp \
  src/shared/art/alchemy_archive.cpp src/shared/art/xenos_texture.cpp \
  src/shared/art/lux_images.cpp -o private/giants-textures
clang++ -std=c++20 -O3 -Isrc/launcher/ui tools/giants-hat-preview.cpp -o private/hats/render
clang++ -std=c++20 -O3 -Isrc -Ilib/stb tools/giants-poses.cpp -o private/render-poses
python tools/giants-models.py
python tools/giants-models.py --extras
python tools/giants-portal.py
python tools/giants-portal.py --wardrobe
python tools/giants-portal.py --equipment
python tools/giants-portal.py --showcase
python tools/giants-portal.py --motions
python tools/giants-hats.py
private/render-poses
cache=/sdcard/Arkeyan/Giants/launcher-cache
adb shell mkdir -p "$cache/models" "$cache/hat-models"
adb push private/models/*.mesh "$cache/models/"
adb push private/hats/icons/*.png "$cache/hat-models/"
adb push private/portal private/wardrobe private/motions private/poses private/scenes "$cache/"
```

If you already have a locally extracted title logo, place it at `launcher-cache/logo.png` on the handheld. The model tools do not make that file.

### Optional audio and Soul Gems

The theater tool writes boot resources and movies directly to the device cache. Check free storage first.

```sh
python tools/giants-cues.py
python tools/giants-cues.py --ambient
adb push private/cues private/ambient /sdcard/Arkeyan/Giants/launcher-cache/
python tools/giants-theater.py
```

Keep your ISO, game APK, extracted files, personal profiles and signing material local.

## Verify the installation

1. Start a disposable profile with copies of your figures.
2. In Lineup, clear the Skylander, then add a different one. The accessory should remain in place.
3. Start Giants through the launcher. Press Android Back, open Toy Box, clear the accessory and add it back. Verify both slots.
4. Open Recent in the drawer and change characters. Quit to the launcher and check that Home reflects that choice.
5. Switch back to your original profile and verify its own lineup.

To check the native library matching rules without an Android device, run these commands with JDK 17.

```sh
mkdir -p build-android/runtime-tests
javac --release 11 -d build-android/runtime-tests android/src/org/arkeyan/launcher/GameRuntime.java tests/GameRuntimeTest.java
java -cp build-android/runtime-tests org.arkeyan.launcher.GameRuntimeTest
```

For the source-level Odin checks, run `bash tools/giants-test-odin.sh` with the NDK, device, caches and save fixtures ready. The script builds temporary test binaries and removes them after a successful run.

## Recovery

- **No game or custom menu** — Verify the game package and version. Check storage access and the disc location. If the standalone game opens, see [Compatibility](#compatibility).
- **Missing models** — Check the cache paths and that the device finished copying the files. The gallery check is under General.
- **Update rejected** — Check the signing certificate. Keep your data backed up and use the same launcher key for updates.
- **Old portal assignments** — The first solo conversion keeps a copy of the previous portal file beside it. Changing a slot leaves the figure file intact.
