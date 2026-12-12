# Décisions

Choix faits pendant le développement de Katachi, quand le cahier des charges laissait une marge
d'interprétation. Chaque entrée dit ce qui a été décidé et pourquoi.

## Publication et alignement sur la gamme

- **Format des assets.** Les releases récentes de la gamme (Hansoku, Nami, Koe build 11) publient
  `<Nom>-VST3-Windows-x64.zip`, `<Nom>-VST3-macOS-Universal.zip` et `<Nom>-VST3-Linux-x64.zip`, chacun
  contenant uniquement le bundle `.vst3`. Katachi reprend ces trois noms à l'identique ; c'est ce que
  le Kotoba Launcher installe.
- **Formats supplémentaires.** L'AU et les applications Standalone sont publiés dans des archives à part :
  `Katachi-AU-macOS-Universal.zip` et `Katachi-Standalone-<OS>.zip`. Le launcher écarte tout asset dont le
  nom contient `au`, `standalone` ou `app` sans `vst3`, donc ces archives ne peuvent jamais être
  installées à la place du VST3.
- **Tag et titre.** Les autres dépôts publient à chaque push sur `main` (`v0.1.0-build.N`). La mission
  demande au contraire une release déclenchée par un tag, publiée seulement après une CI verte. Katachi
  utilise donc `v1.0.0`, le format de la première release de Koe. Le titre suit le format de la gamme,
  `Katachi 1.0.0`. Le workflow vérifie que le tag correspond à la version de `project()` dans
  `CMakeLists.txt`.
- **Notes de release.** Elles reprennent la structure de la première release publique de Koe :
  présentation, capture, fonctions, installation, points à savoir, compilation et licences. Les notes
  générées par GitHub (« Full Changelog ») sont ajoutées à la suite, comme dans les releases de build.
- **Publication atomique.** La release est créée en brouillon, les 7 assets sont envoyés puis comptés, et
  elle n'est rendue publique qu'ensuite. Le launcher ne voit donc jamais une release incomplète.
  `gh release create` remplace `softprops/action-gh-release`, qui crée la release avant d'envoyer les
  fichiers.
- **Pas de topic GitHub.** Le launcher n'affiche que les dépôts portant un topic `vst3`, `plugin`, etc.,
  et ne bascule sur « tous les dépôts avec une release » que si aucun dépôt n'en porte. Aucun dépôt de la
  gamme n'a de topic : en ajouter un à Katachi ferait disparaître tous les autres plugins.
- **Même JUCE que la gamme** (8.0.15, via `FetchContent`) et C++20, comme Hansoku et Nami (le minimum
  demandé était C++17).
- **Workflows.** `build.yml` (CI) et `release.yml` reprennent la structure des workflows de Hansoku et
  Nami : environnement MSVC chargé à la main, Ninja, cache `.deps`. pluginval y passe au niveau 10
  au lieu de 5, et auval s'ajoute sur macOS.

## Paramètres

- **8 emplacements fixes.** Chaque bande `bN_*` existe toujours. Un paramètre booléen `bN_used`
  indique si la bande est présente : c'est le nœud visible et le compteur « N / 8 bands ».
  « Delete band » le passe à `false`. Tout reste automatable et l'état reste simple.
- **`enabled`** est l'interrupteur de la bande (bouton power, double-clic sur le nœud, Bypass du menu ⋯).
- **Q par défaut du notch :** 1.0, comme le bell (le cahier des charges ne le précisait pas). Quand on
  change de forme, un Q resté à la valeur par défaut de l'ancienne forme prend celle de la nouvelle
  (0.71 ↔ 1.0). Un Q réglé à la main est conservé.
- **Pentes des cuts.** Pour n = pente / 12 sections, chaque section reçoit le Q de Butterworth d'ordre 2n
  multiplié par (Q / 0.7071)^(1/n). Q = 0.7071 donne un Butterworth exact. Avec une seule section
  (12 dB/oct), le Q est exactement celui de la bande.
- **Fréquences par défaut** des emplacements : 50, 120, 300, 750, 1 800, 4 000, 8 000 et 15 000 Hz.
- **Plage d'affichage** ±12 dB et **analyseur** Post par défaut.
- **A/B** couvre l'égalisation elle-même : les 8 bandes et le gain de sortie. Le mode de phase,
  l'analyseur et la plage d'affichage sont des réglages globaux et ne basculent pas avec A/B. Basculer la
  phase changerait la latence à chaque comparaison. Un slot jamais visité démarre comme copie de l'autre.
- **Restauration d'état.** Après `replaceState`, chaque paramètre est forcé à sa valeur exacte.
  pluginval (niveau 10) a montré qu'un booléen ou un choix laissé sur une valeur brute non arrondie
  (0.47) n'était pas restauré : l'adaptateur de l'APVTS compare des valeurs arrondies. Un test de
  régression couvre ce cas.
