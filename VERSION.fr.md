# CyPylor — Versions

## Non publié

Corrections issues de l'audit du 22 décembre 2026.

* **B1 — déclencheurs posés sur une action** (`InputSystem`) : `Released`, `Tap` et
  `HoldAndRelease` posés sur une action (`InputActionDesc::trigger`) ne se déclenchaient jamais,
  car le résultat des touches, `None` à l'image du relâchement, les plafonnait. Les déclencheurs
  de l'action décident maintenant seuls quand aucune touche de l'action n'a de déclencheur. Quand
  l'une en a, les deux niveaux doivent toujours être d'accord à la même image, et une touche sans
  déclencheur explicite laisse passer l'image de son relâchement.
  *Résultat modifié* : `DoubleTap` posé sur une action reste `Ongoing` entre les deux appuis au
  lieu d'émettre `Canceled`, et un `Combo` posé sur une action qui a aussi des touches simples ne
  demande plus que l'une d'elles soit maintenue.
* **B2 — un changement de touche refusé ne change rien** (`Rebinder::rebind`) : avec `Swap` ou
  `UnbindOther`, une touche verrouillée rencontrée après d'autres conflits rendait `Conflict`
  alors que ceux-ci étaient déjà modifiés, dans les contextes et dans le profil. Tous les conflits
  sont maintenant vérifiés d'abord. Il n'y a plus de limite de 32 conflits, et `firstConflict`
  reçoit la touche verrouillée quand il y en a une. `BindingProfile::applyTo` saute les touches
  marquées `.rebindable(false)`, qu'un fichier modifié à la main pouvait déplacer.
* **B3 — une touche sans nom ne fait plus perdre tout le fichier texte** (`TextBindingCodec`) : une
  touche sans nom était écrite `Key:Unknown`, que la lecture refusait avec toutes les autres
  lignes. Elle est maintenant écrite par son numéro (`Key:#300`), et une ligne illisible est
  ignorée : `decode` rend Ok avec le message « unreadable lines ignored », ou `ParseError` quand
  aucune touche n'est lisible. Les fichiers de la 0.4.0 ne perdent que leurs lignes `Key:Unknown`.
  *Ajouts à l'API* : 54 noms de `KeyCode` (touches brésiliennes, japonaises et coréennes, touches
  multimédias et de navigateur, `Help`, `Copy`...), et les boutons de souris 6 à 8 s'appellent
  « 6 », « 7 », « 8 ».
  *Format* : `kBindingFormatVersion` reste à 1, les fichiers de la 0.4.0 se lisent comme avant ; la
  0.4.0 refuse un fichier qui utilise un des nouveaux noms ou un numéro, comme elle refusait celui
  qu'elle écrivait elle-même. Le format binaire ne change pas.
* **A1 — la perte de focus arrête les vibrations** (`CySlynBridge`) : une vibration longue
  continuait après Alt+Tab, et sans fin chez un hôte qui ne se met plus à jour en arrière-plan.
  *Ajouts à l'API* : `InputSystem::stopRumble()` arrête tout de suite les moteurs du corps et des
  gâchettes de tous les périphériques, et `CySlynBridgeConfig::stopRumbleOnFocusLoss` (dernier
  membre, `true` par défaut) la fait appeler par `onFocusChanged(false)`. Les gâchettes
  adaptatives et les lumières sont des réglages et restent en place ; le runtime OpenXR arrête
  lui-même ses vibrations quand la session perd le focus.
* **B4 — `releaseAll()` relâche aussi ce qui vient d'être pressé** (`InputSystem`) : elle regardait
  l'état du dernier `update()`, si bien qu'un clic, une touche ou un doigt posé dans l'image même
  de la perte de focus restait enfoncé jusqu'au prochain appui. La demande passe maintenant dans
  la file et s'applique dans l'ordre, sous forme de relâchements ordinaires : le format des rejeux
  ne change pas. Elle annule aussi les doigts d'un hôte qui déclare son propre écran tactile au
  lieu de celui d'origine.
