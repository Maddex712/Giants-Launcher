<div align="center">

# Giants Launcher

**Skylanders Giants for Android handhelds**

[![Build 49](https://img.shields.io/badge/release-build_49-ffcb54?style=flat-square)](https://github.com/Maddex712/Giants-Launcher/releases/tag/v0.10.1-giants.49)
![Platform](https://img.shields.io/badge/Android-arm64--v8a-3ddc84?style=flat-square)
![Portal](https://img.shields.io/badge/portal-solo-388bfd?style=flat-square)
[![License](https://img.shields.io/badge/license-MIT-c8d1d9?style=flat-square)](LICENSE)

[Download the APK](https://github.com/Maddex712/Giants-Launcher/releases/download/v0.10.1-giants.49/Giants-Launcher-0.10.1-giants.49-arm64-v8a.apk) · [Setup guide](GIANTS.md) · [Release notes](https://github.com/Maddex712/Giants-Launcher/releases/latest) · [Report a bug](https://github.com/Maddex712/Giants-Launcher/issues/new)

</div>

Pick up where you left off with your last Skylander waiting on the portal. Turn a figure to see its gear, look up the stars you missed in a chapter, or swap in a favorite without leaving the game.

## Play on your handheld

**One APK for 64-bit ARM Android handhelds.** Build 49 finds Giants where Android installed it. Other handhelds can use the same download, even if their copy of Giants has a different signing key. No PC or launcher rebuild is required to play.

1. **Check your device.** You need Android 9 or newer with `arm64-v8a` support, graphics drivers that can run Arkeyan Giants, and space for the game and its installation files. Performance depends on your CPU, GPU, memory and drivers. Windows, SteamOS and iOS cannot run this APK natively.
2. **Install [Giants Launcher](https://github.com/Maddex712/Giants-Launcher/releases/latest)** and grant storage access. If you already use Arkeyan, back up your shared `Arkeyan` folder first and keep the existing game installed. Run one launcher at a time.
3. **Use your own Xbox 360 copy of Giants.** If you already see **Play**, you're ready. Otherwise open **Game hub → Choose disc**, pick your local Giants `.iso`, then select **Install Giants** when offered. Allow Android to install the game and follow both installation prompts. Keep the disc image in place.
4. **Open Lineup** to choose a figure and start the game from Home. The game, disc image, figures, saves and extracted preview library are separate. For animated models, artwork and movies, follow the [optional desktop extraction guide](GIANTS.md#prepare-the-preview-library).

### Which in-game menu will I get?

The custom drawer and quick swap work with the [matching Giants 0.9.7 runtime](GIANTS.md#compatibility). If the installed game code differs, the launcher opens the standalone game with its own menus. The same version number can cover different builds.

The Odin 3 was the original development handheld. Build 49 was checked on an Android 14 ARM64 emulator at 16:9 and 4:3, including runtime loading after a signing key and install path change. Full gameplay on other handhelds still needs hardware testing.

## One Skylander, one accessory

| Skylander | Item or sidekick |
| --- | --- |
| Your playable character. Pick a specific save when you own multiple copies. | A sidekick, magic item or adventure piece. It stays put while you switch characters. |

Open **Lineup**, highlight a filled slot and press **A** to clear it. Press **A** again to open the picker, choose a figure and confirm. Clearing a slot keeps the figure in Collection. The launcher and in-game Toy Boxes use the same two slots.

When you bring over an older portal, the launcher backs up the old assignment file as `portal.txt.before-solo` before converting it. The former second character stays in Collection. The custom menus omit local multiplayer and online rooms.

## Explore the collection

- **Home** shows the current Skylander's idle animation, level and gold alongside campaign progress.
- **Lineup** groups copies together and lets you prepare three teams for the quick-swap wheel.
- **Collection** brings together 3D previews, hats, upgrade paths, alternate appearances and figure history. The camera turns horizontally at a fixed distance.
- **Guide** tracks Story, Dares and Collections across 16 chapters. Museum, Soul Gems and Records give you other ways to browse.
- **In game** opens a narrow drawer over the right side of the screen. Swap a figure, check achievements, adjust volume or return to the launcher. Gameplay can continue while the drawer is open.

## Controller guide

| Where | Button | Action |
| --- | --- | --- |
| Home | **A** / **X** / **Y** | Play, Lineup or Collection |
| Home | **LT** / **RT** | Open Guide or hide the interface |
| Launcher | **LB** / **RB** | Change tabs |
| Lineup | **D-pad** or **LT** / **RT** | Switch between the two slots |
| Lineup | **A** | Clear a filled slot or choose a figure for an empty slot |
| Lineup or Collection | **X** / **Right stick** | Inspect a Skylander or turn the model left and right |
| In game | **Android Back** | Open the drawer or back out one level |
| Drawer | **Y** / **L3** / **R3** | Previous Skylander, Favorites or Dashboard |
| In game | **Hold View** | Aim and release to swap. Return to center to cancel. |

These are the default bindings. Drawer controls and quick swap require the matching runtime and a launch through Giants Launcher.

## Setup and troubleshooting

Use **More → Portal settings** to check the portal mode and **More → Saves & backups** to review backups. See the [installation and build guide](GIANTS.md) for runtime details, optional previews and recovery. When [reporting compatibility](https://github.com/Maddex712/Giants-Launcher/issues/new), include your handheld model, Android version, game version, which menu appeared and how far you got.

## Project credits

An unofficial fan project built on [Arkeyan Launcher v0.10.1](https://github.com/mflr0/Arkeyan-Launcher/tree/997ebf32ac23c205324bde395bfc5a18f02fab3b) and [Arkeyan Forge](https://github.com/arkeyan-forge/forge/tree/945b5dc2818ab34ddb0d12c46eb8ab22169db89f). Thanks to the contributors who made these ports possible.

[MIT license](LICENSE) · [Launcher notices](THIRD_PARTY_NOTICES.md) · [Forge license](LICENSE-FORGE) · [Forge notices](FORGE_NOTICES.md)

Skylanders and its characters belong to their respective owners. This project is independent of Activision and Toys for Bob.
