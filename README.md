# Volumetriks

**Explosions, feux et fumées volumétriques pour GTA VI sur PC, avec frappe aérienne et bombe nucléaire à l'échelle réelle.**

Français · [English](README.en.md)

![Explosion nucléaire de 1000 kt à 1,5 km et à 4 km, puis de 20 kt](docs/nucleaire.png)

Une partie du mod est construite sur **[gta6-volumetric-drift-smoke](https://github.com/robin00795/gta6-volumetric-drift-smoke)**, de **[robin00795](https://github.com/robin00795)**. Merci à son auteur ! Le détail est dans les [crédits](#crédits).

> Les images de cette page viennent du banc d'essai du mod (décor simplifié), pas du jeu.

## Ce que fait le mod

### Vos bombes
- **Kaboom (nucléaire, de 1 à 1000 kt)** : éclair, boule de feu, onde de choc à la vitesse du son et champignon à l'échelle réelle. La poussière suit le relief.
- **Kaboom strike (frappe aérienne)** : 1 à 8 bombes tombent en ligne sur votre waypoint.
- **Souffle** : véhicules, passants et objets sont projetés selon la puissance et la distance, et la circulation s'arrête un moment.

### Les effets du jeu, remplacés
- **Explosions** : voitures, grenades, citernes ou avions. La taille dépend de ce qui explose, avec six variantes, au sol ou en l'air.
- **Feux** : flammes et fumée volumétriques, qui s'éteignent quand l'objet coule.
- **Pneus** : fumée de gomme, poussière et projections, selon la surface.
- **Tirs** : fumée au canon et poussière aux impacts.
- **Avions de chasse** : condensation sur les ailes quand on tire sur le manche.
- **Fumée interactive** : véhicules, passants, hélicoptères et explosions la poussent.

Chaque effet peut être coupé dans le menu.

| Explosions | Feux |
|---|---|
| ![Bombes d'une frappe aérienne](docs/frappe.png) | ![Objets en feu](docs/feu.png) |

| Pneus selon la surface | Avion de chasse |
|---|---|
| ![Dérapage sur neuf surfaces](docs/surfaces.png) | ![Condensation sur un avion de chasse](docs/avion.png) |

## Prérequis

| | |
|---|---|
| Jeu | GTA VI 1.0.2.1 sur PC |
| Compatibilité | développé et testé avec Vodka ; LMB 0.8.1 ou plus récent non testé |
| Chargeur de mods | VISE |
| Carte graphique | NVIDIA RTX |
| Options du jeu | **DLSS et Ray Reconstruction activés** |

Ce dépôt ne contient que le mod : ni le jeu, ni ses fichiers, ni lanceur, et aucune aide n'est donnée pour les obtenir.

Sans Ray Reconstruction, les bombes explosent avec les effets d'origine du jeu, sans volumes.

## Installation

1. Fermez le jeu.
2. Téléchargez la dernière version dans les [Releases](../../releases).
3. Copiez `volumetriks.asi` et `volumetriks.ini` dans le dossier `plugins` (`LMB\bin\plugins` avec LMB).
4. Lancez le jeu, puis choisissez la langue au premier démarrage.

**Avant de commencer :**
- Sauvegardez votre partie.
- Retirez `airstrike.asi` (ancien nom du mod) et `fumee_drift.asi` (fait double emploi).
- Le mod est prévu pour jouer seul. Il n'a jamais été essayé en ligne.

**Pour le désinstaller**, supprimez du dossier `plugins` tout ce qui commence par `volumetriks`.

## Utilisation

1. Placez un waypoint sur la carte.
2. Ouvrez le menu avec `F3`, puis **Atomik**.
3. Choisissez la bombe, réglez-la avec `Gauche` / `Droite`, puis armez-la avec `Entrée`.
4. Tirez avec `F7`, ou de nouveau avec `Entrée`.

![Menu du mod : accueil, bombes et réglages](docs/menu.png)

| Touche | Action |
|---|---|
| `F3` | ouvrir ou fermer le menu |
| `F7` | tirer la bombe armée sur le waypoint |
| `Haut` / `Bas` | choisir |
| `Gauche` / `Droite` | régler la puissance ou une option |
| `Entrée` | ouvrir, armer, tirer |
| `Retour` | page précédente |

**Distances conseillées :** 100 à 300 m pour une frappe, plus de 2 km pour 20 kt. Plus près, votre personnage est touché. Pour voir le champignon de 1000 kt en entier, éloignez-vous de plus de 4 km.

## Réglages

Tout se règle dans `volumetriks.ini`, où chaque ligne est expliquée. Le fichier est relu en jeu environ une seconde après l'enregistrement.

| Clé | Défaut | Rôle |
|---|---|---|
| `Key`, `MenuKey` | `F7`, `F3` | touches de tir et de menu |
| `Resolution` | `0.67` | finesse des volumes ; `0.5` si le jeu rame |
| `GameScale` | `0.4` | taille des explosions du jeu |
| `StrikeScale` | `0.7` | taille des bombes de la frappe |
| `FireScale` | `0.5` | taille des feux |
| `ImpulseStrength` | `30` | force du souffle (`0` = aucune) |
| `NukeDamage` | `1` | `0` = l'onde nucléaire ne vous blesse pas |
| `TrafficDensity` | `0` | circulation après l'impact (`1` = inchangée) |

### Sons

Sans autre fichier, le mod utilise les sons du jeu. Il peut aussi lire vos propres fichiers dans `plugins\volumetriks_sounds`, s'ils portent les noms listés au début de [`src/son.hpp`](src/son.hpp). Dès qu'un fichier est lu, les sons d'explosion du jeu sont coupés pour vos bombes ; `GameSounds = 1` les garde. Aucun son n'est fourni, car ceux utilisés pendant le développement appartiennent à d'autres auteurs.

## Performances

Mesures sur une RTX 5070 Laptop, au banc d'essai, hors du jeu :

| Effet | Résolution de rendu | Coût par image |
|---|---|---|
| Nucléaire 20 kt, vu de loin | 1120×624 | 0,3 à 0,6 ms |
| Nucléaire 20 kt, à 3 km | 1120×624 | 0,5 à 2,1 ms |
| Nucléaire 1000 kt, entre 1,5 et 4 km | 1120×624 | 1,4 à 4,3 ms |
| Fumée de pneus | 1706×960 | 2,1 à 2,4 ms |

Si le jeu rame, mettez `Resolution = 0.5`, puis `GameMax = 2` et `PressureIterations = 10`.

## Dépannage

Le journal se trouve dans `plugins\volumetriks.log`.

| Problème | Que faire |
|---|---|
| Aucun effet volumétrique | Activez DLSS et Ray Reconstruction. Le journal doit contenir `moteur volumetrique pret`. |
| `DLSS jamais trouve` dans le journal | Le DLSS n'est pas actif, ou le lanceur n'est pas reconnu. |
| `aucun waypoint` à l'écran | Placez un waypoint avant de tirer. |
| L'image bave autour de la fumée | Essayez `AfterDLSS = 1`. |
| Le téléphone ou le menu pause s'ouvre avec le menu du mod | Les touches atteignent aussi le jeu : ouvrez le menu à l'arrêt. |

Pour signaler un problème, ouvrez une [issue](../../issues) avec `volumetriks.log`, la version du lanceur et, si possible, une courte vidéo.

## Limites connues

- Le nouveau champignon (5.8) et les effets de pneus par surface ont surtout été testés hors du jeu.
- Une bombe ne détruit pas les immeubles, et la poussière nucléaire les traverse.
- Sur un waypoint très lointain, l'altitude est estimée tant que le terrain n'est pas chargé.
- Les explosions du jeu sont repérées avec un très léger retard et à quelques mètres près.
- Les effets de pneus ne concernent que le véhicule du joueur.

## Compilation

Il faut Visual Studio 2022 ou plus récent (C++), `dxc` (fourni par le Windows SDK) dans le `PATH` et le SDK de VISE. Dans une invite « x64 Native Tools » :

```bat
set VISE_SDK=C:\chemin\vers\le\SDK\include
src\build.bat
```

Le résultat arrive dans `dist`. `src\build.bat test` construit aussi les bancs d'essai. L'architecture, les mesures et l'historique sont dans les [notes de développement](docs/DEVELOPPEMENT.md).

## Crédits

### robin00795

Volumetriks reprend du code de **[gta6-volumetric-drift-smoke](https://github.com/robin00795/gta6-volumetric-drift-smoke)**, le mod de fumée de drift volumétrique de **[robin00795](https://github.com/robin00795)** :

- la simulation et le rendu de la fumée de pneus, étendus ici à la poussière et aux surfaces ;
- le branchement au DLSS et la lecture de la caméra ;
- une partie du moteur de fluide et de rendu Direct3D 12, qui sert aussi aux explosions et aux feux ;
- la détection des véhicules proches.

Ce code est publié ici avec l'accord de son auteur.

Son projet est lui-même porté de Volumetric Drift Smoke (Cyberpunk 2077). Si vous cherchez seulement la fumée de drift, allez voir son mod.

### Autres projets

- **[MinHook](https://github.com/TsudaKageyu/minhook)**, de Tsuda Kageyu : licence BSD, voir [`LICENSE.txt`](src/minhook/LICENSE.txt).
- **VISE** : chargeur de mods et SDK.

## Licence

Aucune licence n'est accordée pour l'instant : demandez avant de réutiliser ce code. Pour les parties reprises de gta6-volumetric-drift-smoke, l'accord à demander est celui de robin00795. MinHook garde sa propre licence.

Projet de fan, sans lien avec Rockstar Games, Take-Two Interactive ou NVIDIA.
