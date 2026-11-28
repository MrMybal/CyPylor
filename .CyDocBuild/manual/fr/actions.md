---
id: actions
title: Actions et contextes de mapping
description: Associez une première action, transformez les valeurs et choisissez les déclenchements.
section: Manuel / Entrées
parent: overview
order: 2
sourceRevision: 1
previous: installation
next: devices
---

## Associer une première action {#first-action}

Cet exemple autonome sans fenêtre injecte un appui sur Espace et vérifie l'action
Jump. Liez-le à `CyPylor::Core`.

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

Dans une application, créez les actions et contextes à l'initialisation,
transmettez les événements des périphériques, appelez `update(dt)` une fois par
frame, puis interrogez les actions. Les contextes sont référencés et non copiés :
gardez chacun en vie jusqu'à son retrait.

## Valeurs, contextes et consommation {#contexts}

`Bool` utilise `x` comme 0/1, `Axis1D` utilise `x`, `Axis2D` utilise `x,y` et
`Axis3D` utilise `x,y,z`. Les identifiants d'action/contexte sont des hachages FNV-1a
stables, avec les littéraux `_action` et `_context`. Construisez un composite clavier avec plusieurs associations
`InputSource::key()`, les modifiers negate/swizzle et une accumulation cumulative.
Utilisez `InputSource::gamepadStick(GamepadStick::Left)` pour un stick.

Ajoutez un contexte avec `addMappingContext(context, priority, player)`. Les
priorités hautes sont évaluées en premier. Une action dont `consumeInput` est
activé bloque la même source dans les contextes inférieurs. La consommation est
activée par défaut. Retirez un contexte avec `removeMappingContext()` ; ses
modifications sont prises en compte à l'update suivant. Choisissez l'accumulation
`HighestAbsolute` ou `Cumulative` lorsque plusieurs associations contribuent.

## Transformer les valeurs {#modifiers}

| Modifier | Effet |
| --- | --- |
| `deadZone(lower, upper, type)` | Zone morte axiale/radiale avec remise à l'échelle |
| `negate(x, y, z)` | Inverser le signe des composantes choisies |
| `swizzleAxes(order)` | Réordonner les axes |
| `scale` / `sensitivity(x, y, z)` | Multiplier les composantes |
| `responseCurve(ex, ey, ez)` | Appliquer des courbes de puissance signées |
| `smooth(tau)` | Lissage exponentiel déterministe |
| `scaleByDeltaTime()` | Multiplier par le delta de frame |
| `clamp(min, max)` | Borner les composantes |

L'ordre d'évaluation est : source → conversion de type → modifiers d'association
→ triggers d'association → accumulation → modifiers d'action → triggers d'action.

## Choisir les triggers et lire les transitions {#triggers}

| Trigger | Activation |
| --- | --- |
| `down(th)` | Pendant l'actionnement |
| `pressed(th)` / `released(th)` | Une frame sur le front correspondant |
| `hold(t, oneShot)` | Après la durée de maintien |
| `holdAndRelease(t)` | Au relâchement après la durée de maintien |
| `tap(t)` / `doubleTap(tap, gap)` | Relâchement rapide / second appui |
| `pulse(interval, onStart, limit)` | Activation périodique pendant le maintien |
| `chord(action)` | Exiger une autre action déclenchée ; trigger implicite |
| `chordBlocker(action)` | Bloquer lorsqu'une autre action se déclenche |
| `combo(cancel).then(action, delay)` | Séquence ordonnée de six étapes au maximum |

Sans trigger explicite, une valeur non nulle déclenche l'action. Les triggers
explicites se combinent par OU ; les conditions implicites par ET ; tout bloqueur
actif interdit le résultat. Les dépendances sont évaluées avant les actions qui
les utilisent.

`actionState()` expose les événements Started, Ongoing, Triggered, Completed et
Canceled, les durées et la valeur courante. Utilisez `isTriggered()`, `wasStarted()`,
`wasCompleted()` ou `wasCanceled()` pour les requêtes simples. Une action ou un
joueur absent renvoie un état nul.

Les exemples du dépôt `EnhancedInputOnFootAndShip.cpp` et
`CombosChordsAndRebinding.cpp` illustrent les changements de contexte et les
triggers composés.
