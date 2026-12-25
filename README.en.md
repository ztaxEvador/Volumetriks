# Volumetriks

**Volumetric explosions, fire and smoke for GTA VI on PC, with an air strike and a true-to-scale nuclear bomb.**

[Français](README.md) · English

![1000 kt nuclear explosion, then 20 kt](docs/nucleaire.png)

*Images from the mod's test bench, not from the game.*

## Effects

- **Nuclear bomb** from 1 to 1000 kt and **air strike** with 1 to 8 bombs, on your waypoint
- The game's **explosions and fires** replaced with volumes
- **Tyre smoke and dust** depending on the surface
- **Gunfire**: muzzle smoke and dust at impacts
- **Fighter jets**: condensation over the wings
- **Blast** that throws vehicles, pedestrians and objects

| Fires | Tyres | Jet |
|---|---|---|
| ![Burning objects](docs/feu.png) | ![Skidding on nine surfaces](docs/surfaces.png) | ![Condensation](docs/avion.png) |

## Installation

**Requirements:** GTA VI 1.0.2.1, VISE, an NVIDIA RTX card, **DLSS and Ray Reconstruction enabled**. Tested with Vodka. This repository provides neither the game nor a launcher.

1. Close the game and back up your save.
2. Download the latest [Release](../../releases).
3. Copy `volumetriks.asi` and `volumetriks.ini` into the `plugins` folder.
4. Remove `airstrike.asi` and `fumee_drift.asi` if they are there.

## How to use

Set a waypoint, open the menu with `F3`, arm a bomb with `Enter`, then fire with `F7`. Stay more than 100 m away from a strike and more than 2 km away from a 20 kt bomb.

![Mod menu](docs/menu.png)

Settings are explained in `volumetriks.ini` (in French) and reloaded in game.

- **Game stutters?** Set `Resolution = 0.5`.
- **No volumetric effects?** Check Ray Reconstruction, then `plugins\volumetriks.log`.

Building, measurements and details: [development notes](docs/DEVELOPPEMENT.md) (in French).

## Credits

- **[robin00795](https://github.com/robin00795)**: tyre smoke, the DLSS hook and part of the engine come from **[gta6-volumetric-drift-smoke](https://github.com/robin00795/gta6-volumetric-drift-smoke)**, with permission. Thank you!
- **[MinHook](https://github.com/TsudaKageyu/minhook)** by Tsuda Kageyu ([BSD licence](src/minhook/LICENSE.txt)), and **VISE**.

No licence is granted for now: please ask before reusing this code. Fan project, not affiliated with Rockstar Games or Take-Two.
