# Volumetriks : notes de développement

Historique des versions, choix techniques et mesures. Pour installer et utiliser le mod, voir le [README](../README.md).

Placez un waypoint, choisissez le type avec `F3`, tirez avec `F7`.

| Type | Effet |
|---|---|
| **Frappe aérienne** | 1 à 8 bombes arrivent de derrière vous avec leurs traînées et frappent en ligne : boules de feu, gerbes de terre, ondes de choc, éclats et braises, fumée noire. |
| **Nucléaire (1 à 1000 kt)** | Éclair, boule de feu, dôme de condensation, onde de choc à la vitesse du son, nappe de poussière, champignon à l'échelle réelle. |

![Frappe aérienne](frappe.png)

![Nucléaire 20 kt vu à 3 km](nucleaire.png)

*Images du banc d'essai hors jeu (décor synthétique).*

## Explosions du jeu (3.0)

Voitures, grenades, bidons : chaque explosion repérée autour de vous reçoit un volume (boule de feu, gerbe, fumée, onde de choc), et ses particules d'origine sont masquées. Les frappes du mod utilisent aussi des explosions invisibles sous leur volume.

Le jeu ne signale pas ses explosions aux mods : le mod l'interroge dix fois par seconde et resserre la zone, d'où une position à quelques mètres près et un très léger retard. La détection fonctionne en jeu ; **le masquage des particules et le coût en images par seconde ne sont pas vérifiés en jeu.** `volumetriks.log` note chaque explosion repérée ; `GameExplosions = 0` coupe la fonction.

**Passage depuis AirStrike :** supprimez `airstrike.asi`, sinon les deux mods se chargent ensemble.

## Fluidité et onde nucléaire (4.3)

