# NEXUS OS 0.5 · T-Embed CC1101

Branche `nexus-v0.5`, créée depuis `nexus-v0.4` au commit `c0f8e9c80ca2bccfec553b5e830c894020af8a26`. Les branches historiques restent disponibles. La révision V0.3 vérifiée est `dd7d8412a10e29b6d4abe95fb317a96d52c6738b`.

## État de la livraison

**Utiliser uniquement le [run 49187348364](https://github.com/nathanmontmessin2511-svg/Bruce-Nexus/actions/runs/49187348364) du commit `f3a0f6d`.** [Archive GitHub](https://github.com/nathanmontmessin2511-svg/Bruce-Nexus/actions/runs/49187348364/artifacts/16707182114) disponible jusqu’au 15 décembre 2026 à 00 h 56 UTC. Les commits suivants qui ajoutent le rapport et l’extracteur ne changent pas le firmware.

**Ne pas installer le premier artefact du run 49186223927.** Le workflow initial contrôlait uniquement la taille OTA et le premier binaire dépassait de 3 888 octets la limite factory. La compilation finale utilise `-Oz` et réduit les messages de débogage pour cette cible. Le contrôle dans build.py lit la table binaire réelle avant fusion et rejette un dépassement ou un changement de disposition inattendu.

- Application finale de 4 574 144 octets sur 4 653 056, avec 78 912 octets disponibles. RAM statique indiquée par PlatformIO de 130 104 octets sur 327 680. La mémoire libre pendant une requête TLS reste à mesurer.
- Binaire fusionné de 4 639 680 octets. Vérifications effectuées après téléchargement sur le ZIP, son empreinte GitHub, la table de partitions identique à celle générée depuis le CSV, la limite de taille et le SHA-256 interne de l’application.
- SHA-256 du binaire fusionné — `2837299818d422ded94ea213fb4ce7b3462556bfd8100e06340ae5b333c13d3b`.
- SHA-256 de l’application extraite — `135fe7da7a83605224841f348af73bb0d192a067af99bcde108016f1369238d8`.
- Avertissement de compilation dans la bibliothèque tierce ESP8266Audio concernant le décodeur AAC. Ce chemin n’a pas été validé. Le moniteur de niveau utilise des échantillons PCM.

### Préserver le PIN et la mémoire NVS

Le fichier fusionné contient le bootloader, la table et un remplissage 0xFF à l’emplacement NVS. L’écrire intégralement peut effacer le PIN. Pour une mise à jour depuis la V0.4 avec la même table confirmée, sauvegarder les données et privilégier l’application seule sans effacement intégral. Le [script extract_app.py](tools/nexus_mac/extract_app.py) accepte uniquement le binaire vérifié de cette livraison ou son ZIP. Depuis le dossier du script, exécuter `python3 extract_app.py chemin/vers/archive.zip`. Le script vérifie les empreintes et produit un fichier séparé à côté de l’archive. Il n’effectue aucune écriture sur la carte. L’adresse de l’application factory est **0x10000**. Ne jamais utiliser un fichier application seule à l’adresse zéro, ni le fichier fusionné à 0x10000. En cas de doute sur la disposition installée, ne pas procéder au flash.

Les essais sur ordinateur vérifient la logique de calcul et les échanges locaux. Aucun T-Embed physique, Mac personnel, compte API ou microphone réel n’a été utilisé. Le modèle exact de la carte Plus et les composants effectivement montés restent à vérifier sur l’appareil.

## Pourquoi le rouge pouvait rester

Dans la V0.4, la sortie du verrouillage et la fin d’une notification réinitialisaient la phase à zéro. En mode Color Cycle, une teinte HSV de zéro donne du rouge. Avec la vitesse 11, la valeur ne changeait ensuite qu’au mouvement de la molette. Une fois la trame bleue terminée, même une batterie pleine pouvait donc laisser un anneau rouge fixe. Certaines animations attendaient aussi un mouvement avant leur première trame. Le menu de prévisualisation passait 12 au lieu de 11 pour cette vitesse. Une autre source de risque était la suppression de la tâche de rendu pendant que le menu ou les réglages pouvaient écrire les pixels ou appeler FastLED directement. L’interruption de la molette appelle le pilote de rotation. La publication du sens de rotation pour les LED se fait ensuite dans la tâche d’entrée.

La V0.5 conserve une tâche de rendu, avec un seul appel à FastLED.show par trame. Les menus publient un profil sous section critique courte. Le rendu et les accès matériels se font hors de cette section. Le sens de rotation est lu et remis à zéro en une opération atomique. Le tampon normal reste séparé des notifications. Le cycle démarre à 210° dans les deux sens et les effets synchronisés dessinent une première trame à l’arrêt. Le choix explicite d’une couleur rouge reste possible. La sélection d’un thème Bruce peut modifier les valeurs du profil comme auparavant.

| Priorité décroissante | Comportement |
| --- | --- |
| Désactivé | Interrupteur RGB coupé, luminosité nulle ou noir fixe. Les notifications restent éteintes. |
| Verrouillage | Rouge fixe. Une erreur de PIN produit un clignotement pendant le délai de reprise. |
| Validation | Bleu pendant 1 000 ms, à la précision d’une trame de 50 ms et de l’ordonnanceur. |
| Alerte sonore | Rouge rapide pendant 2,5 s au maximum par événement. Une nouvelle alerte est possible après 3 s. |
| Batterie | Pulsation orange sous le seuil choisi, lecture toutes les 5 s. Une valeur indisponible ne déclenche pas l’alerte. |
| IA | Mouvement pendant l’attente, pulsation commune pendant 2 s à la réception. Le mode bleu conserve des mouvements distincts. |
| Normal | Reprise de l’animation sauvegardée. La prévisualisation des réglages masque les alertes son, batterie et IA. |

Le format NVS du PIN, son sel et sa vérification restent inchangés. La saisie masque les chiffres validés. Sur la cible T-Embed, les touches attendent le relâchement. Retour à la première case recommence la saisie sans compter une erreur. La protection de démarrage héritée ne chiffre ni la carte SD ni la flash. Comme en V0.4, si NVS est indisponible, le démarrage affiche un avertissement et le verrouillage est inactif.

## Modules et limites

| Module | Ce que permet cette version | État |
| --- | --- | --- |
| RGB Studio et PIN | Réglage général accessible sur cette cible, animations, retour après alerte, saisie à quatre cases | Rendu testé sur ordinateur. Boutons, NVS et couleurs physiques à vérifier |
| Living OS et actions rapides | Heure, énergie, adresse locale, état de configuration IA, vue mémoire et CPU à la molette, clic pour les actions | Implémenté, écran à tester. Heure dépendante de la synchronisation |
| Self Diagnostic, Energy Core, Hardware Doctor | Motif du redémarrage, mémoire, taille flash et SD, réseau, tension et capacité selon la jauge BQ27220, autonomie si estimation disponible | Partiel. Aucun test électrique ni estimation indépendante |
| Pocket Lab, physique et astronomie | Dix calculs hors ligne, dont période, longueur d’onde, énergie cinétique, puissance continue et temps de trajet de la lumière | Calculs testés sur ordinateur |
| Knowledge Core et Planetary Intelligence | Fiches existantes et phase lunaire moyenne | Partiel. Ni éphémérides précises ni données solaires ou satellites en direct |
| Experiment, Telemetry et Time Archive | Ajout dans `/nexus_telemetry.csv` sur microSD. Jusqu’à 120 lignes espacées de 5 s. Temps depuis démarrage, batterie, tas libre, PSRAM libre, connexion Wi-Fi. Retour pour terminer | Écriture à vérifier sur carte. Temps relatif, pas de journal permanent des erreurs |
| Acoustic Vision, Reality Scanner et Sound Warning | Activation explicite du micro, RMS relatif et 16 fréquences de 250 à 4 000 Hz par pas de 250 Hz, indicateur visible et seuil réglable | Calcul testé. Échantillonnage intermittent, sans enregistrement ni envoi. Pas de SPL calibré ni de reconnaissance d’événements |
| IA et traduction | Style de session, questions en français, langue cible, attente avec compteur, retour pour annuler localement, trois dernières réponses en RAM, défilement | [Pont Mac externe](tools/nexus_mac/README.md) requis. Aucune garantie d’annulation d’une requête déjà transmise. Pas de voix ni de mot d’activation |
| Assistant local, commandes, jumeau numérique | Cinq actions manuelles autorisées pour état, LED et luminosité. L’IA distante ne les lance pas et ne reçoit aucune télémétrie automatiquement | Partiel. Aucun terminal arbitraire |
| Protocol Engine et Function Creator | Jusqu’à six étapes locales enregistrées et lancées manuellement | Existant, sans déclencheur conditionnel autonome |
| Wi-Fi | Option de démarrage après le PIN, tâche existante sur réseaux enregistrés, contrôle du mode station et reconnexion native sur pertes admissibles. Lecture de l’adresse active dans Living OS | À tester sur plusieurs points d’accès. Pas de gestionnaire universel de concurrence radio, ni de garantie après disparition prolongée du réseau |
| Phone, Computer et Nexus Link | L’interface indique leur indisponibilité. Le pont texte est distinct | Compagnons et appairage externe non implémentés |
| Update Center | Information sur l’absence de prise en charge | OTA désactivée. Aucun changement de partition ou de protection |
| Autres extensions | Prédiction, fusion de capteurs, gestionnaire d’extensions, notes SD, journal complet, scénarios autonomes et tableau de missions | Non implémentés |

## Matériel, récupération et compilation

La cible du dépôt déclare un ESP32-S3, 16 Mio de flash, 8 Mio de PSRAM OPI, un ST7789 de 170 × 320 pixels, huit WS2812B au format GRB, un encodeur, un micro PDM, une sortie audio, le PMIC BQ25896 et la jauge BQ27220. La capacité de la carte microSD est lue à l’exécution. La configuration USB CDC, les pilotes de stockage, le bootloader et `custom_16Mb.csv` sont inchangés. L’unique application factory a une taille de 0x470000 octets, sans paire ota_0/ota_1 ni otadata. Une OTA avec retour arrière imposerait une migration distincte.

Pour reproduire la compilation, choisir [Manual Build](https://github.com/nathanmontmessin2511-svg/Bruce-Nexus/actions/workflows/manual_build_sel_env.yml), puis **Run workflow**. Régler **Use workflow from** et **Branch to build from** sur `nexus-v0.5`. Sélectionner **lilygo-t-embed-cc1101**. Le workflow conserve son artefact un jour. Une compilation locale requiert les sous-modules Git récursifs et `pio run -e lilygo-t-embed-cc1101`.

## Vérifications reproductibles

Ces commandes s’exécutent depuis la racine du dépôt sous Linux avec Python 3, OpenSSL et g++.

```sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic tests/nexus_host.cpp -o /tmp/nexus_host
/tmp/nexus_host
python3 tests/nexus_frames.py
python3 -B tests/nexus_bridge_test.py -v
```

- Les 128 combinaisons de priorités, le passage de millis() par zéro, les calculs, les entrées invalides, le silence et une sinusoïde de 1 kHz sont couverts.
- Le banc de rendu exécute la boucle C++ avec une horloge et une sortie de pixels simulées. Il couvre 60 scénarios, soit 2 760 trames, avec la molette immobile. Il ne reproduit ni la charge FreeRTOS ni le transport RMT.
- Les cinq tests Python vérifient notamment le refus d’un certificat non approuvé, le jeton, les tailles UTF-8, les quotas, le format Responses avec une réponse de test et les changements de route simulés.

## Essais restant sur l’appareil

1. Sauvegarder les données et conserver la V0.4. Vérifier la détection USB CDC et le stockage USB sur le Mac avant et après mise à jour. Éviter tout effacement intégral pour préserver NVS.
2. Choisir Color Cycle synchronisé à la molette, puis redémarrer. Faire une erreur de PIN, valider le bon PIN et laisser la molette immobile 30 s. Vérifier la seconde bleue puis le cycle sans rouge résiduel. Refaire le test avec chaque effet, la luminosité nulle, le bouton maintenu et le thème habituel.
3. Vérifier le retour après alertes, la batterie sous le seuil, les notifications simultanées et plusieurs passages dans les menus de prévisualisation. Contrôler les valeurs de jauge et les dimensions de l’affichage.
4. Tester le Wi-Fi au démarrage puis après perte du réseau et renouvellement DHCP. Comparer les empreintes du pont, essayer une mauvaise autorité, vérifier le refus puis utiliser le bon appairage. Tester le changement d’IP, l’annulation et les quotas. Une question envoyée à OpenAI peut être facturée.
5. Avec le consentement des personnes présentes, activer le micro, vérifier les barres et l’arrêt à la sortie, puis la disponibilité de l’audio. Vérifier le CSV après un arrêt anticipé et une session complète. Ne pas monter simultanément la carte en stockage USB.