* **B5 — relâcher puis réappuyer dans la même image est un nouvel appui** (`InputSystem`) : les
  actions sont évaluées une fois par `update()`, sur l'état final, si bien que des clics rapides à
  faible nombre d'images par seconde manquaient : un bouton tenu, relâché et réappuyé entre deux
  mises à jour, ou un clic entier dans une image et l'appui suivant dans la suivante. Les
  déclencheurs voient maintenant aussi l'instant entre les deux appuis : `Pressed` et `Started`
  reviennent, `Released` et `Tap` se déclenchent pour le premier appui, `Hold` repart de zéro, un
  combo compte les deux, et deux clics dans une seule image font un `DoubleTap`. Pareil pour les
  gestes tap et swipe dans deux images de suite.
  *Résultat modifié*, seulement dans ces images : un enregistrement de la 0.4.0 qui en contient une
  se charge toujours, et `InputPlayer::firstDivergentTick()` la signale. *Ajouts à l'API* :
  `repressedEdges` dans `KeyboardState`, `MouseState`, `GamepadState` et `JoystickState`,
  `hatRepressedEdges` dans `JoystickState` ; la taille de ces structures change, il faut donc
  recompiler ce qui les inclut.
* **B6 — un glissement se termine toujours** (`GestureRecognizer`) : `Drag` / `Ended` ne venait que
  si le doigt se levait seul. Un second doigt, un `Cancel` (perte de focus comprise) ou un nouveau
  `Down` du même doigt arrêtait le glissement en silence, et l'application croyait qu'il
  continuait. Ils envoient maintenant `Ended` une fois, à la dernière position, avec le dernier
  mouvement.
* **B7 — impulsions courtes du chapeau d'un joystick** (`Sdl3DeviceBackend`) : un chapeau poussé
  puis revenu au centre entre deux `poll()` était perdu, comme les appuis courts sur les boutons
  avant la 0.4.0. Les chapeaux passent maintenant par le même anneau de 256 changements.
* **B8 — un échec de synchronisation OpenXR relâche les manettes** (`OpenXrInputSource`) : quand
  `xrSyncActions` échouait (session perdue), `beginFrame()` rendait l'erreur et gardait les
  dernières valeurs, si bien qu'une gâchette enfoncée le restait. Les deux manettes deviennent
  maintenant inactives ; elles reviennent à la première synchronisation qui réussit.
* Aucune empreinte figée ne change. `update()` coûte environ 3 ns de plus par touche liée
  (3 200 touches : 121 → 130 µs, MSVC Release), toujours sans allocation.
* Validé avec CySkalyr 0.12.1 sur CySokl 0.4.0 (paquets installés) et 0.5.0 (`b883034`) : MSVC
  statique, partagé, Core seul et ASan, paquet installé et consommateur, GCC sous Linux avec et
  sans ASan / UBSan. Android n'a pas été relancé.

## 0.4.0 — 2026-12-16

Version mineure : trois événements d'entrée qui se perdaient arrivent désormais (corrections
faites dans la copie de Cyngine le 2026-12-12). Aucun changement d'API ni de format ; le flux
d'événements change, et avec lui deux empreintes figées.

* **Les déplacements de souris sont fondus** (`InputSystem`) : un déplacement qui attend dans la
  file absorbe le suivant du même genre et du même périphérique (les deltas relatifs s'ajoutent,
  la position absolue est remplacée). Une souris rapide pendant une image longue remplissait la
  file, et ce qui suivait (un relâchement de touche) était perdu. Seuls les deux événements les
  plus récents sont regardés : rien n'est fondu à travers un bouton ou une touche, l'ordre avec
  eux est gardé.
* **Un changement de contexte garde l'état des autres liaisons** (`InputSystem`) : ajouter ou
  retirer un contexte remettait à zéro toutes les liaisons de tous les contextes, si bien qu'une
  touche tenue redéclenchait `Pressed` et que son `Hold` repartait. Un contexte dont les
  liaisons n'ont pas changé garde leur état (minuteries, fronts, lissage) ; une liaison qui
  devient bloquée ou libérée repart de zéro.
* **Appuis courts sur manette ou joystick** (`Sdl3DeviceBackend`) : l'état des boutons n'était
  lu que par sondage, et un bouton pressé puis relâché entre deux `poll()` était perdu. La
  surveillance d'événements note chaque changement de bouton dans un anneau de 256 entrées, que
  `poll()` rejoue dans l'ordre avant de lire l'état (anneau plein : l'état sondé a le dernier
  mot).
