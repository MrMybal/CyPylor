<table width="100%">
  <tr>
    <td width="300" align="left" valign="top">
      <a href="Documentation/Documentation.html#/fr/overview">Manuel (HTML local)</a><br>
      <a href="https://github.com/MrMybal/CyPylor">Dépôt</a><br>
      <a href="https://github.com/MrMybal/CyPylor/issues">Problèmes</a><br><br>
      <sub>README</sub><br>
      <a href="README.md">English</a> · <a href="README.fr.md">Français</a>
    </td>
    <td width="400" align="center" valign="middle">
      <strong>CyPylor</strong><br><sub>Enhanced Input pour Cyngine</sub>
    </td>
    <td width="300" align="right" valign="top">
      <p><sub>Licence de la bibliothèque</sub><br><a href="LICENSE"><strong>MIT</strong></a></p>
      <p><sub>Version</sub><br><a href="VERSION.fr.md"><strong>0.3.2</strong></a><br><strong>Distribution des sources</strong></p>
      <p><sub>C++20 · Windows · Linux · macOS · Android</sub></p>
    </td>
  </tr>
</table>

<h1 align="center">CyPylor</h1>

Une bibliothèque Enhanced Input C++20 autonome pour les développeurs de jeux et
de moteurs. Transformez les événements des périphériques en actions grâce aux
contextes de mapping, modifiers, triggers, joueurs, remappage et replay déterministe.
CyPylor ne possède pas de fenêtre ; Core n'a aucune dépendance tierce à l'exécution
et repose sur CySkalyr, la bibliothèque de maths de Cyngine (+X vers l'avant, +Y à
droite, +Z vers le haut, main gauche, centimètres).

> **0.3.2 · Distribution des sources.** Consultez les [notes de version et limites des plateformes](VERSION.fr.md)
> avant l'intégration. Aucune désignation de maturité Alpha/Beta/Stable n'a été établie.

## Utiliser la bibliothèque

Définissez des actions comme Jump ou Move, associez des sources clavier/manette
dans des contextes, puis interrogez les états après chaque update. Empilez un
contexte de menu ou de véhicule au-dessus du jeu et laissez la consommation des
entrées résoudre les priorités.

Cet exemple complet fonctionne sans matériel ni SDL3 :

```cpp
#include <cypylor/CyPylor.h>
using namespace cypylor;
using namespace cypylor::literals;

int main() {
    MappingContext onFoot("OnFoot");
    InputSystem input;
    if (!input.registerAction(InputActionDesc::make("Jump", ValueType::Bool))) return 1;
    onFoot.map("Jump"_action, InputSource::key(KeyCode::Space))
          .trigger(Trigger::pressed());
    if (!input.addMappingContext(onFoot, 0)) return 1;
    input.pushKey(KeyCode::Space, true);
    input.update(1.0f / 60.0f);
    return input.isTriggered("Jump"_action) ? 0 : 1;
}
```

Dans un jeu, transmettez les événements de l'hôte avant `update(dt)`, puis lisez
les actions. Gardez les contextes enregistrés en vie et utilisez l'API sur le
thread de jeu/entrée.

## Fonctionnalités

- Actions Bool / Axis1D / Axis2D / Axis3D, priorités et consommation des entrées.
- Zones mortes, swizzle, sensibilité, courbes et lissage ; maintien, tap,
  double tap, pulse, accords, bloqueurs et combos.
- Huit joueurs, assignation à la connexion, gestes tactiles et interface
  `IXrInputSource` pour un adaptateur OpenXR fourni par l'application.
- Remappage en direct avec politiques de conflit, profils texte/binaire et
  libellés/identifiants d'icône UI adaptés au périphérique.
- Enregistrement des entrées brutes, deltas et hachages d'état par tick pour
  vérifier les replays ; updates d'actions préalloués en régime établi.
- Backend SDL3 optionnel pour manettes, HOTAS, capteurs, pavés tactiles,
  vibrations, LED et gâchettes adaptatives DualSense selon le matériel.
- Transmission optionnelle des événements CySlyn, entrées synthétiques et
  backends personnalisés.

---

## Installation

