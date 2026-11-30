---
id: api
title: Référence de l'API publique
description: Retrouvez les en-têtes publics, les signatures courantes et les contrats de gestion d'erreur.
section: Référence
parent: overview
order: 7
sourceRevision: 2
kind: api
previous: integration
next: troubleshooting
---

## En-têtes et responsabilités {#headers}

Tous les noms appartiennent à `cypylor`, les littéraux d'identifiant à
`cypylor::literals`. Les vecteurs et rotations de l'API sont ceux de CySkalyr
(`cyskalyr::Vec2`, `cyskalyr::Vec3`, `cyskalyr::Quat`), sans alias CyPylor. `<cypylor/CyPylor.h>` regroupe Core. Incluez explicitement
les en-têtes des backends et du bridge optionnels.

| Include sous `cypylor/` | Interfaces publiques |
| --- | --- |
| `engine/InputSystem.h` | `InputSystem`, `InputSystemConfig`, requêtes de frame et injection d'événements |
| `actions/InputAction.h` | `InputActionDesc`, types de valeur, phases et accumulation |
| `actions/MappingContext.h` | `MappingContext`, associations et configuration fluide |
| `actions/InputSource.h` | Sources clavier, souris, manette, joystick, geste et XR |
| `actions/Modifiers.h`, `actions/Triggers.h` | Transformations des valeurs et conditions d'activation |
| `actions/Rebinding.h` | Options de capture, conflits, profils et codecs |
| `actions/PromptResolver.h` | Libellés UI et identifiants d'icône |
| `devices/DeviceBackend.h` | `IDeviceBackend`, `IInputSink`, événements bruts et informations des périphériques |
| `devices/VirtualDeviceBackend.h` | Producteur de périphériques synthétiques |
| `devices/Touch.h`, `devices/XrInputSource.h` | Gestes et entrées XR fournies par l'application |
| `devices/Haptics.h` | Requêtes de vibration, couleurs LED et effets des gâchettes adaptatives |
| `replay/InputRecorder.h`, `replay/InputPlayer.h` | Enregistrement, stockage et vérification des replays |
| `backends/Sdl3Devices.h` | `Sdl3DeviceBackend`, `Sdl3BackendConfig` |
| `bridge/CySlynBridge.h` | Transmission d'événements par `bridge::CySlynBridge` |
| `core/Status.h`, `core/Version.h`, `core/Hash.h` | Résultats d'opération, constantes de version et hachages stables |

## Signatures courantes d'InputSystem {#system}

```cpp
Status registerAction(const InputActionDesc& desc);
Status addMappingContext(const MappingContext& context,
                         std::int32_t priority, PlayerIndex player = 0);
Status removeMappingContext(ContextId context, PlayerIndex player = 0);
Status addBackend(IDeviceBackend& backend);
void update(float dt) noexcept;
const ActionState& actionState(ActionId action, PlayerIndex player = 0) const noexcept;
InputValue actionValue(ActionId action, PlayerIndex player = 0) const noexcept;
bool isTriggered(ActionId action, PlayerIndex player = 0) const noexcept;
void setRecorder(InputRecorder* recorder) noexcept;
std::uint64_t stateHash() const noexcept;
```

Ce sont des signatures de membres, pas une déclaration autonome de classe.
`desc` définit l'action, `context` est un contexte emprunté, `priority` ordonne la
pile et `player` choisit un des huit joueurs. `dt` est le temps écoulé en secondes.
Les requêtes renvoient l'état/la valeur évalués pour la frame courante ; les
actions ou joueurs inconnus renvoient un état nul. `setRecorder(nullptr)` détache
l'enregistrement.

## Status et opérations bornées {#status}

Utilisez la conversion booléenne pour vérifier un `Status`, puis consultez son
`code()` pour traiter une erreur précise. N'ignorez pas un échec d'initialisation
en poursuivant comme si le backend ou le contexte avait été enregistré. Les
appels dépendants des capacités peuvent renvoyer `Unsupported`. Le remappage
peut renvoyer `Conflict` ; le décodage, `ChecksumMismatch` ou `VersionMismatch`.

Certaines API renvoient un nombre total tout en écrivant au plus la capacité du
span fourni, notamment `findBindings()` et l'énumération des conflits. Un span
est un stockage emprunté ; sa durée de vie doit couvrir l'appel. Consultez le
[guide des capacités](doc:integration#capacity) pour les limites de construction
et le [guide du replay](doc:replay#play) pour les contrôles de tick.

## Points d'extension {#extensions}

Implémentez `IDeviceBackend` pour connecter un autre producteur matériel/d'événements,
`IXrInputSource` pour intégrer un runtime XR ou `IBindingCodec` pour conserver un
autre format de profil. Respectez les contrats des en-têtes publics pour
l'initialisation, l'interrogation et la propriété. Ces points d'extension
n'exigent pas d'exposer SDL3 aux consommateurs de Core.