* **La trace suit `CYINSIGHTLIB_ENABLED`** quand `CYPYLOR_TRACE_ENABLED` n'est pas défini
  (`src/core/Insight.h`), pour un hôte qui compile lui-même les sources, comme Cyngine. Le CMake
  définit toujours `CYPYLOR_TRACE_ENABLED` d'après `CYPYLOR_TRACE`.
* **clang-cl** : les cibles de CyPylor prennent `/clang:-ffp-contract=off /clang:-fno-fast-math`
  au lieu de `/fp:precise`, que Clang 23 refuse à côté du `-ffp-contract=off` propagé par
  CySkalyr (`-Woverriding-option`, une erreur sous `/WX`). MSVC garde `/fp:precise`.
* **Empreintes modifiées** : `session.stateHash` `0xaf8e543059360ea1` → `0x62a9d95cc47edffe`,
  `format.replay.cypr` `0xff0a740b333c5a45` → `0x09a3f4415e61c60f`, 20 → 19 combos dans la
  session des empreintes (elle ajoute ou retire un contexte toutes les 900 ticks). Toutes les
  autres empreintes sont inchangées. Les rejeux enregistrés en 0.3 se chargent toujours ; là où
  un contexte a été ajouté ou retiré pendant qu'une touche était tenue,
  `InputPlayer::firstDivergentTick()` signale désormais ce tick.
* **Nouveaux tests** : `otherContextLeavesHeldKeysAlone` et `mouseFloodDoesNotDropTheKeyRelease`
  (`cypylor_enhanced_input`), un appui et un relâchement entre deux mises à jour
  (`cypylor_sdl3_virtual_gamepad`), `cypylor_insight_follows_off` (et `_on` avec
  `CYPYLOR_TRACE=ON`).
* Validée avec CySokl 0.4.0 (`13c1011`) et CySkalyr 0.12.0 (`a1414a4`).

## 0.3.2 — 2026-12-04

Version corrective : aucun changement d'API, de format ni de résultat.

* **CySkalyr 0.12.0** : validée avec CySkalyr 0.12.0 (`a1414a4`) et CySokl 0.3.1
  (`a2a6c2d`) sous Windows et Linux, statique et partagée ; aucune empreinte figée ne change.
  Le paquet installé demande CySkalyr 0.12 (`find_dependency` prend le `MAJOR.MINOR` avec
  lequel il a été construit), et une construction partagée lie `cyskalyr.dll` /
  `libcyskalyr.so.0.12`.
* **Retour aux préfixes officiels** : les constructions Release (Windows, Linux, Android)
  utilisent les paquets installés dans `../CySkalyr/build/install*` et
  `../CySokl/build/install*`, comme les presets ; `scripts/_deps.py` refuse un paquet dont la
  version n'est pas celle du dernier commit de son dépôt, si bien que CyPylor suit toujours la
  dernière version. MSVC Debug et les sanitizers gardent des paquets construits dans
  `build/deps` depuis ce commit.

## 0.3.1 — 2026-12-04

Version corrective : aucun changement d'API, de format ni de résultat.

* **Dernières dépendances** : validée avec CySokl 0.3.1 (`b9a4545`) et CySkalyr 0.11.1
  (`24ba251`) sous Windows et Linux, statique et partagée ; aucune empreinte figée ne change.
* **CyInsightLib 0.1.1** : le fournisseur de trace demande `find_package(CyInsightLib 0.1.1)`
  et récupère l'étiquette `v0.1.1` (`bc844721f2c1be0d037cc506be4f7d0d921329a4`), la révision
  qu'épinglent CySokl et CySkalyr. Même texte de licence MIT.
* **Windows, exécutifs partagés** : les DLL de CySkalyr, CySokl et CyInsightLib sont copiées à
  côté des exécutables une seule fois, par une cible `cypylor_runtime_dlls` dont dépend chaque
  exécutable. Une copie par exécutable après chaque édition de liens faisait échouer une
  construction parallèle quand les DLL avaient changé (deux copies du même fichier à la fois).

## 0.3.0 — 2026-12-04

