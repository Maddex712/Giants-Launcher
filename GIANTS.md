# Giants Launcher for Android handhelds

Start with the [APK and first-run instructions](README.md#play-on-your-handheld). The build instructions below are for developers and players who want to compile the drawer against a different compatible runtime. You can skip them if you just want to play.

## Automatic gallery

The first time a verified Xbox 360 Giants ISO is available, the launcher prepares the gallery on the handheld. Watch the **Gallery** status during installation or on Home. The game installer and gallery run separately. The gallery can finish well before the game is playable.

The gallery worker reads the disc without changing it. It stages one batch at a time, publishes complete files and records successful batches in private app storage. The reference disc produced 936 gallery files, about 1.35 GB in total, in addition to the original launcher’s portraits, logo, achievement art and chapter data. The APK includes an offline extraction runtime. No game library or disc image is uploaded.

| Gallery content | Reference disc |
| --- | ---: |
| Animated appearances including alternate editions | 67 |
| Additional walk and victory motions | 97 |
| Special animation previews | 18 |
| Hats and matching icons | 96 |
| Upgrade tiers | 145 |
| Chapter backgrounds | 16 |
| Soul Gem clips | 48 |
| Voice lines, navigation sounds and ambience | 64 |

**Interrupted setup** — Reopen the launcher with the ISO still available. Completed batches are skipped and missing or truncated previews are rebuilt. Resume the game installer separately if Android stopped it.

**Missing or damaged previews** — Open **Launcher options → General → Local gallery**. Use **Check now** to see the counts or **Repair** to rebuild the preview files from your ISO, including files with damaged contents. Repair replaces generated previews. Keep any custom edits backed up. Profiles, figures and saves are separate.

**Low storage** — Free up space on internal storage and reopen the launcher. Keep the ISO accessible even after the gallery has finished. If the disc is stored in the cloud, copy it to the device first.

## Compatibility

| Component | Build 51 |
| --- | --- |
| Device | Android 9+ with an ARM64 user space and graphics drivers compatible with Arkeyan Giants |
| Base launcher | [Arkeyan Launcher 0.10.1](https://github.com/mflr0/Arkeyan-Launcher/tree/997ebf32ac23c205324bde395bfc5a18f02fab3b) |
| Installed game | Giants 0.9.7, package `org.arkeyan.game.giants` |
| Menu source | [Forge 945b5dc](https://github.com/arkeyan-forge/forge/tree/945b5dc2818ab34ddb0d12c46eb8ab22169db89f) |
| Launcher package | `dev.maddex.giants` |

The launcher asks Android for the installed Giants APK. An ISO build can have a different native file hash on each handheld. For Giants 0.9.7, the launcher checks Android’s current signing certificate against the certificate created by its own private builder. Keep the launcher installed when updating. Clearing its private data removes the signing key.

For an existing game signed elsewhere, the public APK accepts the exact reference library with SHA-256 `9472bf28fbc7d6f90ac722bdf210cba4ce884a38fca69b1012f13575d75967f0`. Both paths require a single installed package with one uncompressed ARM64 game library. The launcher runs its own Java code and loads the custom drawer first. An unsupported game or a missing menu stops launch. Back up the shared Arkeyan folder before changing an existing installation.

Newly built Giants APKs route their Android shortcut to Giants Launcher. Launching an older game's separate icon still uses that app's original code. Use **Giants Launcher → Play** after updating, or rebuild the game from the ISO to replace the shortcut.

## Build the launcher

The scripts use macOS, Python 3, Bash, Git, CMake, Ninja, Make, curl, zip, unzip, JDK 17, Android SDK platform 34, build tools 36.0.0, NDK 29.0.14206865 and ADB. Connect one device with USB debugging authorized. Make sure Giants already runs through Arkeyan with your own disc.

```sh
git clone --branch v0.10.1-giants.51 https://github.com/Maddex712/Giants-Launcher.git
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

The packager keeps the original native toolchain and replaces the kit’s game entry activities with a shortcut to the launcher. It updates the kit index, links the drawer against the reference game library and records its size and SHA-256. The [gallery build](tools/gallery/README.md) downloads checksum-pinned build dependencies and compiles an ARM64 audio decoder. The first run creates a signing key and password in `private/`. Keep both backed up privately for future updates. A local build signed with your key cannot update an APK signed with a different key.

### Install

Save and quit Giants first. Back up your shared `Arkeyan` folder and avoid running both launchers together. Grant **All files access** to Giants Launcher when Android prompts you. It uses that access for your existing game, figure collection and save data.

```sh
apksigner verify --verbose --print-certs dist/Giants-Launcher.apk
zipalign -c -P 16 4 dist/Giants-Launcher.apk
adb install --no-incremental -r dist/Giants-Launcher.apk
```

Open **Giants Launcher** and select **Play**.

## Prepare the preview library

The public APK does this automatically. See [Automatic gallery](#automatic-gallery). The legacy desktop utilities remain available for development and comparisons. Never commit disc images, extracted assets, private keys, profiles or saves.

## Verify the installation

For a release check, start on an empty Android device or emulator. Select the ISO from the Android picker and complete both installation prompts. Open the generated Giants icon from Android Home. It should bring up Giants Launcher. Test the launcher icon separately.

1. Start a disposable profile and create two Skylanders. Play with just the second one so the first has no game history. Confirm the wheel still offers the first figure.
2. In Lineup, clear the Skylander, then add a different one. The accessory should remain in place.
3. Start Giants through the launcher. Press Android Back, open Toy Box, clear the accessory and add it back. Verify both slots.
4. Resume. Hold View and aim at the first Skylander, then center the stick and release. Confirm that the equipped figure stayed on the portal.
5. Hold View again and release while aiming at the other Skylander. Reopen the drawer to check the model and the active figure. Quit to the launcher and check that Home reflects that choice.
6. Switch back to your original profile and verify its own lineup.

To check the native library matching rules without an Android device, run these commands with JDK 17.

```sh
mkdir -p build-android/runtime-tests
javac --release 11 -d build-android/runtime-tests android/src/org/arkeyan/launcher/GameRuntime.java tests/GameRuntimeTest.java
java -cp build-android/runtime-tests org.arkeyan.launcher.GameRuntimeTest
```

Check the entry activities after packaging. To verify the game shortcut too, pass the installed game APK from the fresh test as the optional second argument.

```sh
python3 tests/giants_iso_menu_test.py dist/Giants-Launcher.apk
```

For the source-level Odin checks, run `bash tools/giants-test-odin.sh` with the NDK, device, caches and save fixtures ready. The script builds temporary test binaries and removes them after a successful run.

## Recovery

- **No game or custom menu** — Verify the game package and version. Check storage access and the disc location. For games built outside this launcher, see [Compatibility](#compatibility).
- **Missing models** — Check the selected ISO, available storage and the gallery status in General. Use Repair to rebuild locally.
- **Update rejected** — Check the signing certificate. Keep your data backed up and use the same launcher key for updates.
- **Old portal assignments** — The first solo conversion keeps a copy of the previous portal file beside it. Changing a slot leaves the figure file intact.
