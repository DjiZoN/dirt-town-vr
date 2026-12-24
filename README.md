# Dirt Town VR

![Dirt Town VR](images/banner.jpg)

Play [Dirt Town](https://www.nexusmods.com/games/dirttown) in a VR headset, with true stereo 3D and head tracking: in the cab, on foot and on the dirt bike.

**[Download on Nexus Mods](https://www.nexusmods.com/dirttown/mods/677)** · [Français](#français)

> **Early version, tested on one setup only:** a Meta Quest 3S using Steam Link, with the headset connected to the laptop's own Wi-Fi (no router), on an RTX 3070 Ti laptop.

| | |
|---|---|
| ![Excavator](images/excavator.jpg) | ![Bulldozer](images/bulldozer.jpg) |
| ![Dirt bike](images/dirt-bike.jpg) | ![Menus](images/menus.jpg) |

## Features

- True stereo 3D: the world is drawn twice, once per eye
- Head tracking: turn, tilt and lean
- Cab view in the machines, first person on foot and on the dirt bike
- Menus and messages that stay still in front of you, at a distance you choose
- Start SteamVR before the game to play in VR. Leave it closed to play on your screen as usual

## Limits

- Single player only
- Oculus Touch controllers: experimental, only on the `manettes-oculus` branch (0.8.1)
- Only for game build `8bc760ee0dcf` (Dirt Town 0.2.0). On any other build the mod stays off
- About 40 frames per second on the dirt bike, 35 on foot and 30 in the machines on the laptop above

## Install

1. Install the [Dirt Town Community Loader](https://www.nexusmods.com/dirttown/mods/575).
2. Download the ZIP from [Nexus Mods](https://www.nexusmods.com/dirttown/mods/677) or from [Releases](../../releases). The green "Code" button gives you the source code, not the ready-to-use mod.
3. Extract it into the game's `mods` folder. You must end up with `mods\vr_quest\mod.toml`.
4. Start SteamVR, then the game. Press `Delete` to recentre the view.

## Keys

| Key | Action |
|---|---|
| `Delete` | Recentre. Hold 1 second to disconnect the headset |
| `Shift` + `Delete` | Immersive view / big flat screen |
| `Ctrl` + `Up` / `Down` | Menus closer / farther |
| `Alt` + `Up` / `Down` | More / less 3D depth |
| `Alt` + `Shift` + `Up` / `Down` | Sharper / faster image |
| `Alt` + `Shift` + `Right` / `Left` | Dirt bike: smoother / more direct |
| `Ctrl` + `Shift` + `Up` / `Down` | Dirt bike: lean more / less |
| `Ctrl` + `Right` / `Left` | Dirt bike: eyes forward / back |
| `Ctrl` + `Shift` + `Right` / `Left` | Dirt bike: eyes up / down |

Every key can be changed in `mod_configs\vr_quest.ini`.

## Oculus Touch controllers (experimental)

Work in progress. The game sees the Touch controllers as one Xbox controller, so your gamepad bindings apply.

| Touch | Xbox |
|---|---|
| Sticks, stick clicks, triggers, A B X Y | Same |
| Grip buttons | `LB` / `RB`, or grab a lever (below) |
| Left stick click held + right stick | D-pad |
| Menu button | `Start`. Hold half a second for `Back` |

**Menus:** a laser comes out of your hand. Trigger = click, that hand's stick up / down = scroll. Pull the other trigger to switch hands.

**Grabbing the levers:** squeeze the grip button and move your hand. Where you squeeze is neutral, about 8 cm is full lever, letting go returns to neutral. Bulldozer and excavator: both hands. Loader: right hand only.

Settings: `touch`, `touch_laser`, `touch_leviers`, `touch_course` (hand travel in cm) and `touch_lb` (right lever sends `LB` + right stick, or the right stick alone).

## Report a problem

Open an issue and attach `mods\vr_quest\journal_vr.log`. Tell me your headset and how it is connected to your PC.

## Build

You need Windows and Visual Studio 2019 Build Tools (C++). Run `batir_mod.bat`: it builds the two DLLs into `mod\` and runs the checks, which do not need the game or a headset. For another Visual Studio version, change the `vcvars64.bat` path at the top of that file. The code comments are in French.

| File | Role |
|---|---|
| `socle.cpp` | Base DLL: hooks into the game through the loader, reloads the core while the game runs |
| `vr_quest.cpp` | Core: camera, keys, settings |
| `casque.h` | Headset, through OpenXR |
| `manettes.h` | Touch controllers: virtual Xbox controller, grabbed levers |
| `laser.h` | Laser pointer for the menus |
| `relief.h`, `image.h` | One image per eye, menus |
| `tete.h`, `cadence.h`, `journal.h` | Head math, frame pacing, log file |
| `verif_*` | Checks |

## Use of AI

Most of the code was written with an AI assistant, Claude (Anthropic). I came up with the mod, decided how it should work and tested it in the game with my own headset.

## Credits and licences

- Dirt Town Community Loader SDK header (`sdk/modloader.h`): Dirt Town Community, based on the Dirt Town Mod Loader by keemm4 / veilednet, [MIT](sdk/LICENSE_community_loader.txt)
- OpenXR headers and loader (`sdk/openxr_khronos`, `mod/casque/openxr_loader.dll`): The Khronos Group, [Apache 2.0](sdk/openxr_khronos/LICENSE)
- My own code has no open source licence for now. Please ask me before you reuse it or share a modified version

Unofficial fan mod, not affiliated with the developers of Dirt Town.

Playing with it on Twitch or YouTube? Tell me on Discord: **djizon**

## Français

Ce mod permet de jouer à Dirt Town dans un casque VR, avec un vrai relief : dans les machines, à pied et en moto. Il a été testé seulement avec un Meta Quest 3S et Steam Link, en solo.

**Installation :** installe le [Dirt Town Community Loader](https://www.nexusmods.com/dirttown/mods/575), puis extrais le [fichier du mod](https://www.nexusmods.com/dirttown/mods/677) dans le dossier `mods` du jeu. Démarre SteamVR, puis le jeu.

**Un problème ?** Ouvre une « issue » et joins le fichier `mods\vr_quest\journal_vr.log`.

**Manettes Oculus Touch (essai, branche `manettes-oculus`) :** le jeu les voit comme une manette Xbox. Dans les menus, vise avec le laser et clique avec la gâchette. Dans le bulldozer et la pelle, serre la poignée pour tenir un levier et pousse-le avec la main ; dans la chargeuse, avec la main droite seulement.