- **Programmes hôte.** Les 9 presets d'usine sont exposés comme programmes. Les presets utilisateur sont
  des fichiers XML `.katachi` (un instantané de slot A/B) rangés dans
  `Documents/Kotoba Audio/Katachi/Presets`.
- **Reset (barre du haut)** remet les bandes et le gain de sortie à zéro, et conserve le mode de phase,
  l'analyseur et la plage d'affichage. **Reset band** remet le gain à 0, le Q par défaut, la pente à
  12 dB/oct et allume la bande, en conservant sa forme et sa fréquence. **Duplicate band** crée la copie
  un tiers d'octave plus haut, pour qu'elle reste visible.

## DSP

- **Zero Latency.** SVF TPT de Simper avec les coefficients de mixage m0/m1/m2 de chaque forme. Fréquence
  et Q sont lissés de façon multiplicative, le gain de façon linéaire, sur 20 ms. Pendant un lissage, les
  coefficients sont recalculés tous les 16 échantillons, ce qui reste stable avec ces filtres.
- **Natural Phase.** Pôles par invariance impulsionnelle (Vicanek). Le numérateur est obtenu sous la
  forme générale de Vicanek : la magnitude est égale à celle du prototype analogique au continu, à la
  fréquence centrale et à Nyquist, avec les zéros choisis à phase minimale. La même routine sert aux six
  formes. Les pôles qui dépasseraient Nyquist (shelf aigu avec beaucoup de gain) sont limités à 0,98 π
  pour ne pas se replier dans la bande.
  *Précision mesurée par les tests.* L'écart au prototype analogique est sous 0,1 dB aux points
  d'accord, et dans les bandes passante et de transition tant que fc ≤ fs/16 et f ≤ fs/4. Il reste sous
  1 dB partout jusqu'à 0,45 fs, là où le SVF bilinéaire s'écarte de plusieurs dB. Les bandes atténuées
  profondes des passe-bas (sous −20 dB) peuvent s'écarter d'environ 1 dB, une limite propre à une section
  du second ordre.
- **Changements de structure sans clic.** Un changement de forme ou de pente, ou une bande allumée ou
  éteinte, fait d'abord fondre la bande vers son signal d'entrée en 20 ms. La structure change ensuite,
  l'état est remis à zéro, puis la bande revient. Ce mécanisme s'applique à toutes les formes, cuts et
  notch compris.
- **Changement de mode de phase.** L'ancien moteur fond vers le silence sur un bloc, puis le nouveau
  repart en 10 ms. La latence déclarée change à ce moment-là, par `setLatencySamples` appelé depuis le
  thread audio, une pratique courante avec JUCE.
- **Linear Phase.**
  - Taille N = 8 192 à 44,1 et 48 kHz, doublée à 88,2 et 96 kHz, puis encore à 176,4 et 192 kHz.
    La latence est exactement N/2 : 4 096, 8 192 ou 16 384 échantillons, soit environ 85 ms.
  - Le FIR fait N − 2B + 1 coefficients, il est centré sur N/2 − B, et la convolution partitionnée de
    blocs B = N/32 ajoute B échantillons de latence.
  - Magnitude cible : produit des magnitudes analogiques des bandes audibles, échantillonné sur une
    grille quatre fois plus fine que N, ramené au domaine temporel à phase nulle puis fenêtré par une
    Blackman (lobes secondaires vers −58 dB).
  - La convolution est maison plutôt que `juce::dsp::Convolution`. Elle donne une latence exacte et
    connue à l'avance (testée), une transition contrôlée vers chaque nouveau filtre et un échange sans
    verrou. Le fondu dure une partition (B échantillons).
  - Les filtres très étroits dans le grave sont adoucis par la longueur finie du FIR : la résolution
    vaut quelques dizaines de Hz à 48 kHz. C'est inhérent à la phase linéaire à latence raisonnable.
  - Le gain de sortie est appliqué après le FIR, avec son propre lissage.
- **Bypass hôte.** JUCE fournit le paramètre de bypass. En Linear Phase, `processBlockBypassed`
  retarde le signal de la latence déclarée, pour que le bypass reste aligné dans le temps. La ligne à
  retard est alimentée en continu pendant le traitement.

## Analyseur

- Les échantillons passent par la FIFO en somme mono, mais seulement quand l'éditeur est affiché et que
  l'analyseur n'est pas sur Off.
- Le spectre est affiché de −84 à +6 dBFS, incliné de +3 dB/oct autour de 1 kHz pour qu'un bruit rose
  apparaisse plat. Le lissage temporel est asymétrique sur les trames (montée rapide, descente lente),
  puis adouci à chaque image, car les trames arrivent environ 23 fois par seconde avec 50 % de
  recouvrement à 48 kHz.
