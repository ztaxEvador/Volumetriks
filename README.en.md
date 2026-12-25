# Volumetriks

**Volumetric explosions, fire and smoke for GTA VI on PC, with an air strike and a true-to-scale nuclear bomb.**

[Français](README.md) · English

![1000 kt nuclear explosion at 1.5 km and 4 km, then 20 kt](docs/nucleaire.png)

Part of this mod is built on **[gta6-volumetric-drift-smoke](https://github.com/robin00795/gta6-volumetric-drift-smoke)** by **[robin00795](https://github.com/robin00795)**. Many thanks to its author! Details are in the [credits](#credits).

> Images on this page come from the mod's test bench (simplified scenery), not from the game.

## What the mod does

### Your bombs
- **Kaboom (nuclear, 1 to 1000 kt)**: flash, fireball, shock wave at the speed of sound and a true-to-scale mushroom cloud. The dust follows the terrain.
- **Kaboom strike (air strike)**: 1 to 8 bombs fall in a line on your waypoint.
- **Blast**: vehicles, pedestrians and objects are thrown according to yield and distance, and traffic stops for a while.

### Game effects, replaced
- **Explosions**: cars, grenades, tankers or planes. Size depends on what blows up, with six variants, on the ground or in the air.
- **Fires**: volumetric flames and smoke, which go out when the object sinks.
- **Tyres**: rubber smoke, dust and debris, depending on the surface.
- **Gunfire**: muzzle smoke and dust at impacts.
- **Fighter jets**: condensation over the wings when you pull back on the stick.
- **Interactive smoke**: vehicles, pedestrians, helicopters and explosions push it around.

Every effect can be turned off in the menu.

| Explosions | Fires |
|---|---|
| ![Air strike bombs](docs/frappe.png) | ![Burning objects](docs/feu.png) |

| Tyres by surface | Fighter jet |
|---|---|
| ![Skidding on nine surfaces](docs/surfaces.png) | ![Condensation on a fighter jet](docs/avion.png) |

## Requirements

| | |
|---|---|
| Game | GTA VI 1.0.2.1 on PC |
| Compatibility | developed and tested with Vodka; LMB 0.8.1 or newer untested |
| Mod loader | VISE |
| Graphics card | NVIDIA RTX |
| Game options | **DLSS and Ray Reconstruction enabled** |

This repository only contains the mod: no game, no game files, no launcher, and no help is given to obtain them.

Without Ray Reconstruction, bombs use the game's own explosion effects, with no volumes.

## Installation

1. Close the game.
2. Download the latest version from [Releases](../../releases).
3. Copy `volumetriks.asi` and `volumetriks.ini` into the `plugins` folder (`LMB\bin\plugins` with LMB).
4. Start the game, then pick your language on first launch.

**Before you start:**
- Back up your save.
- Remove `airstrike.asi` (the mod's old name) and `fumee_drift.asi` (does the same job as this mod's tyre smoke).
- The mod is meant for playing alone. It has never been tried online.

**To uninstall**, delete everything starting with `volumetriks` from the `plugins` folder.

## How to use

1. Set a waypoint on the map.
2. Open the menu with `F3`, then **Atomik**.
3. Pick a bomb, adjust it with `Left` / `Right`, then arm it with `Enter`.
4. Fire with `F7`, or press `Enter` again.

![Mod menu: home, bombs and settings](docs/menu.png)

| Key | Action |
|---|---|
| `F3` | open or close the menu |
| `F7` | fire the armed bomb at the waypoint |
| `Up` / `Down` | select |
| `Left` / `Right` | adjust the yield or an option |
| `Enter` | open, arm, fire |
| `Backspace` | previous page |

**Suggested distances:** 100 to 300 m for a strike, more than 2 km for 20 kt. Any closer and your character gets hit. To see the whole 1000 kt cloud, stay more than 4 km away.

## Settings

Everything is in `volumetriks.ini` (comments are in French). The file is reloaded in game about one second after you save it.

| Key | Default | Purpose |
|---|---|---|
| `Key`, `MenuKey` | `F7`, `F3` | fire and menu keys |
| `Resolution` | `0.67` | volume detail; `0.5` if the game stutters |
| `GameScale` | `0.4` | size of the game's explosions |
| `StrikeScale` | `0.7` | size of the air strike bombs |
| `FireScale` | `0.5` | size of fires |
| `ImpulseStrength` | `30` | blast strength (`0` = none) |
| `NukeDamage` | `1` | `0` = the nuclear shock wave does not hurt you |
| `TrafficDensity` | `0` | traffic after impact (`1` = unchanged) |

### Sounds

With no extra files, the mod uses the game's sounds. It can also read your own files from `plugins\volumetriks_sounds`, if they use the names listed at the top of [`src/son.hpp`](src/son.hpp). As soon as one file is read, the game's explosion sounds are muted for your bombs; `GameSounds = 1` keeps them. No sounds are included, because those used during development belong to other authors.

## Performance

Measured on an RTX 5070 Laptop, on the test bench, outside the game:

| Effect | Render resolution | Cost per frame |
|---|---|---|
| Nuclear 20 kt, from afar | 1120×624 | 0.3 to 0.6 ms |
| Nuclear 20 kt, at 3 km | 1120×624 | 0.5 to 2.1 ms |
| Nuclear 1000 kt, between 1.5 and 4 km | 1120×624 | 1.4 to 4.3 ms |
| Tyre smoke | 1706×960 | 2.1 to 2.4 ms |

If the game stutters, set `Resolution = 0.5`, then `GameMax = 2` and `PressureIterations = 10`.

## Troubleshooting

The log is in `plugins\volumetriks.log` (in French).

| Problem | What to do |
|---|---|
| No volumetric effects | Enable DLSS and Ray Reconstruction. The log should contain `moteur volumetrique pret`. |
| `DLSS jamais trouve` in the log | DLSS is off, or the launcher is not recognised. |
| `no waypoint` on screen | Set a waypoint before firing. |
| Smearing around smoke | Try `AfterDLSS = 1`. |
| The phone or pause menu opens along with the mod menu | Key presses also reach the game: open the menu while standing still. |

To report a problem, open an [issue](../../issues) with `volumetriks.log`, your launcher version and, if possible, a short video.

## Known limitations

- The new mushroom cloud (5.8) and the per-surface tyre effects have mostly been tested outside the game.
- Bombs do not destroy buildings, and nuclear dust passes through them.
- On a very distant waypoint, altitude is estimated until the terrain loads.
- The game's explosions are detected with a very slight delay and to within a few metres.
- Tyre effects only apply to the player's vehicle.

## Building

You need Visual Studio 2022 or newer (C++), `dxc` (from the Windows SDK) in your `PATH`, and the VISE SDK. In an "x64 Native Tools" prompt:

```bat
set VISE_SDK=C:\path\to\SDK\include
src\build.bat
```

The result goes to `dist`. `src\build.bat test` also builds the test benches. Architecture, measurements and history are in the [development notes](docs/DEVELOPPEMENT.md) (in French).

## Credits

### robin00795

Volumetriks reuses code from **[gta6-volumetric-drift-smoke](https://github.com/robin00795/gta6-volumetric-drift-smoke)**, the volumetric drift smoke mod by **[robin00795](https://github.com/robin00795)**:

- tyre smoke simulation and rendering, extended here to dust and surfaces;
- the DLSS hook and camera reading;
- part of the Direct3D 12 fluid and rendering engine, also used for explosions and fires;
- detection of nearby vehicles.

This code is published here with its author's permission.

That project is itself ported from Volumetric Drift Smoke (Cyberpunk 2077). If you only want drift smoke, go and check it out.

### Other projects

- **[MinHook](https://github.com/TsudaKageyu/minhook)** by Tsuda Kageyu: BSD licence, see [`LICENSE.txt`](src/minhook/LICENSE.txt).
- **VISE**: mod loader and SDK.

## Licence

No licence is granted for now: please ask before reusing this code. For the parts taken from gta6-volumetric-drift-smoke, the permission to ask for is robin00795's. MinHook keeps its own licence.

Fan project, not affiliated with Rockstar Games, Take-Two Interactive or NVIDIA.
