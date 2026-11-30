---
id: replay
title: Enregistrer et rejouer les entrées
description: Réservez un enregistreur, sauvegardez une session et vérifiez les états d'action rejoués.
section: Manuel / Intégration
parent: integration
order: 5
sourceRevision: 2
previous: rebinding
next: integration
---

## Enregistrer une session {#record}

Créez un enregistreur, réservez le stockage avant d'entrer dans la boucle de
frame et attachez-le avec `setRecorder()`. Gardez-le en vie pendant son attachement.

```cpp
InputRecorder recorder;
recorder.start(60 * 60 * 10, 200000);
input.setRecorder(&recorder);
// À chaque frame : transmettre les événements, puis input.update(fixedDt).
// À la fin de la session :
recorder.stop();
input.setRecorder(nullptr);
std::vector<std::uint8_t> bytes;
Status saved = recorder.recording().save(bytes);
```

L'enregistrement contient les événements bruts consommés, les assignations de
joueur, les connexions/déconnexions, la XR, le `dt` de chaque tick et son hachage
des états d'action. Il n'enregistre pas les appels applicatifs tels que
l'enregistrement des actions ou les changements de pile de contextes.

Par défaut, `allowGrowth` est désactivé. Si la capacité réservée en ticks ou
événements est dépassée, l'enregistreur s'arrête et `overflowed()` devient vrai.
Réservez une capacité suffisante plutôt que d'activer la croissance lorsque
les allocations pendant la frame doivent être évitées.

## Rejouer avec la même configuration {#play}

Chargez les octets dans `InputRecording`, configurez un nouvel `InputSystem` avec
les mêmes actions et contextes, sans backend réel attaché. Répétez les changements
de contexte pilotés par l'application aux indices de tick d'origine.

```cpp
InputRecording recording;
Status loaded = recording.load(bytes);
// Ne continuer que si loaded indique un succès.
InputPlayer player(recording);
// replaySystem possède la configuration d'actions/contextes d'origine.
while (player.step(replaySystem)) {
    // Consommer les actions rejouées de ce tick.
}
bool matches = player.verified();
auto firstMismatch = player.firstDivergentTick();
```

`step()` injecte un tick, met à jour le système avec son delta enregistré et
compare le hachage d'état obtenu. `playAll()` renvoie `ChecksumMismatch` à la
première divergence. `verified()` ne décrit que les ticks déjà traités : terminez
le replay avant de considérer l'enregistrement entier comme vérifié.

## Coupler les entrées à une simulation {#simulation}

Utilisez le même pas fixe pour les entrées et la physique. Lisez les actions après
`InputSystem::update(fixedDt)`, appliquez les commandes, puis avancez la simulation.
Pour le replay, conservez l'état initial du monde et la logique applicative
d'origine, ainsi que la configuration des entrées. Le déterminisme des entrées
ne rend pas à lui seul un moteur physique arbitraire déterministe.

L'exemple `DeterministicReplayDemo.cpp` du dépôt montre ce couplage avec un petit
corps de substitution. Les consommateurs Cyphys doivent aussi activer les
réglages de déterminisme physique. Le format d'enregistrement `CYPR` version 2
utilise CRC-32 ; ce CRC détecte les corruptions, sans authentifier les données.
L'application gère les fichiers et les décisions de confiance.

La version 2 stocke les valeurs dans le repère et les unités de Cyngine. Charger un
fichier en version 1 (CyPylor 0.1 : axes SDL / OpenXR, mètres) renvoie
`VersionMismatch` avec un message qui l'explique : enregistrez la session de
nouveau. Il n'existe pas de lecteur de conversion.