Utilisez CMake 3.24+, un compilateur C++20 et Python 3 pour les scripts d'aide.
Core nécessite **CySkalyr** et **CySokl**, toujours à leur dernière version (validée avec
CySkalyr 0.12.0 et CySokl 0.3.1) : les scripts prennent les paquets officiels installés dans
`../CySkalyr/build/install*` et `../CySokl/build/install*`, et refusent un paquet plus ancien
que le dernier commit de son dépôt (ou prennent `CYSKALYR_PREFIX` / `CYSOKL_PREFIX`). Les presets Windows utilisent Visual Studio 2022 x64 ; ceux de Linux/macOS,
Ninja. Android nécessite son NDK. Consultez les [limites des plateformes](VERSION.fr.md#limites-connues).

```sh
git clone https://github.com/MrMybal/CyPylor.git
cd CyPylor
python scripts/build.py --preset windows-msvc-core --install
```

Configurez votre application avec `-DCMAKE_PREFIX_PATH=<CyPylor>/build/install;<préfixe CySkalyr>;<préfixe CySokl>` :

```cmake
find_package(CyPylor 0.2 CONFIG REQUIRED)
target_link_libraries(game PRIVATE CyPylor::Core)
```

Ouvrez `Documentation/Documentation.html` depuis les sources pour le manuel
anglais/français complet. L'aperçu de fichiers GitHub n'exécute pas le lecteur ;
ouvrez le HTML local après avoir cloné/téléchargé les sources. Gardez le dossier
`Documentation/` entier. La lecture ne nécessite ni serveur ni Node.js. Le manuel
utilise **CyDoc 0.2.0** ; la bibliothèque CyPylor est en **0.3.2**.

## Débogage avec CyInsightLib

Utilisez `python scripts/build.py --trace` pour instrumenter uniquement CyPylor.
L’application possède la session et partage un runtime compatible avec ses modules.
Le mode OFF par défaut ne dépend pas de CyInsightLib. Consultez le [guide d’intégration](docs/Insight.md)
et le [manuel du traçage](Documentation/Documentation.html#/fr/insight).

## Compilation des sources et bibliothèques optionnelles

<details>
<summary>SDL3, presets, exemples et commandes de validation</summary>

CMake ne télécharge jamais SDL3. Fournissez un arbre de sources local existant :

```sh
python scripts/build.py --sdl3-dir ../third_party/SDL3 --install
python scripts/validate.py --measure
python scripts/build_android.py --ndk <NDK>
```

Ordre de résolution : cible existante `SDL3::SDL3-static` / `SDL3::SDL3`,
`CYPYLOR_SDL3_SOURCE_DIR`, `third_party/sdl3/`, puis `find_package(SDL3 CONFIG)`.
Consultez le récapitulatif CMake pour confirmer la construction du backend.
Liez `CyPylor::CyPylor` pour Core et Sdl3Devices lorsque disponible.

Sous Linux/macOS, utilisez `--preset unix-release`. Pour Core seul :

```sh
cmake --preset unix-release -DCYPYLOR_WITH_SDL3=OFF
cmake --build --preset unix-release
cmake --install build/unix-release --prefix build/install
```

Les presets activent tests, exemples et avertissements en erreurs. Quatre
exemples couvrent les contextes, combos/remappages, replay et haptique.
`CYPYLOR_ENABLE_CYSLYN=ON` exige une installation compatible de `CySlyn::Core`.
Pour partager SDL3 avec des fenêtres, ajoutez CySlyn d'abord ou désactivez
`CYPYLOR_SDL3_INPUT_ONLY`.

Consultez l'[architecture](docs/Architecture.md), les [contrats consommateurs](docs/ConsumerHandoff.md)
et les [options du manuel](Documentation/Documentation.html#/fr/installation/options).

</details>

---

## Licence

CyPylor utilise la [licence MIT](LICENSE), copyright (c) 2026 MrMybal CyberAlien.
Préservez les notices complètes des composants redistribués.

| Bibliothèque · sources | Licence · texte | Utilisation / périmètre |
| --- | --- | --- |
| CySkalyr · CySokl (Cyngine, dernière version) | MIT, texte livré avec leurs paquets | Bibliothèques de maths et de support liées par Core ; leurs types font partie de l'API |
| [SDL3](https://github.com/libsdl-org/SDL) | [zlib](third_party/licenses/SDL3-zlib.txt) | Backend natif Sdl3Devices optionnel ; lié en privé ; absent de Core |
| [CyInsightLib](https://github.com/MrMybal/CyInsightLib) | [MIT](third_party/licenses/CyInsightLib-MIT.txt) | Runtime partagé de traçage optionnel avec `CYPYLOR_TRACE=ON` |
| [CyDoc 0.2.0](https://github.com/MrMybal/CyDoc) | [MIT](Documentation/DocData/licenses/CyDoc-MIT.txt) | Lecteur et génération de documentation ; non lié au C++ |
| [marked](https://github.com/markedjs/marked) | [MIT](Documentation/DocData/licenses/marked-MIT.txt) | Génération de documentation uniquement |
| [PrismJS](https://github.com/PrismJS/prism) | [MIT](Documentation/DocData/licenses/PrismJS-MIT.txt) | Coloration du code pendant la génération |
| [esbuild](https://github.com/evanw/esbuild) | [MIT](Documentation/DocData/licenses/esbuild-MIT.txt) | Assemblage de la documentation pendant la génération |

## Références

- [Manuel HTML](Documentation/Documentation.html#/fr/overview) · [Manuel anglais](Documentation/Documentation.html#/en/overview)
- [Notes de version](VERSION.fr.md) · [Détails des licences](docs/Licensing.md)
- [Dépôt des sources](https://github.com/MrMybal/CyPylor) · [Suivi des problèmes](https://github.com/MrMybal/CyPylor/issues)
