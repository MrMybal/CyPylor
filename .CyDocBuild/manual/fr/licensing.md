---
id: licensing
title: Licences et distribution
description: Retrouvez la licence CyPylor et les notices des composants optionnels et du lecteur.
section: Référence
parent: overview
order: 9
sourceRevision: 4
previous: troubleshooting
next:
---

## CyPylor {#license}

CyPylor utilise la licence MIT, copyright (c) 2026 MrMybal CyberAlien. Conservez
le copyright et la notice de permission dans les copies ou parties substantielles
du logiciel. Le texte complet est fourni dans le `LICENSE` du dépôt et dans
l'installation CMake sous `share/doc/CyPylor/LICENSE`.

## Composants et périmètre {#components}

| Bibliothèque · sources | Licence · texte | Utilisation / périmètre |
| --- | --- | --- |
| CySkalyr, CySokl (Cyngine, dernière version) | MIT ; texte livré avec leurs paquets | Bibliothèques de maths et de support ; liées par Core, types dans l'API publique |
| [SDL3](https://github.com/libsdl-org/SDL) | zlib ; `third_party/licenses/SDL3-zlib.txt` | Dépendance native optionnelle de Sdl3Devices ; liée en privé |
| [CyInsightLib](https://github.com/MrMybal/CyInsightLib) | MIT ; `DocData/licenses/CyInsightLib-MIT.txt` | Runtime commun de traçage optionnel, activé avec `CYPYLOR_TRACE` |
| [CyDoc 0.2.0](https://github.com/MrMybal/CyDoc) | MIT ; `DocData/licenses/CyDoc-MIT.txt` | Exécution du lecteur et génération de documentation |
| [marked](https://github.com/markedjs/marked) | MIT | Compilation Markdown pendant la génération de documentation |
| [PrismJS](https://github.com/PrismJS/prism) | MIT | Coloration du code pendant la génération de documentation |
| [esbuild](https://github.com/evanw/esbuild) | MIT | Assemblage de la documentation pendant sa génération |

Core n'a aucune dépendance tierce à l'exécution ; il lie les bibliothèques Cyngine CySkalyr et CySokl. La notice SDL3 est installée sous
`share/doc/CyPylor/licenses/`. Préservez les textes des licences tierces lors de
la distribution des logiciels correspondants. Ne revendiquez pas la création de
SDL3 et signalez clairement les sources SDL3 modifiées lorsque vous les
distribuez.

Le manuel généré contient les textes des licences CyPylor, CyDoc et SDL3 sous
`DocData/licenses/`. Les autres notices générées du lecteur restent dans DocData.
Node.js et les outils de génération de documentation ne sont pas nécessaires
pour le lire. Gardez `Documentation.html` avec le répertoire `DocData/` complet.