- **Lecture bornée.** Chaque mise à jour de l'interface ne lit que ce que la FIFO contient à cet
  instant, au plus 4 trames (16 384 échantillons). Le surplus, trop ancien pour l'affichage, est jeté.
  Sans cette borne, un hôte qui traite plus vite que le temps réel (rendu hors ligne, pluginval)
  remplit la FIFO plus vite que les FFT ne la vident, et le thread de l'interface reste bloqué. Ce
  blocage a fait échouer pluginval (« Open editor whilst processing ») sous Windows.
- Dans une colonne de pixels couvrant plusieurs bins, on garde le plus fort. Dans le grave, où un bin
  couvre plusieurs colonnes, on interpole.

## Interface

- **Design system Kotoba Audio.** Tout le dessin passe par le module JUCE `kotoba_ui` : `kotoba::LookAndFeel`,
  couleurs sémantiques (`paletteFor`), échelle typographique (Unageo pour les mots, en capitales pour les
  titres, libellés et boutons ; JetBrains Mono pour chaque valeur), `PluginHeader`, `Panel`, `Segmented`,
  `Knob` et les fonctions `display::*` du graphe. Aucune couleur ni police propre au plugin. Les modules
  sont numérotés dans l'ordre du signal : 01 EQ, 02 PHASE, 03 OUTPUT. L'analyseur et la plage d'affichage
  sont dans l'en-tête du module EQ, parce qu'ils ne règlent que son graphe.
- **Potentiomètres.** L'affichage est celui du design system (`kotoba::Knob`, ou un `juce::Slider` dessiné
  par `kotoba::LookAndFeel` pour la sortie), mais les gestes restent ceux de Katachi (Maj pour le réglage
  fin, Alt+clic pour saisir une valeur, double-clic pour la valeur par défaut, qui dépend de la forme
  pour le Q) : le composant de Katachi reçoit la souris, la partie du design system ne fait qu'afficher.
- **Menus dessinés dans l'éditeur** plutôt que `PopupMenu` (fenêtres séparées). Ils suivent la mise à
  l'échelle de l'éditeur. Un clic ailleurs, sur un nœud par exemple, ferme le menu et atteint quand même
  sa cible : le nœud est sélectionné et le menu fermé en un seul clic. Les menus du panneau s'ouvrent
  vers le haut ; celui des presets, dans la barre du haut, s'ouvre vers le bas.
- **Mise à l'échelle.** Toute l'interface est disposée en pixels logiques de 1 200 × 720, sous une
  transformation affine. Le ratio est fixe, de 75 % à 200 %, et l'échelle est mémorisée dans l'état.
- **Nœuds sans gain** (cuts, notch) : ils sont posés sur la ligne 0 dB et le déplacement vertical ne
  fait rien.
- **Autres interactions.** Un clic dans une zone vide désélectionne et ferme le panneau. Échap ferme le
  menu ouvert, sinon désélectionne. Retour arrière supprime la bande sélectionnée, comme Suppr.
- **Rafraîchissement.** `VBlankAttachment` appelle la mise à jour à chaque image. Seul le graphe est
  redessiné, et seulement si quelque chose a changé : paramètres, sélection, ou spectre si l'analyseur
  est actif. Les courbes ne sont recalculées que pour les bandes modifiées.
- **Libellés de l'interface en anglais** (FREQ, GAIN, Band, Low Cut…), comme le launcher et les autres
  plugins Kotoba Audio. Le menu « Forme » affiche l'icône et le nom de la forme active, par exemple « Bell ▾ ».
- **Icônes de forme** tracées à partir de `FilterMath` : chaque icône est la vraie courbe de sa forme.

## Qualité

- Tests en **Catch2 v3.16.1**. Les formules analytiques des tests sont réécrites à partir des
  définitions classiques (prototypes RBJ, Butterworth, pré-distorsion bilinéaire), indépendamment de
  `FilterMath.h`, pour que le test ne se valide pas lui-même.
- **Avertissements.** `-Wall -Wextra -Wshadow` sur les sources de Katachi, transformés en erreurs dans
  la CI (`KATACHI_WERROR`) pour GCC et Clang. Le code des modules JUCE garde ses propres réglages.
  MSVC compile en `/W4` sans `/WX`.
- **pluginval** est lancé au niveau 10 dans le processus, tests d'interface compris (xvfb sous Linux).
- **Compilation locale sous Linux sans droits root.** Les en-têtes ALSA ont été extraits du paquet
  `alsa-lib-devel` dans un dossier temporaire. Ce n'est pas dans le dépôt : la CI installe
  `libasound2-dev` normalement.