- **Textures hors du fil d'affichage** : une nouvelle explosion ou un nouveau feu créait ses textures pendant l'image en cours (4 à 6 ms d'un coup au banc). Un autre fil s'en charge ; l'effet apparaît une ou deux images plus tard et rattrape son retard.
- **Mémoire vidéo** : les volumes de même taille partagent leurs textures de travail (28 octets par maille chacun au lieu de 62). Quand il reste moins de 150 Mo libres, le mod garde moins de volumes en même temps.
- **Un seul recensement** des entités autour du joueur, étalé sur plusieurs images. Le journal est écrit par un fil à part.
- **Onde nucléaire** : le mod surveille les piétons, véhicules et objets à moins de `NukeThrowRange` mètres de vous et projette chacun à l'image où le front le touche, 16 départs par image au plus. Les gros véhicules volent moins loin, et le vent qui suit continue de pousser pendant 0,7 s.
- **Bilan dans `volumetriks.log`** : toutes les 30 s, s'il y a eu des à-coups, une ligne `fluidite :` donne leur nombre, le pire, la part du mod et la mémoire vidéo.

## Menu (4.9)

![menu](menu.png)

Refait d'après `maquette_menu.webp`. F3 ouvre l'accueil : **Atomik** (Kaboom = bombe nucléaire, Kaboom strike = frappe aérienne) et **Setting** (effets, langue, retirer les effets). Dans Atomik : gauche/droite règle la puissance, Entrée arme la bombe, Entrée de nouveau tire sur le waypoint. F7 tire toujours la bombe armée. Retour arrière revient en arrière. Si VISE refuse d'afficher une image, le mod dessine le même menu avec la police de VISE. Les dessins sont extraits de la maquette par `src/images_menu.py`.

## Feux et eau (5.2)

Un objet en feu qui coule s'éteint : le mod arrête le feu du jeu, retire ses particules, et la fumée déjà sortie se dissipe en un peu plus d'une seconde. Un objet qui flotte continue de brûler tant qu'il est immergé à moins de 60 % et que l'eau ne dépasse pas son centre de plus de 40 cm.

## Avion de chasse (5.0 à 5.3)

![Condensation au banc d'essai : cabré, relâché](avion.png)

**5.3** : l'effet est réservé à l'avion de chasse, le P-996 LAZER (`lazer`), et il est stabilisé. Le dessin lit une densité moyennée sur 0,11 s dans le repère de l'avion ; le grain avance d'un chemin cumulé, et non plus de « vent × temps », qui sautait à chaque variation de vitesse ; le retard de l'avion affiché se mesure en images et non en mètres, car la cadence varie ; les g viennent de sommes glissantes. Au banc (cadence irrégulière), la part de vapeur qui change d'une image à l'autre passe de 44 à 16 % vue du dessus, de 28 à 14 % de derrière, de 31 à 18 % de côté.

**5.2** : la vapeur est simulée. Une grille de fluide de 128×160×48 mailles suit l'avion : l'air contourne l'aile et le fuselage, se décolle, s'enroule à l'apex et en bout d'aile ; la vapeur naît au-dessus de l'aile, suit l'air et s'évapore, moins vite au cœur des tourbillons. Le vent simulé est environ quatre fois plus lent que le vrai, sinon la vapeur traverserait la grille en quelques images. Les longues traînées restent calculées sans grille.

**5.1** : en jeu, la vapeur flottait environ 2 m devant l'aile. Elle est recalée à chaque image sur l'avion visible, retrouvé dans la profondeur de l'image, et la corde sondée (enveloppe de collision, trop longue à l'avant) est ramenée à 58 %, valeur estimée sur le P-996. Nappe plus légère et trouée, traînées plus fines, mode photo corrigé. Le journal donne le recalage appliqué.

Quand vous tirez sur le manche, l'air se condense : nappe blanche au-dessus de l'aile, deux tourbillons à l'emplanture si le virage est très serré, traînées en bout d'aile qui restent environ 1,7 s dans le ciel.

- Tout dépend du facteur de charge et de la vitesse : traînées à partir d'environ 1,7 g, nappe à partir de 2,4 g et complète vers 6 g, rien sous 40 m/s. Rien en palier.
- La forme de l'aile est sondée sur le modèle quand vous montez à bord ; à défaut, elle est estimée d'après sa taille.
- Avion du joueur seulement. La vapeur d'origine du jeu n'est pas retirée : la nôtre se pose dessus.
- Coût au banc : environ 1,4 ms en 1120×624, une quarantaine de Mo de mémoire vidéo, pendant l'effet, rien le reste du temps.
- Réglages `JetVapor`, `JetVaporAmount`, ou menu F3 → Setting. Le journal donne toutes les 10 s la charge, la vitesse et la condensation (`avion : …`).

## Sable (4.7, 4.8)

**4.8** : la plage mélange plusieurs matériaux dont certains ont un nom introuvable ; ils passaient pour une route. À moins de 60 m d’un sable reconnu (25 m sur le tracé d’une route ou d’une piste), ils sont traités comme lui. La teinte est plus ocre, et le journal donne toutes les 10 s ce que chaque roue dégage (`pneus : gomme…, poussiere…, sols…`).

Quand le jeu ne donne pas le matériau sous une roue, le dernier sol connu est gardé : avant, la plage passait alors pour une route et les pneus y faisaient une fumée blanche. La poussière de sable prend la couleur et la luminosité du sable autour de la voiture, retombe plus vite et reste plus basse.

## Tirs (4.2, refaits en 4.3 et 5.4)

**5.5** : la première balle après un changement d'arme gardait la poussière du jeu, car celle-ci n'était réduite que lorsque le joueur visait ou venait de tirer. Elle l'est maintenant dès qu'une arme est en main, et jusqu'à trois secondes après l'avoir rangée. Pendant ce temps, les balles des autres personnages n'ont pas non plus de poussière.

**5.4** : la poussière des impacts prend la lumière du sol autour d'elle (elle brillait à l'ombre), sort plus petite, plus homogène, et se dissipe en environ une seconde. Presque plus d'étincelles sur le bitume ; éclats plus fins et dispersés. La flamme du canon change à chaque coup, avec deux courtes langues de côté, et éclaire plus loin.

**5.0** : `GET_PED_LAST_WEAPON_IMPACT_COORD` ne répond jamais dans cette version du jeu ; en 4.9 la poussière attendait donc trois images pour rien pendant que celle du jeu apparaissait puis disparaissait. Elle part maintenant à l'image du tir, au point visé. La bouffée d'origine est réduite à 1 % avant le tir (`SET_PARTICLE_FX_BULLET_IMPACT_SCALE`) au lieu d'être effacée après. Ce réglage du jeu vaut pour toutes les balles : il n'est actif que lorsque vous visez ou venez de tirer.

**4.6** : à l'impact, la colonne de poussière du jeu clignotait (retirée par le mod après une ou deux images) et la nôtre, de la couleur du bitume, ne se voyait pas. La poussière est maintenant claire, monte en colonne dès la première image, et se place au point d'impact donné par le jeu (`GET_PED_LAST_WEAPON_IMPACT_COORD`), point calculé en secours.

**4.5** : la poussière des impacts sautait d'un endroit à l'autre (deux nuages au plus, le plus ancien coupé net). Cinq zones vivent maintenant ensemble, un ancien nuage s'estompe en une seconde, et la poussière s'étale sur le sol ou le mur au lieu de le traverser. Les particules de pneus du jeu sont aussi retirées autour des roues à chaque image, quel que soit leur nom (`RemoveTireFx`).

**4.4** : la visée était fausse (GTA VI donne la rotation de caméra en radians, le mod la lisait en degrés). Le jet part maintenant vers le réticule et les balles soulèvent la poussière du sol. Bouffées réduites d'environ moitié par rapport à la 4.3. L'onde nucléaire projette tout ce que le jeu a chargé jusqu'à 3000 m de vous (`NukeThrowRange`), et non plus 450 m.

