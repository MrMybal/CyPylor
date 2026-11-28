---
id: rebinding
title: Remapper les commandes et sauvegarder les profils
description: Capturez une source, résolvez les conflits et conservez les associations du joueur.
section: Manuel / Entrées
parent: actions
order: 4
sourceRevision: 1
previous: devices
next: replay
---

## Capturer une nouvelle source {#capture}

Appelez `beginCapture(options)`, continuez à appeler `update(dt)`, puis consultez
`captureStatus()`. À l'état `Captured`, lisez `capturedSource()` et appliquez la
surcharge. Réinitialisez la capture après avoir traité Captured, Canceled ou
TimedOut.

```cpp
CaptureOptions options;
options.allowedKinds = deviceKindBit(DeviceKind::Gamepad);
options.player = 0;
Status listening = input.beginCapture(options);
// Dans la boucle de frame, après input.update(dt) :
if (input.captureStatus() == CaptureStatus::Captured) {
    InputSource source = input.capturedSource();
    // Appliquez source via Rebinder::rebind() et vérifiez le résultat.
    input.resetCapture();
}
```

Le délai par défaut est de dix secondes. Échap/Start annulent. Les mouvements de
souris et gestes sont exclus sauf demande explicite. La capture d'axe attend un
franchissement de seuil : une manette des gaz déjà au repos à -1 ne s'associe pas
immédiatement. Le demi-axe capturé identifie le sens positif/négatif. Les actions
sont neutralisées pendant l'écoute par défaut, et la source capturée/d'annulation
reste neutralisée jusqu'à son relâchement.

## Résoudre les conflits {#conflicts}

```cpp
MappingContext* scope[] = {&onFoot, &menu};
BindingProfile profile("Player One");
Status result = Rebinder::rebind(onFoot, "Jump"_action, 0,
    InputSource::key(KeyCode::C), ConflictPolicy::Swap, scope, &profile);
```

Ce fragment suppose des contextes/actions existants et les espaces de noms
`cypylor` et `cypylor::literals`. Le périmètre définit les contextes participant
à la résolution des conflits.

| Politique | Association existante en conflit |
| --- | --- |
| `Reject` | Reste inchangée ; renvoie `StatusCode::Conflict` |
| `Swap` | Reçoit l'ancienne source de l'association remappée |
| `UnbindOther` | Reçoit une source vide |
| `Allow` | Garde sa source ; les deux restent actives |

Utilisez `Rebinder::findConflicts()` pour expliquer les conflits dans l'interface.
Les associations marquées `.rebindable(false)` ne peuvent être ni remappées ni
déplacées.

## Conserver les surcharges {#profiles}

`BindingProfile` conserve des surcharges `(context, action, slot) → source` sans
remplacer les valeurs par défaut de l'application. Au démarrage, décodez les
données sauvegardées et appelez `profile.applyTo(context)` pour chaque contexte
concerné.

```cpp
std::vector<std::uint8_t> bytes;
TextBindingCodec codec;
Status saved = codec.encode(profile, bytes);
BindingProfile loaded;
Status restored = codec.decode(bytes, loaded);
// Vérifiez saved/restored avant d'utiliser bytes/loaded.
```

L'application gère les entrées/sorties de fichiers. `TextBindingCodec` produit
le format `cypylor-bindings 1`, adapté aux diffs. `BinaryBindingCodec` utilise
le format `CYPB` version 1 avec CRC-32. Traitez explicitement `ChecksumMismatch`
et `VersionMismatch`. Implémentez `IBindingCodec` pour un autre format de
stockage ; aucune dépendance CyKive n'est nécessaire.
