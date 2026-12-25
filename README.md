# Volumetriks

**Explosions, feux et fumées volumétriques pour GTA VI sur PC, avec frappe aérienne et bombe nucléaire à l'échelle réelle.**

Français · [English](README.en.md)

![Explosion nucléaire de 1000 kt, puis de 20 kt](docs/nucleaire.png)

*Images du banc d'essai du mod, pas du jeu.*

## Effets

- **Bombe nucléaire** de 1 à 1000 kt et **frappe aérienne** de 1 à 8 bombes, sur votre waypoint
- **Explosions et feux** du jeu remplacés par des volumes
- **Fumée de pneus et poussière** selon la surface
- **Tirs** : fumée au canon et poussière aux impacts
- **Avions de chasse** : condensation sur les ailes
- **Souffle** qui projette véhicules, passants et objets

| Feux | Pneus | Avion |
|---|---|---|
| ![Objets en feu](docs/feu.png) | ![Dérapage sur neuf surfaces](docs/surfaces.png) | ![Condensation](docs/avion.png) |

## Installation

**Prérequis :** GTA VI 1.0.2.1, VISE, carte NVIDIA RTX, **DLSS et Ray Reconstruction activés**. Testé avec Vodka. Ce dépôt ne fournit ni le jeu ni de lanceur.

1. Fermez le jeu et sauvegardez votre partie.
2. Téléchargez la dernière [Release](../../releases).
3. Copiez `volumetriks.asi` et `volumetriks.ini` dans le dossier `plugins`.
4. Retirez `airstrike.asi` et `fumee_drift.asi` s'ils y sont.

## Utilisation

Placez un waypoint, ouvrez le menu avec `F3`, armez une bombe avec `Entrée`, puis tirez avec `F7`. Restez à plus de 100 m d'une frappe et à plus de 2 km d'une bombe de 20 kt.

![Menu du mod](docs/menu.png)

Les réglages sont expliqués dans `volumetriks.ini` et relus en jeu.

- **Le jeu rame ?** Mettez `Resolution = 0.5`.
- **Pas d'effet volumétrique ?** Vérifiez Ray Reconstruction, puis `plugins\volumetriks.log`.

Compilation, mesures et détails : [notes de développement](docs/DEVELOPPEMENT.md).

## Crédits

- **[robin00795](https://github.com/robin00795)** : la fumée de pneus, le branchement au DLSS et une partie du moteur viennent de **[gta6-volumetric-drift-smoke](https://github.com/robin00795/gta6-volumetric-drift-smoke)**, avec son accord. Merci !
- **[MinHook](https://github.com/TsudaKageyu/minhook)**, de Tsuda Kageyu ([licence BSD](src/minhook/LICENSE.txt)), et **VISE**.

Aucune licence n'est accordée pour l'instant : demandez avant de réutiliser ce code. Projet de fan, sans lien avec Rockstar Games ou Take-Two.
