<p align="center"><img src="docs/icone.png" alt="Volumetriks icon" width="220"></p>

# Volumetriks

**Volumetric explosions, fire and smoke for GTA VI on PC, with an air strike and a true-to-scale nuclear bomb.**

This mod was created with AI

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

![Three explosion variants](docs/explosions_variantes.png)

| Fires | Tyres | Jet |
|---|---|---|
| ![Burning objects](docs/feu.png) | ![Skidding on nine surfaces](docs/surfaces.png) | ![Condensation](docs/avion.png) |

## Requirements

- GTA VI 1.0.2.1 on PC (tested with Vodka)
- VISE
- NVIDIA RTX graphics card
- **DLSS and Ray Reconstruction enabled**

This repository provides neither the game nor a launcher.

## How to use

Set a waypoint, open the menu with `F3`, arm a bomb with `Enter`, then fire with `F7`. Stay more than 100 m away from a strike and more than 2 km away from a 20 kt bomb.

![Mod menu](docs/menu.png)

Settings are explained in `volumetriks.ini` (in French) and reloaded in game.

- **Game stutters?** Set `Resolution = 0.5`.
- **No volumetric effects?** Check Ray Reconstruction, then `plugins\volumetriks.log`.

Building, measurements and details: [development notes](docs/DEVELOPPEMENT.md) (in French).

## Credits

- [gta6-volumetric-drift-smoke](https://github.com/robin00795/gta6-volumetric-drift-smoke)
- Volumetric Drift Smoke (Cyberpunk 2077)
- [MinHook](https://github.com/TsudaKageyu/minhook)
- VISE

Sounds from [HBombs](https://steamcommunity.com/workshop/filedetails/?id=668552230) were used