**4.3** : en 4.2, un tir vu avec la caméra du jeu ne donnait qu'une bouffée de quelques centimètres, effacée en moins d'une demi-seconde. La fumée et la poussière sont environ deux fois plus grandes, plus denses et durent plusieurs secondes. Le bout du canon est calculé d'après les dimensions de l'arme (aucun os du canon n'a été trouvé dans GTA VI), et les grenades ne fument plus dans la main. Le mod essaie aussi de remplacer les effets d'origine par leur nom ; ces noms viennent de GTA V et n'ont pas été vérifiés dans GTA VI.

![Tirs sur du béton, de la terre et du métal](tirs.png)

- **Au canon** : jet de gaz, lueur brève, fumée claire qui s'étale ; après une rafale, le canon chaud fume encore un instant et la fumée suit l'arme.
- **Aux impacts** : bouffée de poussière de la couleur de la surface et éclats ; étincelles sur le métal et les véhicules ; rien sur les personnes.
- La quantité dépend de l'arme (pistolet, fusil, fusil à pompe…). Tirs du joueur seulement.
- L'impact est calculé vers le réticule, à 120 m au plus : il peut s'écarter un peu de la balle réelle quand l'arme disperse.
- Réglages `GunSmoke`, `GunAmount`, `RemoveGunFx`, ou menu F3 → Setting.

## Fumée de pneus, poussière de terre et fumée interactive (4.1)

![Fumée de pneus, terre, passant dans la fumée, explosion](fumee.png)

- **Fumée de pneus** : le moteur du mod de drift est maintenant porté ici (grille fine de 12,5 cm autour de la voiture, puis traînée de 160 m). La version 4.0 n'en reprenait que les règles, et plaçait mal les roues.
- **Poussière de terre** : même moteur, avec sa propre matière. Elle prend la couleur du sol à l'écran.
- **Détection du sol (refaite en 4.2)** : un rayon sous chaque roue donne le matériau touché. GTA VI les nomme `road_tarmac_old`, `terrain_grass_short`… : le mod retrouve ce nom et le lit. `road_…` ne fait jamais de poussière ; `terrain_…` en fait selon la suite du nom. La question « est-ce une route ? » posée au jeu, peu fiable, n'est plus utilisée.
- **Sol inconnu** : traité comme de la route, donc sans poussière. `volumetriks.log` le note (`sol : materiau 0x… inconnu`). Pour corriger, créer `volumetriks_sols.txt` à côté du `.asi`, une ligne par matériau : `0x46A9A341 terre`. Valeurs : `route`, `beton`, `terre`, `sable`, `herbe`, `gravier`, `boue`, `neige`, `rien`.
- **Toutes les fumées réagissent** (explosions, feux, pneus, terre) : les véhicules et les passants les écartent et les entraînent, les hélicoptères en vol les rabattent, les explosions les chassent. Le champignon nucléaire n'est pas concerné. Réglage `SmokeInteraction`, ou menu F3 → Setting.
- Seul le véhicule du joueur fait de la fumée ou de la poussière.
- `fumee_drift.asi` ferait double emploi : n'en garder qu'un.
- **Menu F3 → Setting** : les choix sont gardés dans `volumetriks_options.txt`.

Coût mesuré au banc (RTX 5070 Laptop, 1706×960, soit 1440p en DLSS Qualité) : 2,1 ms en drift, 2,4 ms sur la terre, rien au repos ; environ 110 Mo de mémoire vidéo dès que l'option sert.

## Champignon nucléaire (5.8)

La simulation de fluide des versions 5.6 et 5.7 est retirée : de près, à forte puissance, elle devenait floue. Le champignon est de nouveau dessiné directement (`nuke.hlsli`), avec un rendu refait.

- **Formes** : une boule de feu qui s'aplatit en dôme sur un anneau, un pied irrégulier, une nappe de poussière à lobes. Leur surface est faite de volutes en chou-fleur, de plus en plus fines quand on s'approche.
- **Mouvement** : le chapeau s'enroule sur lui-même, la matière monte dans le pied, la nappe roule vers l'extérieur.
- **Lumière** : chaque volute porte son ombre, le chapeau fait de l'ombre sur le pied, et le feu brille au fond des plis puis s'éteint.
- **De près** : la poussière autour du joueur retombe en une minute environ, pour laisser voir le champignon.
- **Coût** en 1120×624 : 0,3 à 0,6 ms (20 kt, de loin), 0,5 à 2,1 ms (20 kt à 3 km), environ 3 ms (1000 kt entre 1,5 et 4 km, jusqu'à 4,3 ms). Aucune mémoire vidéo réservée.

![1000 kt à 4 km et à 1,5 km, 20 kt](nucleaire.png)

## Relief autour du point zéro (5.7)

La nappe de poussière suit le terrain (`relief.hpp`). Pendant que la bombe arrive, le mod lit la carte des hauteurs du jeu, même là où le décor n'est pas chargé : 9216 points, 256 au plus par image. Les volumes sont ensuite posés sur le sol ; l'effet du relief s'efface en altitude.

- **Montées** : elles freinent le front de poussière.
- **Crêtes** : elles protègent de l'onde ce qui est derrière.
- **Hors de la carte** : niveau de la mer. Si la carte ne répond nulle part, le terrain est supposé plat.
- **Journal** : la ligne `relief : 9216 points...` donne le point le plus bas et le plus haut.

## Pneus selon la surface (5.5)

![Le même dérapage sur neuf surfaces, au banc d'essai](surfaces.png)

**Fumée de gomme** : volutes plus fines et plus contrastées, bords déchirés, légère teinte bleutée là où elle est mince, base plus sombre, et ombre portée sur la route.

| Surface | Fumée ou poussière | Projections |
|---|---|---|
| Bitume | fumée de gomme | miettes de gomme |
| Béton, trottoir | fumée de gomme et voile pâle | miettes de gomme |
| Route sous la pluie | peu de fumée, embruns qui retombent vite, même en ligne droite au-delà de 25 km/h | gouttes |
| Terre | nuage brun, longtemps en l'air | mottes |
| Sable | ocre, retombe plus vite | gerbe de grains |
| Herbe | voile léger | brins d'herbe et mottes |
| Gravier | nuage gris | cailloux qui rebondissent |
| Boue (ou terre sous la pluie) | presque rien | paquets lourds et sombres |
| Neige | poudreuse blanche | flocons agglomérés |

Les projections (128 au plus) sont calculées une par une et dessinées par-dessus la fumée, avec la lumière du sol autour de la voiture. Elles suivent `TireSmoke` sur le dur, `DirtDust` et `DustAmount` ailleurs. Elles ne rebondissent que sur le sol, supposé plat sous la voiture. Les réglages par surface sont dans `pneus_grains.hpp`. Coût en 1120×624 : 1,3 ms sur route (inchangé), 1,5 ms sur terre (+0,1).

## Taille selon ce qui explose (3.9)

La taille d'une explosion du jeu suit son type : citerne 2, train 1,8, avion et pompe à essence 1,6, camion 1,3, voiture 0,85, roquette 0,6, grenade 0,45, petite bouteille de gaz 0,4 (1 = l'ancienne taille, multipliée par `GameScale`). `volumetriks.log` indique la taille retenue et les types vus.

## Explosions en l'air (3.7, détection refaite en 5.4)

**5.4** : la recherche s'arrêtait à deux mètres près, et une surface située jusqu'à 4,5 m sous le point comptait comme le sol. La position est maintenant resserrée à moins de 45 cm, puis treize rayons mesurent la hauteur au-dessus de ce qu'il y a dessous (décor et objets fixes, à 0,9 et 2,3 m du point). À moins de 1,2 m + 0,6 × taille d'une surface assez large (toit et pente compris), l'explosion est au sol et part de cette surface ; sinon (poteau, panneau, façade) elle est en l'air. Sur l'eau, elle part de la surface. Deux explosions à des étages différents ne partagent plus le même volume. `volumetriks.log` indique « au sol » ou « en l'air » et la hauteur mesurée.

En l'air, l'explosion donne une boule ronde : ni anneau de poussière, ni trace au sol, ni projection de terre, et moins de montée. La variante « gerbe de terre » y est remplacée par la classique.

## Optimisation du calcul et du rendu (3.6)

Solveur de pression en Gauss-Seidel rouge/noir (moins de passes et une grille de pression en moins), repérage des zones vides avec moins de lectures, lumière ambiante mesurée une seule fois pour tous les effets, pas un peu plus longs dans le lancer de rayons.

| Banc d'essai, 2560×1440, carte graphique, moyenne | 3.5 | 3.6 |
|---|---|---|
| Frappe | 0,64 ms | 0,57 ms |
| Explosion du jeu | 0,70 ms | 0,64 ms |
| Feu | 1,27 ms | 0,92 ms |
| Nucléaire 20 kt | 0,68 ms | 0,66 ms |
| Rafale | 3,56 ms | 2,54 ms |
| Frappe, 3 explosions et 2 feux | 1,80 ms | 1,21 ms |

## Rafales d'explosions (3.5)

La mémoire des simulations est maintenant plafonnée (environ 170 Mo) et les grilles sont un peu moins fines. Quand il y a trop d'effets à la fois, la frappe passe d'abord, puis les plus proches et les plus récents ; les autres ne sont pas dessinés. Une seule grille est créée par image.

Banc d'essai en rafale (une explosion toutes les 0,4 s et 2 feux, 2560×1440), 3.4 → 3.5 : mémoire vidéo au pic 470 → 337 Mo (banc compris), carte graphique 5,0 → 3,4 ms en moyenne et 8,4 → 5,2 ms au pire, processeur 8,3 → 4,3 ms au pire. Le blocage lui-même n'a pas été reproduit hors jeu.

## Simulation de fluide (3.4)

![Les six variantes](explosions.png)

![Feux](feu.png)

Explosions et feux sont de nouveau une **simulation de fluide** (le nucléaire, à l'échelle du kilomètre, reste une forme calculée).

- Ce qui brûle dilate les gaz : la boule de feu gonfle, bourgeonne et s'enroule. Les jets de débris et l'anneau de poussière entraînent réellement l'air.
- Une grille par effet, à sa taille : 96³ pour une explosion du jeu, une grille allongée dans l'axe des bombes pour la frappe, une grille haute pour un feu, qui le suit s'il se déplace.
- Pour le coût : au plus deux grilles avancent par image, les grilles hors champ avancent moins souvent, la pression repart du pas précédent. Si le jeu rame : `PressureIterations = 10`, `Resolution = 0.5`.
- Mémoire vidéo : environ 60 à 90 Mo par effet en cours, libérés quand plus rien n'est actif.

| Banc d'essai, 2560×1440 | moyenne | pire |
|---|---|---|
| Frappe | 0,9 ms | 2,5 ms |
| Explosion du jeu | 1,1 ms | 2,4 ms |
| Feu | 1,7 ms | 3,9 ms |
| Nucléaire 20 kt | 0,7 ms | 1,3 ms |
| Frappe, 3 explosions et 2 feux ensemble | 2,5 ms | 4,4 ms |

## Réglages de taille (3.2)

Les explosions sont plus petites : `GameScale = 0.4` pour celles du jeu, `StrikeScale = 0.7` pour la frappe (le nucléaire reste à l'échelle réelle). Les feux ont leur propre rendu, calculé point par point : langues de flammes, fumée en bourrelets, braises et lueur qui vacille.

## Variantes et feux (3.1)

Chaque explosion (du jeu ou d'une frappe) tire au hasard l'une de six variantes : classique, carburant (grosse boule de feu, fumée noire), gerbe de terre, souffle rasant, grappe de petites boules de feu, champignon.

Un véhicule, un objet ou une personne en feu à moins de 60 m reçoit une colonne de fumée et des flammes volumétriques qui le suivent ; ses particules d'origine sont masquées. Les feux au sol sans objet (cocktail Molotov) ne sont pas concernés. La détection fonctionne en jeu, **le masquage n'est pas vérifié** ; `RemoveFireFx = 0` garde les flammes d'origine.

## Langue / Language

Au premier lancement, un écran propose **Français** ou **English** (`<` `>` puis `Entrée`). Le choix est gardé dans `volumetriks_langue.txt` à côté du mod ; on peut le changer à la dernière ligne du menu, ou supprimer ce fichier pour revoir l'écran.

On first launch a screen lets you pick French or English. Change it later in F3 → Setting.

![Menu](menu.png)

*Aperçu dessiné hors jeu : la police et les tailles réelles peuvent différer.*

## Nouveautés 2.4

- **Flash** : double éclair plein écran pour le nucléaire (pic, creux, long second pic), image assombrie ensuite ; bref voile chaud à chaque bombe. `FlashPower = 0` coupe tout.
- **Projection** : plus fort et plus haut, véhicules et objets en culbute. Une personne n'est poussée qu'une fois le jeu a confirmé sa chute, pour éviter la pose en croix ; `RagdollStyle` change la façon de tomber.
- **Circulation** : à 0 dès que la bombe touche (plus aucun nouveau véhicule ni passant) pendant 60 s, puis rétablie. Les véhicules déjà présents restent (ce sont eux qui volent).

## Waypoint lointain

Quand le terrain du waypoint n'est pas chargé (tir de loin ou depuis un avion), l'altitude vient de la carte de hauteurs du jeu, puis elle est corrigée avec le sol exact dès qu'il se charge. Elle n'est plus jamais prise sur la vôtre. **Précision non vérifiée en jeu** ; `volumetriks.log` note les valeurs lues.

## Menu F3

Voir « Menu (4.9) » plus haut.

| Touche | Effet |
|---|---|
| `F3` | ouvrir / fermer |
| `Haut` / `Bas`, `1` / `2` | choisir |
| `Gauche` / `Droite` | régler la puissance, basculer une option, changer la langue |
| `Entrée` | ouvrir, armer, puis tirer si la bombe est déjà armée |
| `Retour` ou `Échap` | page précédente, puis fermer |
| `F7` | tirer la bombe armée, menu ouvert ou non |

**Les touches du menu atteignent aussi le jeu** : je n'ai pas trouvé de moyen vérifié de les bloquer. Les flèches peuvent donc ouvrir le téléphone, et `Échap` le menu pause. Ouvrez le menu à l'arrêt.


## Rendu

- Fumée éclairée par un soleil chaud avec des ombres froides, et teintée par le feu des impacts.
- Boules de feu veinées, halo autour des foyers, cratères noircis aux braises mourantes.
- Nucléaire : mur de poussière au front, puis air qui s'éclaircit derrière lui pour laisser voir le champignon ; brume de distance, halo de la boule de feu, sol brûlé autour du point zéro.

## Sons

Les sons viennent des addons Garry's Mod HBombs / GBombs . Ils appartiennent à leurs auteurs : usage personnel, ne redistribuez pas `volumetriks_sounds`.

| Moment | Fichier |
|---|---|
| Frappe demandée | `airraid_siren_2.wav`, coupée au premier impact |
| Impacts | `ex1`, `ex2`, `explosion_big*` au hasard, plus `moab.mp3` sur le premier |
| Nucléaire demandé | `nuclear_siren.wav`, coupée quand le bruit de l'explosion arrive |
| Éclair | `nuke_init.mp3` |
| Arrivée du bruit | moins de 10 kt `abomb`, moins de 100 `abomb_big`, moins de 500 `tsar`, au-delà `fusionbomb_hb`, avec `blast_wave` |
| Ensuite (moins de 500 kt) | `nukerumbling.mp3` |

Le bruit met le temps du trajet pour arriver (`SoundDelay = 0` pour l'entendre aussitôt). Il n'y a pas d'effet gauche/droite, et les sons continuent pendant le menu pause.

## Souffle

Piétons, véhicules et objets proches sont projetés vers l'extérieur et vers le haut, d'autant plus fort qu'ils sont près du centre. Les véhicules volent moins loin que le reste.

| Explosion | Portée | Vitesse à mi-portée |
|---|---|---|
| Une bombe (`Power = 1`) | 35 m | 22 m/s |
| Nucléaire 1 kt | 700 m | 33 m/s |
| Nucléaire 20 kt | 1,9 km | 33 m/s |
| Nucléaire 1000 kt | 7 km | 33 m/s |

`Power` multiplie portée et vitesse par sa racine cubique. En nucléaire, les objets partent quand l'onde de choc les atteint. Seules les entités que le jeu a chargées peuvent bouger : les bâtiments et le décor fixe restent en place, et au-delà de quelques centaines de mètres autour de vous il n'y a généralement rien à projeter. Si le jeu saccade, baissez `MaxThrown`.

**Non essayé en jeu** : la liste des piétons et des objets, la mise au sol des piétons et le réveil des objets. Chaque souffle écrit dans `volumetriks.log` le nombre de piétons, véhicules et objets projetés : un zéro permanent signale la partie qui ne marche pas.

## Échelle nucléaire

Ordres de grandeur calculés à partir de la puissance (approximations, pas une simulation physique) :

| Puissance | Boule de feu (rayon) | Destructions lourdes (rayon) | Sommet du champignon |
|---|---|---|---|
| 1 kt | 70 m | 700 m | 6,5 km |
| 20 kt | 230 m | 1,9 km | 11 km |
| 100 kt | 440 m | 3,2 km | 15 km |
| 1000 kt | 1,1 km | 7 km | 23 km |

La montée se fait en temps réel : environ 3,5 km au bout de 30 s et la hauteur presque finale après 4 minutes. Le jeu ne peut pas détruire des kilomètres de ville : les dégâts réels se limitent à des explosions jusqu'à 280 m du point zéro, au souffle sur les entités chargées, et à une explosion sur le joueur à l'arrivée du front s'il est dans la zone de destructions lourdes (`NukeDamage = 0` pour l'éviter).

## Ce qui est vérifié, ce qui ne l'est pas

| Point | État |
|---|---|
| Compilation (MSVC 14.52, dxc du Windows SDK 10.0.26100) | faite |
| Côté jeu contre un **faux hôte VISE**, menu F3 compris | 148 contrôles sur 148 |
| Rendu D3D12 sur RTX 5070 Laptop, avec la couche de contrôle | 0 reproche |
| Coût GPU | tableau de la section 3.4 (banc d'essai, sans le jeu) |
| Version 2.1 dans le jeu (journal et capture du joueur) | chargement, DLSS, nucléaire 1000 kt et projection d'objets et de véhicules fonctionnent ; aucun piéton projeté dans cet essai |
| Version 3.2 dans le jeu (journal du joueur) | explosions et feux du jeu détectés, volumes dessinés |
| Version 4.9 dans le jeu (journal du joueur) | sable reconnu, point d'impact jamais donné par le jeu |
| Version 5.0 dans le jeu (vidéo et journal du joueur) | condensation déclenchée au bon moment, mais mal placée et trop opaque |
| Version 5.4 dans le jeu | lancée ; le journal donne « en l'air » et « au sol » avec des hauteurs cohérentes |
| **Versions 5.5 (pneus, surfaces), 5.7 (relief) et 5.8 (nouveau champignon) dans le jeu** | **pas encore vérifiées** |
| Aspect du menu F3 à l'écran | non vérifié |
| Branchement DLSS et caméra | fonctionnent en jeu avec la 2.1 |
| Correction du vide sous le nuage, sons entendus en jeu | non essayés en jeu |
| Secousse `LARGE_EXPLOSION_SHAKE`, types d'explosion 39 et 26 | non vérifiés sur GTA VI |

## 1. Le dépôt de référence

[robin00795/gta6-volumetric-drift-smoke](https://github.com/robin00795/gta6-volumetric-drift-smoke), commit `5475a26`.

- **Langage** : C++20 et HLSL. C'est un greffon natif `.asi` pour `plugins/`, pas un script Luau.
- **Architecture** : `module.cpp` (jeu et branchement), `rendu.hpp` (moteur Direct3D 12), `fumee.hlsl` (passes de calcul), MinHook en secours.
- **Intégration VISE** : `VISE_PLUGIN_ENTRY`, `register_tick`, fonctions du jeu résolues par nom puis appelées via `vise::game::NativeInvoker`.
- **Création** : à chaque image, l'état de la voiture et des roues alimente des sources de fumée dans une grille de 128×128×64 mailles de 12,5 cm.
- **Mise à jour** : advection, flottabilité, confinement de vorticité, projection de pression (Jacobi), transport MacCormack, puis une traînée monde de 160 m.
- **Rendu** : lancer de rayons en demi-résolution, lumière mesurée sur la scène, composition dans l'image avant (ou après) le DLSS.
- **Branchement** : la case « EvaluateFeature » de la table DLSS de LMB est remplacée ; la caméra vient des matrices passées au Ray Reconstruction.
- **Nettoyage** : veille après 20 s, textures libérées 32 images plus tard, coupure de sécurité sur exception.
- **Fonctions du jeu** : `PLAYER_PED_ID`, `GET_ENTITY_*`, `ITEMSETS::*`, `GET_MODEL_DIMENSIONS`, `GET_FINAL_RENDERED_CAM_COORD`, surcharge des particules de pneus.

**Licence** : le dépôt n'en contient aucune pour son code (seul MinHook a la sienne). Volumetriks reprend ce code et le publie sous licence MIT avec l'accord de son auteur. MinHook garde sa licence BSD, et les dessins du menu ne sont pas sous licence MIT.

## 2. Repris / adapté / nouveau

| Élément | Origine |
|---|---|
| `minhook/` | copié tel quel (licence BSD) |
| Branchement DLSS, lecture de la caméra, table LMB, détour de secours (`dlss.hpp`) | repris presque tel quel |
| Passes Curl, Confine, Diverge, Jacobi, Project, MacCormack, Noise, Upsample, Compose | reprises, avec des grilles de tailles variables |
| Signature racine, anneau de descripteurs, barrières, formats lisibles (`rendu.hpp`) | repris |
| Passe Ambient | adaptée |
| Fumée de pneus (`pneus.hlsl`, `pneus_rendu.hpp`) | portée ; la terre, le sol et les obstacles sont nouveaux |
| Combustion, expansion, jets de débris, grilles par effet (`forme.hpp`, `boom.hlsl`, `rendu.hpp`) | nouveaux |
| Impacts multiples, bombes et traînées, éclats, rendu nucléaire analytique, lois d'échelle, cumul des volumes | nouveaux |
| Waypoint, altitude, frappe en ligne, onde de choc, souffle, recharge, menu F3, HUD, menu pause (`module.cpp`, `commun.hpp`) | nouveaux ; le ramassage des véhicules proches est repris |
| Bancs d'essai `essai_hote.cpp`, `essai_rendu.cpp` | nouveaux (le second s'inspire de `essai.cpp`) |

## 3. Arborescence

```
AirStrikeMod/
├─ README.md
├─ dist/            volumetriks.asi, volumetriks.ini, MinHook-LICENSE.txt
├─ docs/            frappe.png, explosions.png, feu.png, fumee.png, tirs.png, nucleaire.png, menu.png
└─ src/
   ├─ module.cpp    commandes, waypoint, explosions, cycle de vie
   ├─ jeu.hpp       repérage des explosions du jeu
   ├─ menu.hpp      menu, éclairs, choix de la langue
   ├─ commun.hpp    réglages et types partagés
   ├─ dlss.hpp      branchement dans le DLSS de LMB
   ├─ rendu.hpp     moteur volumétrique D3D12
   ├─ forme.hpp     variantes, jets de débris et étincelles
   ├─ boom.hlsl     passes de calcul
   ├─ pneus.hpp, sols.hpp       règles de fumée et de poussière, nature du sol
   ├─ nuke.hlsli                champignon nucléaire
   ├─ relief.hpp                hauteurs autour du point zéro
   ├─ pneus_grains.hpp          poussière et projections propres à chaque surface
   ├─ pneus_rendu.hpp, pneus.hlsl   moteur de fumée de pneus (porté du mod de drift)
   ├─ vapeur.hpp, vapeur_rendu.hpp, vapeur.hlsl   condensation des avions
   ├─ tir.hpp       fumée au canon et impacts des balles
   ├─ obstacles.hlsli   véhicules, passants et souffles dans la fumée
   ├─ essai_hote.cpp, essai_rendu.cpp, essai_pneus.cpp, essai_vapeur.cpp, essai_fluidite.cpp (régularité, image par image)
   ├─ vague.hpp           front nucléaire : contact objet par objet
   ├─ fluidite.hpp        mesure des à-coups en jeu
   ├─ build.bat
   └─ minhook/
```

## 4. Installation

Prérequis : GTA VI 1.0.2.1 avec LMB (ou Vodka) 0.8.1+ et VISE. Pour le volumétrique : carte NVIDIA RTX, DLSS et Ray Reconstruction activés. Sans cela, seules les explosions du jeu ont lieu.

1. Fermez le jeu.
2. Copiez `dist\volumetriks.asi` et `dist\volumetriks.ini` dans `plugins` (`LMB\bin\plugins` avec LMB).
Copiez aussi le dossier `dist\volumetriks_sounds` au même endroit.

3. Lancez le jeu, placez un waypoint, choisissez le type avec `F3`, tirez avec `F7`. Autre voie : menu pause → VISE Plugins → « Volumetriks : tirer sur le waypoint ».

Depuis la version 1.0, remplacez aussi l'ancien `volumetriks.ini` : plusieurs valeurs ont changé de sens.

Désinstallation : supprimez `volumetriks.*` et `volumetriks_sounds` du dossier `plugins`. Journal : `plugins\volumetriks.log`.

Pour un premier essai, sauvegardez votre partie. Frappe aérienne : visez à 100–300 m. Nucléaire : visez à plus de 2 km (1 kt : plus de 700 m), sinon votre personnage est touché.

## 5. Compilation

Dans une invite « x64 Native Tools » de Visual Studio 2022 ou plus récent, avec `dxc` dans le PATH (fourni par le Windows SDK) :

```bat
set VISE_SDK=C:\chemin\VISE-Offline-Luau-0.1.0-windows-x64\include
src\build.bat
```

`src\build.bat test` construit aussi les bancs d'essai. Depuis `src` :

```bat
out\essai_hote.exe out\volumetriks.asi
out\essai_rendu.exe 1280 720 frappe
out\essai_fluidite.exe npebt
out\essai_rendu.exe 1920 1080 nuke 20 3000
```

`essai_hote` écrit son propre `volumetriks.ini` à côté du `.asi` testé : ne le pointez pas vers votre dossier `plugins`.

## 6. Limites connues

- **Waypoint lointain** : le jeu ne simule pas un terrain non chargé. Après `GroundWait`, l'altitude du joueur sert de repli ; l'explosion peut alors être sous terre ou en l'air, et les dégâts peuvent ne pas s'appliquer. `MoveStreamingFocus = 1` tente de charger la zone.
- **Nucléaire** : le relief vient de la carte des hauteurs du jeu, relue tous les 60 m environ (20 kt) : un talus ou un petit ravin n'y figure pas, et les immeubles sont ignorés.
- **Frappe** : l'avion n'est pas modélisé, et il n'y a pas d'autre son que celui des explosions du jeu.
- **Rayon** : `ADD_EXPLOSION` n'a pas de paramètre de rayon ; le mod répartit plusieurs explosions.
- **Relief** : la fumée de la frappe considère un sol plat. La profondeur de l'image la masque derrière le décor, mais elle ne contourne pas les bâtiments.
- **Lumière** : l'intensité du feu est réglée sur le banc d'essai. L'exposition du jeu peut demander d'ajuster `FireBrightness` et `FlashPower`, surtout de nuit.
- **Vent** : réglé dans le `.ini`, pas lu depuis le jeu.
- **Shared Mods Hub** : je n'ai trouvé aucune interface de ce nom dans le SDK fourni ; l'entrée est dans le menu pause VISE.
- **Avec `fumee_drift.asi`** : les deux greffons se chaînent sur le même appel en théorie ; non essayé.