Version mineure : un réglage nouveau (`Sdl3BackendConfig` s'agrandit), CySkalyr 0.11 et
CySokl 0.3. Aucun changement de format ni de résultat.

* **Dernières versions de CySokl et CySkalyr** : CyPylor se construit toujours contre le
  dernier commit de `../CySokl` et `../CySkalyr`, quelle que soit leur version :
  `scripts/_deps.py` construit chaque configuration de bureau dans `build/deps`
  (`git archive HEAD`) et ne vérifie plus de version minimale (`find_package(CySkalyr)` n'en
  demande aucune). Validée avec CySokl 0.3.0 (`2648905`) et CySkalyr 0.11.0 (`b4f0ab1`) sous
  Windows et Linux, statique et partagée : aucune empreinte figée ne change.
* **`Sdl3BackendConfig::discardDeviceEvents`** (désactivé par défaut) : en mode `pollOnly`,
  retire de la file de SDL les événements de joystick, de manette et de capteur après la
  lecture de l'état, comme le mode autonome, pour un hôte qui rend à SDL les événements qu'il
  ne lit pas (CySlyn dans Cyngine). Les autres types d'événement ne sont pas touchés ; le
  branchement à chaud passe toujours par la surveillance.
* **Trace CyInsightLib** commitée telle que Cyngine l'a copiée le 2026-12-03 (`CYPYLOR_TRACE`).

## 0.2.1 — 2026-12-01

Version corrective : aucun changement d'API, de format ni de résultat.

* **CySkalyr 0.10.0** : CyPylor est compilée et validée avec CySkalyr 0.10.0 (et
  0.7.0) et CySokl 0.2 sous Windows, Linux et sur Meta Quest 3. Chaque résultat a
  les mêmes bits qu'en 0.2.0 (empreintes figées inchangées). Le minimum reste
  CySkalyr 0.6.
* **Variantes des dépendances** : `scripts/_deps.py` compile les variantes Debug et
  sanitizer de CySkalyr / CySokl depuis le dernier commit de chaque dépôt
  (`git archive HEAD`), jamais depuis un arbre de travail en cours de modification ;
  un nouveau commit les reconstruit.
* **Linux partagé** : les tests s'exécutent sans `LD_LIBRARY_PATH` (depuis
  CySkalyr 0.7, la bibliothèque partagée porte un chemin d'exécution vers CySokl) ;
  CyPylor n'avait aucun contournement à retirer.

## 0.2.0 — 2026-11-30

CyPylor repose désormais sur **CySkalyr 0.6**, la bibliothèque de maths de Cyngine
(avec CySokl 0.2), et utilise partout le repère et les unités de Cyngine. Cette
version casse la compatibilité des sources et le format de replay.

* **Dépendance** : `CyPylor::Core` lie `CySkalyr::CySkalyr` (statique ou partagée) ;
  le paquet installé la trouve via `find_dependency`. SDL3 reste optionnelle.
* **Un repère, une unité** : +X vers l'avant, +Y à droite, +Z vers le haut, main
  gauche, 1 unité = 1 cm. Les backends convertissent une seule fois, à la frontière
  des périphériques : gyroscope de manette en rad/s autour des axes de Cyngine,
  accéléromètre en cm/s² (environ +981 sur Z au repos), poses OpenXR en centimètres
  dans le repère de Cyngine. Les positions tactiles restent des coordonnées d'écran
  normalisées.
* **API** : `cypylor::Vec2`, `Vec3` et `Quat` sont supprimés, sans alias ; l'API
  utilise `cyskalyr::Vec2`, `cyskalyr::Vec3` et `cyskalyr::Quat`. Les membres de
  `XrPose` et `XrControllerState` sont rangés du plus aligné au moins aligné.
  `InputValue::magnitude()` est `constexpr`. `ModifierState` reçoit un mémo exact.
* **Mêmes bits partout** : `pow`, `exp`, `atan2` et les autres fonctions
  élémentaires viennent de CySkalyr. Courbes de réponse, lissage, gestes, hachages
  d'état et replays donnent maintenant les mêmes bits sous Windows, Linux et Android
  (ils dépendaient de la bibliothèque C de chaque plateforme). Le modifier `Clamp`
  ramène une composante NaN à son minimum et vérifie `min <= max` en debug.
* **Format de replay `CYPR` v2** : les fichiers v1 (axes SDL / OpenXR, mètres) sont
  refusés avec `VersionMismatch` et un message explicatif ; enregistrez-les de
  nouveau. Les formats d'associations ne changent pas (`CYPB` v1,
  `cypylor-bindings 1`).
