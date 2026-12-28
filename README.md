<div align="center">

# Giants Launcher

**Skylanders Giants for Android handhelds**

[![Build 51](https://img.shields.io/badge/release-build_51-ffcb54?style=flat-square)](https://github.com/Maddex712/Giants-Launcher/releases/tag/v0.10.1-giants.51)
![Platform](https://img.shields.io/badge/Android-arm64--v8a-3ddc84?style=flat-square)
![Portal](https://img.shields.io/badge/portal-solo-388bfd?style=flat-square)
[![License](https://img.shields.io/badge/license-MIT-c8d1d9?style=flat-square)](LICENSE)

[Download the APK](https://github.com/Maddex712/Giants-Launcher/releases/download/v0.10.1-giants.51/Giants-Launcher-0.10.1-giants.51-arm64-v8a.apk) · [Setup guide](GIANTS.md) · [Release notes](https://github.com/Maddex712/Giants-Launcher/releases/latest) · [Report a bug](https://github.com/Maddex712/Giants-Launcher/issues/new)

</div>

Pick up where you left off with your last Skylander waiting on the portal. Turn a figure to see its gear, look up the stars you missed in a chapter, or swap in a favorite without leaving the game.

## Play on your handheld

**Install the APK, select your Giants ISO and let the handheld prepare your gallery.** Build 51 reads the original models, animations, hats, gear, backgrounds, voices and Soul Gem movies from your copy of the game. Everything happens locally. No PC, external asset pack or launcher rebuild is required.

1. **Install [Giants Launcher](https://github.com/Maddex712/Giants-Launcher/releases/latest)** and grant storage access. Use Android 9 or newer with a 64-bit ARM system and graphics drivers capable of running Arkeyan Giants. If you already use Arkeyan, back up your shared `Arkeyan` folder first and run one launcher at a time.
2. **Press A on Select ISO** and choose a local Xbox 360 Skylanders Giants `.iso` from internal storage or your SD card. Keep the ISO in place. Allow about 2 GB of extra internal space for previews and tools, in addition to your ISO and the space needed to build the game.
3. **Follow Android’s install prompts.** The gallery prepares alongside the game. Keep the launcher open while setup runs and approve both game installation prompts. If Android asks for permission to install apps, allow it for Giants Launcher. Choose **Retry** if Android interrupted setup during the permission change. If you already have Giants set up, the launcher checks your remembered ISO automatically.
4. **Choose your Skylander.** Open Collection and hold A on a character to create and equip a new figure, or choose an existing one in Lineup. Press **Play** on Home.

[Gallery contents and repair](GIANTS.md#automatic-gallery) · [Compatibility](GIANTS.md#compatibility)

The APK contains the tools to prepare your own files. You supply the game. Saves and existing figure collections stay on your handheld. Windows, SteamOS and iOS cannot run this APK natively.

### Switch Skylanders during play

Press **Android Back** to open the Giants drawer. Choose **Toy Box** to change your figure, or hold **View**, aim at a Skylander with the stick and release View to swap. Center the stick before releasing to cancel. The wheel uses your pins and recent figures. If there’s nobody else to swap to yet, it suggests eligible Skylanders from your Collection without saving over your wheel.

**Fresh ISO install** — Both Android icons open Giants Launcher. Choose **Play** on Home. The custom menu loads automatically.

**Updating from build 50** — Save and quit, then install the update over the existing launcher. Open **Giants Launcher** to play. It can recognize games built by that installation. An old game shortcut can still open the original app until you rebuild Giants with this version. See [Compatibility](GIANTS.md#compatibility) for other installs.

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

These are the default bindings. Some controllers label View as Select or Back.

## Setup and troubleshooting

Use **More → Portal settings** to check the portal mode and **More → Saves & backups** to review backups. See the [installation and build guide](GIANTS.md) for runtime details, automatic previews and recovery. When [reporting compatibility](https://github.com/Maddex712/Giants-Launcher/issues/new), include your handheld model, Android version, game version, which menu appeared and how far you got.

## Project credits

An unofficial fan project built on [Arkeyan Launcher v0.10.1](https://github.com/mflr0/Arkeyan-Launcher/tree/997ebf32ac23c205324bde395bfc5a18f02fab3b) and [Arkeyan Forge](https://github.com/arkeyan-forge/forge/tree/945b5dc2818ab34ddb0d12c46eb8ab22169db89f). Thanks to the contributors who made these ports possible.

[MIT license](LICENSE) · [Launcher notices](THIRD_PARTY_NOTICES.md) · [Forge license](LICENSE-FORGE) · [Forge notices](FORGE_NOTICES.md) · [Gallery tools](tools/gallery/README.md)

Skylanders and its characters belong to their respective owners. This project is independent of Activision and Toys for Bob.
