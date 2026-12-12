# Katachi 形

**Katachi** (形, « forme ») est l'égaliseur paramétrique de [Kotoba Audio](https://github.com/kotoba-audio) :
jusqu'à 8 bandes, trois modes de phase, un analyseur de spectre et l'interface commune des plugins Kotoba
Audio (papier crème, encre, filets). Il existe en
**VST3**, **AU** (macOS) et **application autonome**, sous licence MIT.

![Interface de Katachi](docs/screenshot.png)

## Fonctions

- **8 bandes** : Bell, Low Shelf, High Shelf, Low Cut, High Cut et Notch.
  - Fréquence de 20 Hz à 20 kHz, gain de −30 à +30 dB, Q de 0.1 à 10 (0.71 par défaut pour les cuts et
    les shelves, 1.0 pour les bells).
  - Pentes des cuts : 12, 24 ou 48 dB/oct (biquads en cascade).
- **Trois modes de phase** :

  | Mode | Filtres | Latence |
  | --- | --- | --- |
  | Zero Latency | SVF TPT (Andrew Simper, Cytomic), réglages lissés sans clic | 0 |
  | Natural Phase | biquads « matched » (Martin Vicanek) : pas de tassement près de Nyquist | 0 |
  | Linear Phase | FIR construit à partir de la courbe, convolution FFT partitionnée | 4 096 échantillons à 44,1 et 48 kHz |

- **Analyseur** : FFT 4096 points, fenêtre de Hann, recouvrement de 50 %, avant (Pre) ou après (Post)
  l'égaliseur.
- **A/B** avec copie d'un slot vers l'autre, 9 presets d'usine (aussi exposés comme programmes de
  l'hôte), et presets utilisateur.
- **Gain de sortie** ±18 dB et **plage d'affichage** ±6, ±12, ±18 ou ±30 dB.
- Mono et stéréo, de 44,1 à 192 kHz, bypass de l'hôte compensé en latence.

La courbe affichée est calculée avec **les mêmes coefficients** que le traitement audio : une seule
source de vérité, `Source/dsp/FilterMath.h`.

## Raccourcis

| Geste | Effet |
| --- | --- |
| Glisser un nœud | fréquence (horizontal) et gain (vertical) |
| Maj + glisser | réglage fin |
| Molette sur un nœud | Q |
| Double-clic sur un nœud | couper / rétablir la bande |
| Double-clic dans le graphe | nouvelle bande Bell à cet endroit |
| Clic sur un nœud | sélectionner la bande (et fermer le menu ouvert) |
| Suppr ou Retour arrière | supprimer la bande sélectionnée |
| Échap | fermer le menu, sinon désélectionner |
| Potard : glisser verticalement | régler (Maj : réglage fin) |
| Potard : double-clic | valeur par défaut |
| Potard : Alt+clic | saisir une valeur (`1.2k`, `-3 dB`, `0.7`…) |

## Formats et téléchargements

Les binaires sont attachés à chaque [release](https://github.com/kotoba-audio/Katachi/releases) :

| Système | Archives |
| --- | --- |
| Windows x64 | `Katachi-VST3-Windows-x64.zip`, `Katachi-Standalone-Windows-x64.zip` |
| macOS (Apple Silicon et Intel) | `Katachi-VST3-macOS-Universal.zip`, `Katachi-AU-macOS-Universal.zip`, `Katachi-Standalone-macOS-Universal.zip` |
| Linux x64 | `Katachi-VST3-Linux-x64.zip`, `Katachi-Standalone-Linux-x64.zip` |

Le Kotoba Launcher installe et met à jour le VST3 automatiquement.

## Compiler

Il faut CMake 3.25 ou plus récent et un compilateur C++20. JUCE 8.0.15 et Catch2 sont téléchargés
automatiquement (`FetchContent`).

L'interface vient du [design system Kotoba Audio](https://github.com/kotoba-audio/DesignSystem) (module
JUCE `kotoba_ui` et ses polices) : CMake utilise le dossier voisin `../DesignSystem` s'il existe, sinon
il le télécharge. Un autre emplacement se donne avec `-DKOTOBA_DESIGN_SYSTEM_DIR=/chemin/vers/DesignSystem`.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Les binaires sont dans `build/Katachi_artefacts/Release/` (`VST3/`, `AU/`, `Standalone/`).

- **Linux** : installer d'abord les dépendances de JUCE.
  ```bash
  sudo apt install ninja-build libasound2-dev libjack-jackd2-dev libfreetype-dev libfontconfig1-dev \
    libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev \
    libxrender-dev libgtk-3-dev libglu1-mesa-dev mesa-common-dev
  ```
- **macOS** : binaire universel avec `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"`.
- **Windows** : Visual Studio 2022 (ou Ninja depuis une invite « x64 Native Tools »).

Options CMake :

- `KATACHI_BUILD_TESTS` (ON) : tests unitaires et outil de capture ;
- `KATACHI_WERROR` (OFF) : avertissements traités comme des erreurs (activé en CI).

### Tests et validation

- `KatachiTests` (Catch2) vérifie :
  - la réponse de chaque forme dans chaque mode, comparée aux valeurs analytiques (tolérance 0.1 dB) ;
  - la somme des bandes ;
  - la sauvegarde et la restauration de l'état, A/B compris ;
  - la latence déclarée en Linear Phase et l'arrivée de l'impulsion à cet instant ;
  - l'analyseur et l'édition des bandes.
- [pluginval](https://github.com/Tracktion/pluginval) au niveau 10 :
  ```bash
  pluginval --strictness-level 10 --validate-in-process --validate build/Katachi_artefacts/Release/VST3/Katachi.vst3
  ```
- `KatachiSnapshot docs/screenshot.png` génère la capture ci-dessus sans ouvrir de fenêtre.

La CI GitHub Actions (`.github/workflows/build.yml`) compile, teste et passe pluginval (et auval sur
macOS) sur les trois systèmes. Pousser un tag `vX.Y.Z` lance `.github/workflows/release.yml`, qui publie
la release avec toutes les archives.

## Structure

```
Source/
├─ PluginProcessor, PluginEditor
├─ dsp/    FilterMath (source de vérité), BandProcessor, LinearPhaseEngine, Analyzer
├─ ui/     ResponseGraph, EqPanel, BandPanel, Knob, Dropdown, TopBar, BottomBar, Controls, Theme
└─ state/  Parameters, ABSlots, Presets
tests/     tests unitaires et outil de capture
docs/      DECISIONS.md, ARCHITECTURE.md
```

Le fonctionnement interne (threads, échange sans verrou, format de l'état) est décrit dans
[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), et les choix de conception dans
[docs/DECISIONS.md](docs/DECISIONS.md).

## Licences

- Katachi : [MIT](LICENSE), © 2026 Kotoba Audio.
- [JUCE](https://juce.com) 8, utilisé selon les conditions de sa licence (AGPLv3 ou licence commerciale).
- Polices de l'interface (Unageo, JetBrains Mono, Kotoba Kana), fournies par le design system Kotoba Audio :
  SIL Open Font License 1.1 (licences dans le dossier `fonts/` du design system).
- Filtres d'après Andrew Simper, *Linear Trapezoidal Integrated SVF* (Cytomic), et Martin Vicanek,
  *Matched Second Order Digital Filters* (2016).
