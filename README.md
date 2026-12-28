<div align="center">

# Giants Launcher

**Skylanders Giants on the AYN Odin 3**

[![Build 48](https://img.shields.io/badge/first_release-build_48-ffcb54?style=flat-square)](https://github.com/Maddex712/Giants-Launcher/releases/tag/v0.10.1-giants.48)
![Platform](https://img.shields.io/badge/Android-arm64--v8a-3ddc84?style=flat-square)
![Portal](https://img.shields.io/badge/portal-solo-388bfd?style=flat-square)
[![License](https://img.shields.io/badge/license-MIT-c8d1d9?style=flat-square)](LICENSE)

[First release](https://github.com/Maddex712/Giants-Launcher/releases/latest) · [Build for your Odin](GIANTS.md) · [Report a bug](https://github.com/Maddex712/Giants-Launcher/issues/new)

</div>

Pick up where you left off with your last Skylander waiting on the portal. Turn a figure to see its gear, look up the stars you missed in a chapter, or swap in a favorite without leaving the game.

> [!IMPORTANT]
> **Build 48 is device-specific.** The signed APK was packaged for one Odin's installed Giants runtime. A different game certificate or Android install path can prevent the game or overlay from loading. For your own handheld, [build against your installed game](GIANTS.md#build-the-launcher). You need your own copy of Giants. The game, figures, saves and extracted preview library are separate.

## One Skylander, one accessory

| Skylander | Item or sidekick |
| --- | --- |
| Your playable character. Pick a specific save when you own multiple copies. | A sidekick, magic item or adventure piece. It stays put while you switch characters. |

Open **Lineup**, highlight a filled slot and press **A** to clear it. Press **A** again to open the picker, choose a figure and confirm. Clearing a slot keeps the figure in Collection. The launcher and in-game Toy Boxes use the same two slots.

When you bring over an older portal, the launcher backs up the old assignment file as `portal.txt.before-solo` before converting it. The former second character stays in Collection. Local multiplayer and online rooms are disabled in this build.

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

These are the default bindings. Start the game through Giants Launcher to use the drawer and quick swap.

## Before you play

1. Back up the shared `Arkeyan` folder, including Collection, profiles, saves and portal assignments.
2. Keep the original Arkeyan installation for game updates. The two launchers use the same files, so run one at a time.
3. Follow the [build and cache guide](GIANTS.md). Allow file access on Android so the launcher can read your existing installation.
4. Open **More → Portal settings** to check the portal mode. Use **More → Saves & backups** to review backups.

## Project credits

An unofficial fan project built on [Arkeyan Launcher v0.10.1](https://github.com/mflr0/Arkeyan-Launcher/tree/997ebf32ac23c205324bde395bfc5a18f02fab3b) and [Arkeyan Forge](https://github.com/arkeyan-forge/forge/tree/945b5dc2818ab34ddb0d12c46eb8ab22169db89f). Thanks to the contributors who made these ports possible.

[MIT license](LICENSE) · [Launcher notices](THIRD_PARTY_NOTICES.md) · [Forge license](LICENSE-FORGE) · [Forge notices](FORGE_NOTICES.md)

Skylanders and its characters belong to their respective owners. This project is independent of Activision and Toys for Bob.
