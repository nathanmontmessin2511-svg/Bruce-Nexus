# NEXUS OS 0.6 · Prime Lab

Ouvrir **NEXUS → PRIME LAB / V0.6** sur le T-Embed CC1101 en paysage 320 × 170. Tourner la molette pour choisir une expérience, cliquer pour l’ouvrir. Le bouton retour revient au sélecteur. Un deuxième retour quitte le labo et rend l’anneau à l’animation habituelle.

![Six écrans du moteur Prime Lab, dont le spectre alimenté par un signal de test](docs/nexus/prime.gif)

Ces vues utilisent le code de dessin du firmware, une horloge de test et un écran logiciel. Elles montrent simultanément le sélecteur et les cinq modules. L’appareil en affiche un seul à la fois. La cadence et le son de cette animation sont synthétiques.

### Essai sur Mac sans installer le firmware

[Télécharger le fichier Prime-Lab.html](https://github.com/nathanmontmessin2511-svg/Bruce-Nexus/blob/nexus-v0.6/docs/nexus/Prime-Lab.html). Sur GitHub, utiliser **Download raw file** puis ouvrir le fichier dans le navigateur. Les touches 1 à 5 choisissent le module. Régler avec les flèches, la molette sur le dessin ou le curseur. La barre d’espace commande la pause ou le changement de site. Cette adaptation web fonctionne hors ligne avec un signal synthétique. Elle ne demande ni micro ni clé API.

## Cinq expériences

| Module | Manipulation | Réaction des huit LED |
| --- | --- | --- |
| Tesseract | Immobiliser la rotation avec un clic puis tourner la molette. Les 16 sommets et 32 arêtes sont projetés depuis quatre dimensions. | L’angle XZ détermine le nombre de LED vertes. |
| Chaos | Comparer ρ = 15 et ρ = 28. Une trajectoire peut converger vers un seul point puis former les deux lobes de Lorenz. Cliquer pour figer la courbe. | Le niveau violet représente la coordonnée z du modèle. |
| Fractale | Tourner jusqu’à ×4096. Cliquer pour changer de zone parmi trois sites de Mandelbrot. Chaque ligne est calculée sur la carte. | La jauge cyan indique le zoom. |
| Temps | Régler 0,800 c et comparer les temps supplémentaires accumulés. Pour dix secondes terrestres, six secondes passent à bord. Cliquer pour figer les deux compteurs. Quitter et revenir pour remettre les deux temps à zéro. | Le cycle orange suit la seconde simulée à bord. |
| Spectre | Confirmer l’activation du micro avec l’accord des personnes présentes. Jouer une note sur son propre instrument. Le temps défile vers la gauche. Tourner pour déplacer le curseur de fréquence. Cliquer pour arrêter les acquisitions et examiner la trace, puis cliquer de nouveau pour reprendre. | La barre rose suit l’amplitude relative de la fréquence dominante. |

Les quatre premiers modules sont des modèles mathématiques. Le cinquième effectue une mesure locale. Les priorités de verrouillage, de batterie et de notification passent devant les LED du labo. Le réglage d’extinction reste prioritaire.

## Mesures et limites

- Le spectre applique une fenêtre de Hann et une FFT de 512 points à 16 kHz. Les 128 bandes affichées vont de 31,25 à 4 000 Hz. Le pic est le maximum de ces bandes au-dessus du seuil interne. Il ne donne ni une note fondamentale certaine ni un niveau acoustique calibré. Les prélèvements sont intermittents. Les 100 dernières colonnes d’amplitude restent en RAM et sont effacées en quittant le module. Aucun son n’est écrit ni transmis.
- La fractale emploie la simple précision et au plus 80 itérations. Des détails fins peuvent manquer. Le temps relativiste intègre le facteur √(1 − v²/c²) et néglige la gravité. Le système de Lorenz utilise le point milieu avec un pas de 0,005. Son temps mathématique évolue par image.
- Le tampon graphique 16 bits demande environ 106 Kio et la structure de calcul environ 24 Kio pendant l’utilisation. Si l’allocation échoue, l’interface affiche une erreur. La cadence visée est de 25 images/s pour les modes animés. La cadence sur le matériel et le fonctionnement du micro restent à vérifier.
- Cible de compilation identique à la [V0.5](NEXUS_V05.md). Le PIN, les réglages, l’USB, la table de partitions et la configuration du pont ne sont pas modifiés par le code de Prime Lab. La V0.5 reste disponible sur sa branche.

## Compilation et précautions

[Compilation GitHub Actions réussie](https://github.com/nathanmontmessin2511-svg/Bruce-Nexus/actions/runs/49189397924) sur `nexus-v0.6` au commit `b03282b`. [Archive du firmware](https://github.com/nathanmontmessin2511-svg/Bruce-Nexus/actions/runs/49189397924/artifacts/16707412901) disponible jusqu’au 15 décembre 2026 à 01 h 13 UTC. La démo, la documentation et l’extracteur ajoutés ensuite ne modifient pas le firmware.

L’application occupe 4 584 768 octets et laisse 68 288 octets dans la partition factory. RAM statique de 130 112 octets sur 327 680. Après téléchargement, contrôle du ZIP, de la table de partitions, de l’identifiant ESP32-S3 et du SHA-256 interne réussi. Les tests sur ordinateur sont passés. La validation sur appareil physique reste à faire.

- SHA-256 du binaire fusionné de 4 650 304 octets — `0c65d12e0dbaac0408199080057a292482941fbe718452c47e83696a6e343c96`
- SHA-256 de l’application seule — `b0d44b64a79b8a5a8acc448c8b1b0f2de9bfb408978c286207ef4ec6629c8829`


**Attention à la NVS.** Le binaire fusionné du workflow contient une zone de remplissage à l’emplacement du PIN. Une écriture intégrale peut l’effacer. Sauvegarder les données avant toute mise à jour. Pour une carte qui utilise déjà exactement la même table factory, l’[extracteur](tools/nexus_mac/extract_app.py) vérifie le ZIP ou le binaire fusionné et écrit uniquement l’application dans un fichier séparé. Sur Mac, conserver `Extraire.command` et `extract_app.py` ensemble, puis lancer `Extraire.command`. Autre possibilité depuis ce dossier, exécuter `python3 extract_app.py chemin/vers/archive.zip`. Le script n’ouvre aucun port série et ne programme pas la carte. Le fichier application seule est destiné à la partition factory à 0x10000. Ne pas l’écrire à l’adresse zéro. En cas de doute sur la table installée, ne pas procéder au flash.

## Tests reproductibles depuis la racine du dépôt

```sh
g++ -std=c++17 -O2 tests/nexus_prime_test.cpp -o /tmp/nexus_prime_test
/tmp/nexus_prime_test
python3 tests/nexus_frames.py
g++ -std=c++17 -O2 tests/nexus_preview.cpp -o /tmp/nexus_preview
mkdir -p /tmp/nexus-frames
/tmp/nexus_preview /tmp/nexus-frames
```

Le test numérique couvre les limites de projection, la stabilité numérique de Lorenz sur la plage de ρ, la dilatation du temps, des points connus de Mandelbrot, le silence et sept sinusoïdes. Le banc RGB teste les priorités et la reprise de l’animation dans 60 scénarios avec 2 760 trames. Les fichiers PPM du dernier test proviennent d’un affichage logiciel avec la police du dépôt.

Sur la carte, vérifier en priorité la sortie de veille, la molette pendant le calcul, la désactivation complète des LED, le retour après alerte, le relâchement du micro et plusieurs ouvertures et fermetures successives du labo. Le contrôle de la compilation ne remplace pas ces essais.