* **Performances** : courbes de réponse et lissage réutilisent leur dernier résultat
  quand les entrées n'ont pas changé (mémo exact, mêmes bits). `update()` avec
  3 200 associations : environ 124 µs sous Windows (contre 131 à 146 µs), 165 µs sur
  Meta Quest 3.
* **CyPylor::OpenXr** (optionnel, `CYPYLOR_ENABLE_OPENXR=ON`) : `IXrInputSource` sur
  les actions OpenXR avec les seuls en-têtes ; points d'entrée résolus via le
  `xrGetInstanceProcAddr` de l'application.
* **Compilation** : validation Linux (GCC 13.3, ASan/UBSan), presets
  `windows-msvc-shared` et `unix-shared`, Android API 28 par défaut, options
  `--shared` et `--asan` dans `scripts/build.py`, empreintes de résultats figées
  (test `cypylor_fingerprints`).

## 0.1.0 — 2026-11-28

Première version complète (jalons 0 à 3 de `docs/ExecutionPlan.md`).

Disponible sous forme de sources. Aucune désignation de maturité Alpha/Beta/Stable
n'a été établie. Le manuel hors ligne anglais/français utilise CyDoc 0.2.0 ; cela
ne change pas la version de la bibliothèque CyPylor.

* **Core** (C++20, sans dépendance) : `InputSystem`, actions Bool / Axis1D / Axis2D /
  Axis3D, contextes empilés avec priorité et consommation, modifiers, triggers
  (Down, Pressed, Released, Hold, HoldAndRelease, Tap, DoubleTap, Pulse, Chord,
  ChordBlocker, Combo), joueurs 0 à 7, connexion et assignation automatiques,
  gestes tactiles, `IXrInputSource`, remappage avec conflits, `BindingProfile`,
  codecs texte/binaire, `PromptResolver`, enregistrement/replay déterministe
  et `VirtualDeviceBackend`.
* **Sdl3Devices** : manettes SDL3, HOTAS, gyroscope/accéléromètre, pavé tactile,
  vibrations, Impulse Triggers, LED, gâchettes adaptatives DualSense et mode
  coopératif `pollOnly`.
* **CySlynBridge** optionnel, désactivé par défaut.
* Update sans allocation en régime établi, replay bit-exact et paquet CMake
  installé via `find_package(CyPylor CONFIG)`.

Formats binaires : replay `CYPR` v1, associations `CYPB` v1 / texte `cypylor-bindings 1`.

## Limites connues

* Linux est validé avec GCC 13.3 (Ubuntu 24.04 sous WSL) ; les presets macOS sont
  fournis mais non validés.
* Les paquets CySkalyr 0.6 et CySokl 0.2 doivent être compilés pour la même
  plateforme (et, pour les compilations ASan ou Debug sous Windows, le même
  runtime) ; `scripts/_deps.py` compile ces variantes dans `build/deps`.
* Les entrées matérielles Android nécessitent un APK avec SDLActivity ; l'exécution
  de Core dans un shell ne valide pas les manettes Android.
* La XR utilise l'adaptateur optionnel `CyPylor::OpenXr` ou un `IXrInputSource`
  fourni par l'application ; l'adaptateur n'est validé qu'avec un runtime simulé.
* L'intégration CySlyn exige un paquet `CySlyn::Core` compatible et la transmission
  des événements applicatifs ; aucune fonction d'attachement automatique à la
  file d'événements n'est livrée.
* Haptique, capteurs et gâchettes adaptatives dépendent des capacités du matériel.
* Le replay exige les mêmes actions/contextes et changements de contexte aux
  mêmes ticks. Le déterminisme des entrées ne vérifie pas à lui seul la physique.

Signalez les défauts reproductibles dans le [suivi des problèmes](https://github.com/MrMybal/CyPylor/issues).
