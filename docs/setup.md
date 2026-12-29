# Your first trip to Skylands

[Download Build 52 for ARM64 Android](https://github.com/Maddex712/Giants-Launcher/releases/download/v0.10.1-giants.52/Giants-Launcher-0.10.1-giants.52-arm64-v8a.apk) · [Updating](#updating) · [Compatibility](#compatibility) · [Troubleshooting](#troubleshooting)

These screenshots and controls match **Build 52**, the public download. Bring your own **Xbox 360 Skylanders Giants ISO**, a controller and at least **6 GB free beyond the ISO**. Keep the disc image accessible after setup. Everything from game preparation to animated previews runs locally.

## 1. Install the launcher

Open the downloaded APK. If Android asks, allow installation from the app you used to open it. Open Giants Launcher and grant storage access. Android 11 and newer call this **All files access**. The launcher uses shared storage for the disc, figures, profiles and saves. Return to the launcher with Back.

| Check the device | Select ISO on Home |
| --- | --- |
| ![Device report showing controller and graphics support](images/device.png) | ![Home before a disc has been added](images/welcome.png) |

Check the name of your controller, free space and Vulkan version. Press **A** or tap **Continue**. If the controller is missing, connect it before starting Giants. To check again, use **More → Launcher options → General → Device check**.

## 2. Choose the disc

Press **A** on **Select ISO**. In Android's picker, open the folder containing the local disc image on internal storage or your SD card. Select the `.iso` itself. The launcher reads the disc and prepares its artwork.

| Android file picker | Game preparation |
| --- | --- |
| ![Selecting the Xbox 360 ISO](images/picker.png) | ![Compilation progress](images/installing.png) |

Keep the launcher open. Shader translation can take several minutes. The launcher briefly starts a graphics pass to prepare movies and then verifies the finished game. **Gallery ready** means the previews finished. Wait for **Play** before starting a game. A fresh install has one launcher icon.

## 3. Put a Skylander on the portal

| Pick a character | Check your lineup |
| --- | --- |
| ![Collection book showing owned and missing Skylanders](images/collection.png) | ![Lineup with one Skylander and an empty accessory slot](images/lineup.png) |

Press **Y** on Home to open Collection. Hold **A** to create and equip your first Skylander. To switch later, press **X** on Home for Lineup. Press **A** on the occupied slot to clear it, then **A** on the empty slot to choose a replacement. Clearing keeps your figure and its progress. Return Home and choose **Play**.

## 4. Switch during gameplay

| Android Back | Hold View |
| --- | --- |
| ![Giants side drawer](images/drawer.png) | ![Quick swap while playing](images/wheel.png) |

**Back** opens the game drawer. Choose **Toy Box** for the full list. For a quick swap, hold **View** (Select on some controllers), aim with the stick and release View. Center the stick before releasing to cancel. Create a second Skylander if the wheel has no candidates. The level can keep running with the drawer open.

## Updating

1. Save and quit Giants. Copy your shared `Arkeyan` folder somewhere safe, including profiles, figures and saves. Install over the existing launcher to preserve its private signing key. Avoid clearing app data.
2. If a separate game is detected, open **More → Launcher options → General → Older game icon → Copy game**. The launcher checks the saves for a backup and verifies the copied game. A game built with an unrecognized key or a different runtime may require selecting your ISO again.
3. Start **Play** from Giants Launcher. Confirm the right profile, figures, progress and Back menu. Only then consider holding **Review removal**. Android asks before uninstalling the separate game package. Uninstalling deletes its app-private data. You can leave it installed.
4. For later releases, choose **Check now** in General. Select **Update** if available and approve installation in Android. The launcher checks the release digest, APK version, package and signer. You can turn off startup checks.

## Saves and recovery

**More → Launcher options → General → Before playing** controls pre-launch backups and the separate **Save snapshots** schedule. Choose After play, Daily, Weekly or Off. Scheduled checks run while the launcher is open and Giants is closed. Only changed saves are copied. Use **More → Saves & backups** to back up now or restore a snapshot. Keep a separate copy of the full shared folder when changing devices.

## Compatibility

| Setup | Build 52 checks |
| --- | --- |
| AYN Odin 3 · Android 15 | Updated an existing install, detected Odin Controller, copied and verified the existing game, reached title, opened the drawer and Toy Box, returned Home and compared saved files. |
| Android 14 · ARM64 emulator | Clean ISO setup, gallery, controller with keyboard attached, Collection, Lineup, launch and custom game menu. The demo uses a disposable profile. |
| Other ARM64 Android handhelds | Android 9 or newer, 64-bit Android userspace and Vulkan 1.1 or newer. GPU drivers, memory and sustained performance vary. Individual models need testing. |
| Other systems | No native Windows, SteamOS, iOS, x86 or 32-bit Android APK. |

Allow at least **6 GB free beyond your ISO** for a new setup. The reference gallery uses about 1.35 GB. The device check reports total RAM and warns below 3.5 GB. Passing this check does not predict frame rate. The controller checks used automated inputs. Physical stick feel, speaker output and vibration still need hands-on confirmation.

## Troubleshooting

- **No controller shown** — Switch the handheld to gamepad mode, reconnect Bluetooth or USB, then reopen Device check. A connected keyboard can still change button prompts.
- **Setup interrupted** — Check storage access and free space, reselect the same local disc and retry. Completed gallery batches can be reused. Use **Show details** to identify the last build step.
- **Missing models or hats** — Keep the ISO mounted. Use **General → Local gallery → Check now** and **Repair**. [See the reference counts](../GIANTS.md#automatic-gallery).
- **Old game menu** — Launch through **Giants Launcher → Play**. A separate legacy game icon can still open the old app. See [Updating](#updating).
- **Update blocked** — Check connectivity, space and Android's install permission. If Android reports a signer mismatch, keep the original app and back up your data before making any changes.

[Report a problem](https://github.com/Maddex712/Giants-Launcher/issues/new) with your handheld, Android version, controller mode and the last successful step. Remove personal paths. Keep games, keys, saves and figure files private.
