# NEXUS OS 0.7 · Mission Control

Sur T-Embed CC1101 Plus, choisir le paysage 320 × 170 puis **NEXUS → MISSION CONTROL / V0.7**. Tourner la molette pour régler l’expérience, cliquer pour figer ou reprendre, utiliser Retour pour quitter. Sur le globe, le clic ouvre le détail de la source.

![Sept vues de Mission Control et le tesseract de Prime Lab](docs/nexus/mission.gif)

Rendu logiciel avec valeurs d’exemple et cadence indicative. La dernière vue vient de [Prime Lab](NEXUS_V06.md), toujours accessible séparément.

## À essayer sur une seule carte

- **Reactor Core** relie la rotation du tore à la fréquence du processeur en MHz. La mémoire libre et la batterie sont relevées toutes les deux secondes. L’intensité des LED suit la batterie.
- **Wave Lab** superpose deux ondes. Faire varier le mode et repérer les points immobiles. Dans **Doppler**, changer la vitesse de la source et observer le resserrement des fronts d’onde. **Chladni** montre les lignes de vibration nulle d’une plaque idéale. **Orbit Lab** permet d’aplatir l’ellipse et de voir l’accélération près du foyer. Ces quatre expériences sont des simulations.
- **Signal Lab** trace les 160 dernières mesures RSSI approximatives sur la fréquence configurée du CC1101 SPI. Régler la période de 50 à 200 ms. Comparer les niveaux sur son propre banc radio. Cette vue reste en réception et ne décode aucun message. Elle ne localise personne.

## Avec le pont Wi-Fi

Suivre le [guide du pont Mac 0.7](tools/nexus_mac/README.md) et renouveler le jumelage. Earth et les commandes locales fonctionnent sans clé OpenAI.

- **Earth Intelligence** affiche sur le globe la position datée de l’ISS, le dernier séisme USGS de magnitude 4,5 ou plus sur 24 h, la météo ou la qualité de l’air de la ville choisie. Rouvrir la vue pour demander une mise à jour. Consulter séparément les indices NOAA Kp et F10.7 et jusqu’à cinq passages d’astéroïdes à moins de 0,05 UA sur sept jours. Les dates de passage utilisent le temps dynamique barycentrique.
- **Command Center** donne la charge CPU et la mémoire du Mac. Après autorisation sur le Mac et confirmation sur la carte, basculer la lecture de Musique, couper ou rétablir le son ou ajouter une note.
- **AI Scientist** affiche les métriques du système ou le pic fréquentiel d’une capture locale de 512 échantillons à 16 kHz. Une question payante peut ensuite transmettre ces valeurs à OpenAI après confirmation. Le son reste local.

Données fournies par [Where the ISS at?](https://wheretheiss.at/), [USGS](https://earthquake.usgs.gov/), [NOAA SWPC](https://www.swpc.noaa.gov/), [NASA/JPL](https://ssd-api.jpl.nasa.gov/doc/cad.html), [Open-Meteo](https://open-meteo.com/) et [CAMS](https://atmosphere.copernicus.eu/). Continents échantillonnés depuis [Natural Earth 1:110m](https://www.naturalearthdata.com/), domaine public.

## Avec plusieurs cartes et des modules nRF24 SPI compatibles

1. Sur Mac, lancer `Creer-groupe.command`. Copier la même clé privée binaire de 32 octets à la racine de chaque microSD sous le nom `nexus_pods.key`. Ne jamais la publier.
2. Ouvrir **Pods + Swarm** sur chaque carte. Choisir un maître et attribuer un numéro distinct de 1 à 4 aux autres cartes. Vérifier la configuration SPI et la présence du nRF24 sur chacune.
3. Tourner la molette du maître pour choisir Pulse, Cascade, Aurore ou Braise. Le maître montre les réponses des cartes et leur batterie si disponible. Après 1,6 seconde sans réponse, un Pod cesse d’afficher la scène.
4. Le mode **Swarm audio** demande l’activation du micro et partage uniquement un niveau de luminosité issu du son.

Le réseau en étoile échange des trames fixes authentifiées par HMAC-SHA256 tronqué à 96 bits, sans chiffrement. Chaque détenteur de la clé peut jouer chaque rôle. La synchronisation est approximative. Le protocole ne relaie pas de messages entre Pods et ne transporte aucun texte libre.

## Vérifications

Depuis la racine du dépôt, sur ordinateur avec g++, Python 3 et OpenSSL disponibles.

```sh
g++ -std=c++17 -Wall -Wextra -Werror -O2 -fsanitize=undefined,address tests/nexus_mission_test.cpp -o /tmp/nexus_mission_test
/tmp/nexus_mission_test
python3 -B tests/nexus_bridge_test.py -v
```

Le banc logiciel vérifie les sept vues, 1 000 résolutions de l’équation de Kepler, la projection du globe et le tampon RSSI. Les tests HTTPS locaux couvrent le certificat, les autorisations, les limites, le cache et des commandes simulées. Les sept sources publiques ont aussi été interrogées depuis Linux. Aucun appel OpenAI réel. Sur matériel, vérifier la sortie de veille, le retour après fermeture de chaque mode, la libération du micro et des radios, les droits macOS, le dialogue TLS et la coupure de la liaison entre Pods.

## Firmware vérifié

[Compilation GitHub Actions](https://github.com/nathanmontmessin2511-svg/Bruce-Nexus/actions/runs/49193923889) au commit `b13cd2a` sur `nexus-v0.7` pour `lilygo-t-embed-cc1101`. [Archive du firmware](https://github.com/nathanmontmessin2511-svg/Bruce-Nexus/actions/runs/49193923889/artifacts/16709827066) disponible jusqu’au 15 décembre 2026 à 01 h 55 UTC. Les commits suivants du pont, des tests, de la démo, de l’extracteur et de la documentation ne changent pas le firmware.

Le ZIP, la table de partitions, la cible ESP32-S3, le SHA-256 interne et l’extraction de l’application ont été contrôlés. L’application occupe 4 607 776 octets et laisse 45 280 octets dans la partition factory. RAM statique de 130 080 octets sur 327 680.

- SHA-256 du binaire fusionné de 4 673 312 octets — `801d864c50f4f0318f958eb7b7d05152d13ccd348abcc6df8ca215b8e9357216`
- SHA-256 de l’application seule — `5460e900699ee34b739ee0029b3d05b6c259b5c015bae27c2188455ec8b0470d`

**Sauvegarder avant toute mise à jour.** Écrire le fichier fusionné en entier peut effacer la NVS et le PIN. Pour une carte qui possède déjà la même table factory, utiliser [Extraire.command et extract_app.py](tools/nexus_mac) ensemble sur le Mac. Sélectionner le ZIP GitHub. L’extracteur écrit un fichier séparé à côté de l’archive et ne touche pas à la carte. Seule l’application extraite est destinée à l’adresse `0x10000`, jamais à zéro. Éviter tout effacement intégral. En cas de doute sur la table installée, suspendre la mise à jour.
