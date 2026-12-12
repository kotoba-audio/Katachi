# Architecture

```
Source/
├─ PluginProcessor.{h,cpp}   processeur JUCE : bus, prepare/process, modes de phase, état, programmes
├─ PluginEditor.{h,cpp}      éditeur : vue logique 1200 × 720 mise à l'échelle, vblank, clavier
├─ dsp/
│  ├─ FilterMath.h           LA source de vérité : prototypes analogiques, SVF, biquads « matched »,
│  │                         cascades de cuts, réponses (utilisé par le DSP, l'UI et les tests)
│  ├─ BandProcessor.*        une bande IIR (Zero Latency / Natural Phase), lissages, fondus
│  ├─ LinearPhaseEngine.*    FIR + convolution FFT partitionnée, thread de conception, échange sans verrou
│  └─ Analyzer.*             FIFO audio → UI (AbstractFifo) et spectre 4096 points
├─ state/
│  ├─ Parameters.*           disposition APVTS, identifiants, formatage, opérations sur les bandes
│  ├─ ABSlots.*              comparaison A/B et sérialisation
│  └─ Presets.*              presets d'usine (aussi programmes de l'hôte) et presets utilisateur
└─ ui/                       dessin : design system Kotoba Audio (module kotoba_ui)
   ├─ Theme.*                taille de référence, icônes de formes, chevron, aides de texte
   ├─ Controls.*             segmenté relié à un paramètre choix, boutons icônes
   ├─ Dropdown.*             menus dessinés dans l'éditeur (MenuHost) et leurs déclencheurs
   ├─ Knob.*                 potentiomètre : affichage kotoba::Knob, gestes (Maj, Alt+clic, double-clic)
   ├─ ResponseGraph.*        grille, spectre, courbes, nœuds, info-bulle, interactions
   ├─ EqPanel.*              module 01 EQ : compteur de bandes, analyseur, plage, graphe
   ├─ BandPanel.*            panneau flottant de la bande sélectionnée
   ├─ TopBar.*               en-tête kotoba::PluginHeader : presets, A | B, copie, Reset
   └─ BottomBar.*            modules 02 PHASE et 03 OUTPUT
```

## Flux du signal

```
entrée ─┬─► [analyseur Pre] ─► mode actif :
        │                        Zero Latency  : 8 × BandProcessor (SVF TPT)
        │                        Natural Phase : 8 × BandProcessor (biquads matched)
        │                        Linear Phase  : LinearPhaseEngine (FIR, latence N/2)
        │                     ─► fondu de changement de mode ─► gain de sortie (lissé)
        │                     ─► [analyseur Post] ─► sortie
        └─► (Linear Phase) ligne à retard N/2 utilisée par processBlockBypassed
```

## Threads

| Thread | Rôle | Échanges |
| --- | --- | --- |
| Audio | `processBlock` : lit les paramètres (atomiques), traite, pousse l'analyseur | aucune allocation, aucun verrou |
| Conception FIR | `LinearPhaseEngine::run` : toutes les 15 ms, si la version des paramètres a changé, conçoit le FIR et calcule le spectre des partitions dans *son* slot, puis le publie | `pendingSlot` / `freedSlot` (atomiques) |
| Message / UI | éditeur, vblank à la cadence de l'écran : lit la FIFO, calcule la FFT, recalcule les courbes modifiées | `AbstractFifo`, paramètres |

### Échange sans verrou du FIR

Il y a deux slots de spectres, alloués dans `prepare()`.

1. Le thread de conception écrit uniquement dans le slot qu'il possède, puis le publie :
   `pendingSlot = w`, et il ne possède plus aucun slot.
2. Au début de la partition suivante, le thread audio récupère `pendingSlot` (exchange), en fait le
   slot actif, et fond de l'ancien filtre vers le nouveau sur cette partition. Il rend ensuite l'ancien
   slot : `freedSlot = ancien`.
3. Le thread de conception récupère `freedSlot` avant d'écrire à nouveau.

Aucun slot n'est jamais lu et écrit en même temps, et le thread audio n'attend jamais.

## Une seule source de vérité

`FilterMath.h` calcule tous les coefficients et toutes les réponses :

- `BandProcessor` traite avec `makeSvf()` et `makeMatched()` ;
- `LinearPhaseEngine` conçoit son FIR à partir de `analogMagnitude()` ;
- `ResponseGraph` dessine avec `BandEvaluator`, qui appelle ces mêmes fonctions selon le mode affiché.

Les tests vérifient les deux côtés : le DSP mesuré correspond à `FilterMath` à 0,01 dB près, et
`FilterMath` correspond aux formules analytiques écrites indépendamment à 0,1 dB près.

## Format de l'état

Les données binaires de l'état contiennent le XML de l'APVTS (`KATACHI`), avec un paramètre par enfant
`PARAM`. On y trouve en plus :

- les propriétés `pluginVersion`, `editorScale` et `presetName` ;
- l'enfant `ABSlots` (attribut `active`), qui contient deux enfants `Slot` (attribut `index`) avec une
  propriété par paramètre de bande et `output_gain`. Le slot actif est toujours recapturé depuis les
  paramètres au moment de la sauvegarde.

Les identifiants de paramètres sont stables (`ParameterID` en version 1) : `b1_used` … `b8_slope`,
`output_gain`, `phase_mode`, `analyzer_mode`, `display_range`.
