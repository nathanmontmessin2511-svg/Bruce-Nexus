# NEXUS OS 0.8 · PRIME AI

Pour LILYGO T-Embed CC1101 Plus en paysage 320 × 170. Le menu IA se trouve dans **NEXUS → PRIME AI / V0.8**. Les expériences [Mission Control](NEXUS_V07.md) et [Prime Lab](NEXUS_V06.md) restent accessibles.

![Capture locale à gauche et lecture de la voix synthétique à droite](docs/nexus/voice.gif)

Simulation sur ordinateur de deux phases successives. Le dessin vient du firmware. Les niveaux sonores de cette démo sont artificiels. En utilisation, le volume visuel suit les crêtes des échantillons, sans calibration en décibels.

## Premier essai sans consommer de crédits

1. Installer le [dossier Mac complet](tools/nexus_mac) avec Python 3.9 ou plus récent, OpenSSL et Homebrew. Lancer `Installer-voix.command`, puis `Tester-voix.command`. Ce test utilise une phrase de synthèse entièrement locale.
2. Lancer `Lancer.command`. Autoriser la voix, et les commandes Mac si souhaité. Pour commencer, laisser OpenAI désactivé. Suivre le [guide de jumelage](tools/nexus_mac/README.md) pour les deux fichiers microSD, le Wi-Fi et l’horloge. Vérifier l’empreinte avant de valider **Load / renew pairing** puis **Test connection**.
3. Choisir **Parler / PRIME AI → Parler / 6 secondes → Activer le micro**. Dire « État du Mac », puis cliquer pour finir ou attendre six secondes. Retour annule la capture. Confirmer **Transcrire sur mon Mac** puis vérifier le texte affiché. Si la phrase exacte est reconnue et que les commandes sont autorisées, la carte consulte les métriques du Mac.
4. Essayer **musique**, **silence** ou **note** suivie du texte. La carte demande confirmation avant chaque modification. Musique bascule entre lecture et pause. Silence bascule le son, y compris si le Mac est déjà muet. Une note est ajoutée au fichier local du pont.

## Questions et réponses

Pour demander des explications à OpenAI, activer cette option sur le Mac avec l’accord et la supervision d’un responsable légal, selon les conditions du compte et les règles d’âge applicables. Un redémarrage du pont nécessite un nouveau jumelage. La clé reste sur le Mac. Les requêtes API peuvent être facturées. Le pont limite les tentatives à quatre par minute et quarante par jour UTC. Configurer aussi les limites de dépenses du projet.

- **Voix** — le T-Embed capture de 0,5 à 6 secondes de son mono à 16 kHz dans sa PSRAM. Après accord, le pont reçoit le son par HTTPS et exécute Whisper localement. Vérifier le texte avant de confirmer l’envoi à OpenAI. Les réponses sont lues par une voix synthétique macOS sur le haut-parleur du T-Embed avec son réglage de volume. Le clic interrompt la lecture. Le texte reste disponible si elle échoue. La lecture est limitée à 30 secondes et l’affichage à 720 octets.
- **Conversation** — le ton par défaut est scientifique avec une pointe d’humour. **Response style** personnalise les questions écrites de la session. Le pont peut conserver en RAM les trois derniers échanges pour la prochaine demande. La carte conserve jusqu’à trois réponses récentes. **Oublier / Mac + carte** vide les deux historiques. **Memoire OFF + effacer** désactive également leur alimentation. Vérifier la réponse du pont, surtout après une déconnexion. Les notes enregistrées séparément restent sur disque.
- **AI Live** — choisir l’une des sept sources dans **Parler / PRIME AI → AI Live**. Le pont transmet un relevé public daté et demande une explication à OpenAI. Pour vérifier une réponse, ouvrir le relevé dans **Mission Control → Earth Intelligence**. L’ISS est mise en cache 10 secondes, les autres sources deux minutes.
- **AI Scientist** — dans **Mission Control**, sélectionner les métriques système ou la fréquence dominante du micro. Après validation, ces mesures peuvent être expliquées par écrit. Cette fonction conserve son fonctionnement de la V0.7.

Ne rien dicter de personnel. Obtenir l’accord des personnes présentes. Aucun micro en arrière-plan, aucun mot de réveil et aucune exécution de commandes générées par le modèle. Vérifier notamment les nombres et les noms propres. En cas d’erreur de transcription, annuler puis recommencer ou utiliser le clavier. Fermer l’attente ne rappelle pas une requête déjà transmise.

## Contrôles reproductibles

Depuis la racine du dépôt, avec Python 3, OpenSSL, g++ et FFmpeg.

```sh
python3 -B -m unittest discover -s tests -p 'nexus_*_test.py' -v
python3 -B tests/nexus_voice_stream.py
python3 -B tests/nexus_voice_preview.py
```

Les neuf tests Python utilisent HTTPS en boucle locale et des doublures pour les services externes, les commandes Mac, Whisper et la synthèse. Le banc C++ reprend la boucle de lecture du firmware pour simuler six situations incluant les paquets fragmentés, les délais, la déconnexion et l’annulation. Le rendu de démonstration vérifie les limites horizontales des textes.

La validation physique reste à faire. Commencer à faible volume. Vérifier le passage micro vers haut-parleur sur la broche partagée, la réaction des LED, les autorisations macOS, les alertes prioritaires, la sortie de veille et plusieurs conversations successives. Aucun appel réel à OpenAI n’a été effectué pendant ces tests.

Un essai distinct sous Linux a utilisé le véritable whisper.cpp 1.9.6, le modèle multilingue base vérifié par SHA-256 et cinq phrases françaises synthétisées avec eSpeak, transmises par HTTPS au pont. Les deux commandes « musique » et « état du Mac » ont été reconnues. Le texte de la note, la question et une température comportaient des erreurs. Cet essai sur une voix artificielle ne quantifie pas la précision avec une personne et le micro du T-Embed.
