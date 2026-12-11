Première version publique de **Katachi (形)**, l'égaliseur paramétrique de Kotoba Audio, en VST3, AU (macOS) et application autonome.

![Interface de Katachi](https://github.com/kotoba-audio/Katachi/raw/main/docs/screenshot.png)

## Ce que fait Katachi

Jusqu'à **8 bandes** : Bell, Low Shelf, High Shelf, Low Cut, High Cut et Notch. Fréquence de 20 Hz à 20 kHz, gain ±30 dB, Q de 0.1 à 10, pentes de 12, 24 ou 48 dB/oct pour les cuts.

Trois modes de phase :

- **Zero Latency** : filtres à variables d'état (TPT), réglages sans clic.
- **Natural Phase** : biquads « matched » (Vicanek), sans tassement de la courbe près de Nyquist, latence nulle.
- **Linear Phase** : FIR à phase linéaire (latence déclarée à l'hôte, environ 85 ms).

## Points forts

- **Courbe fidèle** : ce qui est dessiné est calculé avec les mêmes coefficients que le traitement audio.
- **Analyseur** FFT 4096 points, avant ou après l'égaliseur.
- **Comparaison A/B** avec copie d'un slot vers l'autre, et 9 presets d'usine.
- **Interface monochrome**, redimensionnable de 75 % à 200 %.
- **Gestes rapides** :
  - glisser un nœud (fréquence et gain), Maj pour un réglage fin ;
  - molette sur un nœud pour le Q ;
  - double-clic sur le graphe pour ajouter une bande, sur un nœud pour la couper ;
  - Suppr pour effacer la bande sélectionnée ;
  - potards : double-clic pour la valeur par défaut, Alt+clic pour saisir une valeur.

## Installation

| Fichier | Contenu |
| --- | --- |
| `Katachi-VST3-Windows-x64.zip` | `Katachi.vst3`, à copier dans `C:\Program Files\Common Files\VST3` |
| `Katachi-VST3-macOS-Universal.zip` | `Katachi.vst3`, à copier dans `~/Library/Audio/Plug-Ins/VST3` |
| `Katachi-AU-macOS-Universal.zip` | `Katachi.component`, à copier dans `~/Library/Audio/Plug-Ins/Components` |
| `Katachi-VST3-Linux-x64.zip` | `Katachi.vst3`, à copier dans `~/.vst3` |
| `Katachi-Standalone-*.zip` | l'application autonome |

Le **Kotoba Launcher** installe et met à jour le VST3 automatiquement.

## À savoir

- Les binaires macOS ne sont pas notarisés : au premier lancement, clic droit puis *Ouvrir*, ou `xattr -dr com.apple.quarantine` sur le bundle.
- En Linear Phase, la latence vaut 4 096 échantillons à 44,1 et 48 kHz, et double à chaque doublement de la fréquence d'échantillonnage.

## Compiler soi-même

Voir la section *Compiler* du [README](https://github.com/kotoba-audio/Katachi#compiler) (CMake et JUCE 8, sous Windows, macOS ou Linux).

## Licences et crédits

- Katachi : licence MIT.
- Construit avec [JUCE](https://juce.com).
- Polices Inter et JetBrains Mono : SIL Open Font License 1.1.
- Filtres d'après Andrew Simper (Cytomic) et Martin Vicanek.
