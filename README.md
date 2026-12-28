<div align="center">

# Giants Launcher

**Skylanders Giants for Android handhelds**

[![Build 52](https://img.shields.io/badge/release-build_52-ffcb54?style=flat-square)](https://github.com/Maddex712/Giants-Launcher/releases/tag/v0.10.1-giants.52)
![Platform](https://img.shields.io/badge/Android-arm64--v8a-3ddc84?style=flat-square)
![Portal](https://img.shields.io/badge/portal-solo-388bfd?style=flat-square)
[![License](https://img.shields.io/badge/license-MIT-c8d1d9?style=flat-square)](LICENSE)

[![Total release downloads](https://img.shields.io/github/downloads/Maddex712/Giants-Launcher/total?style=flat-square&label=Downloads&color=brightgreen)](https://github.com/Maddex712/Giants-Launcher/releases)
[![Stars](https://img.shields.io/github/stars/Maddex712/Giants-Launcher?style=flat-square&label=Stars&logo=github)](https://github.com/Maddex712/Giants-Launcher/stargazers)
[![Buy Me a Coffee](https://img.shields.io/badge/Buy%20Me%20a%20Coffee-Maddex712-FFDD00?style=flat-square&logo=buymeacoffee&logoColor=black)](https://buymeacoffee.com/maddex712)

[Download the APK](https://github.com/Maddex712/Giants-Launcher/releases/download/v0.10.1-giants.52/Giants-Launcher-0.10.1-giants.52-arm64-v8a.apk) · [Illustrated setup](docs/setup.md) · [Release notes](https://github.com/Maddex712/Giants-Launcher/releases/latest) · [Report a bug](https://github.com/Maddex712/Giants-Launcher/issues/new)

</div>

Pick up where you left off with your last Skylander waiting on the portal. Turn a figure to see its gear, look up the stars you missed in a chapter, or swap in a favorite without leaving the game.

<p align="center">
  <a href="https://github.com/Maddex712/Giants-Launcher/releases/download/v0.10.1-giants.52/Giants-Launcher-Portal-Master.mp4"><img src="docs/images/portal-master.webp" width="23%" alt="Portal Master trailer preview. Download the full video with sound."></a>
  <a href="docs/images/home.png"><img src="docs/images/home.png" width="73%" alt="Home with Thumpback on the portal"></a>
</p>

<div align="center">

**[Portal Master trailer with sound (15s, MP4)](https://github.com/Maddex712/Giants-Launcher/releases/download/v0.10.1-giants.52/Giants-Launcher-Portal-Master.mp4)** · [English captions](https://github.com/Maddex712/Giants-Launcher/releases/download/v0.10.1-giants.52/Giants-Launcher-Portal-Master.srt)

</div>

[Watch the silent gameplay demo](https://github.com/Maddex712/Giants-Launcher/releases/download/v0.10.1-giants.52/Giants-Launcher-52-demo.mp4) · [Handheld compatibility](docs/setup.md#compatibility) · [Moving from a previous build](docs/setup.md#updating)

## Play on your handheld

**Install the APK, select your Giants ISO and let your handheld prepare the game.** Build 52 keeps the game inside Giants Launcher. One Android app, one icon. Your own Xbox 360 disc supplies the models, animations, hats, gear, backgrounds, voices and Soul Gem movies.

1. Install the [ARM64 APK](https://github.com/Maddex712/Giants-Launcher/releases/latest) on a compatible Android handheld. Allow storage access and check your controller on the device screen.
2. Press **A** on **Select ISO** and choose your local Skylanders Giants `.iso`. Keep it accessible. Allow at least 6 GB of working space beyond your disc image.
3. Keep Giants Launcher open through shader translation, compilation and movie preparation. The Gallery can finish first. Wait for **Play** on Home.
4. Press **Y** for Collection. Hold **A** on a Skylander to create and equip your first figure. Return Home and press **Play**.

[Follow the illustrated walkthrough](docs/setup.md) · [Gallery contents and repair](GIANTS.md#automatic-gallery)

The APK includes the tools to prepare your files on the handheld. You supply the game. No computer is needed. Windows, SteamOS and iOS cannot run this APK natively.

### Switch Skylanders during play

Press **Android Back** to open the Giants drawer. Choose **Toy Box** to change your figure, or hold **View**, aim at a Skylander with the stick and release View to swap. Center the stick before releasing to cancel. The wheel uses your pins and recent figures. If there’s nobody else to swap to yet, it suggests eligible Skylanders from your Collection without saving over your wheel.

![Quick swap in Giants](docs/images/wheel.png)

**Already playing?** Save and quit, back up your shared `Arkeyan` folder, then install over your existing launcher. Use **More → Launcher options → General → Copy game** if offered. Test **Play** before considering removal of a separate game app. [Migration details](docs/setup.md#updating)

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

| Collection book | Figure mastery |
| --- | --- |
| ![Collection with Eruptor selected](docs/images/collection.png) | ![Thumpback mastery](docs/images/mastery.png) |
| Browse by element and see which figures you still need. | Inspect an owned figure and press **Start**. Upgrades, equipped hat and Heroic Challenges come from the figure. Check off quests manually. |

**Save snapshots** can run after play, daily or weekly while the launcher is open. **Launcher options → General** also checks GitHub for new versions. You choose when to download and confirm an update.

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
