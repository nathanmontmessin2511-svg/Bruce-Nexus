# NEXUS Bridge 0.8 sur Mac

Ce pont HTTPS facultatif fonctionne indépendamment du logiciel V0.4. Il utilise Python 3.9 ou supérieur, OpenSSL, le certificat système pour les requêtes vers OpenAI et un réseau local IPv4 privé. Il ne fonctionne pas sur une interface VPN sans IPv4 privée reconnue. Le test automatisé utilise Linux et une connexion en boucle locale. Il reste à valider le lancement sur Mac et le dialogue TLS avec le T-Embed.

## Avant d’activer l’IA facultative

- Un parent ou représentant légal doit donner son accord pour un utilisateur mineur. Vérifier également l’âge minimum applicable et les conditions du compte API. Un adulte responsable doit gérer le compte, les dépenses et la clé. La question au démarrage sert de rappel et ne vérifie pas juridiquement le consentement.
- Utiliser uniquement des questions sans données personnelles. Pour les moins de 13 ans ou en dessous de l’âge local du consentement numérique, les recommandations d’OpenAI demandent la rétention zéro avant tout traitement de données personnelles. Le paramètre `store: false` ne garantit pas cette option. Ce prototype privé ne fournit ni vérification d’âge ni dispositif complet de modération pour un déploiement public.
- La [fiche GPT-6 Luna](https://developers.openai.com/api/docs/models/gpt-6-luna) mentionne le modèle `gpt-6-luna` et Responses. L’accès dépend du projet API. Consulter [le contrat de services](https://openai.com/policies/services-agreement/), [le guide pour les mineurs](https://developers.openai.com/api/docs/guides/safety-checks/under-18-api-guidance) et [les conditions d’utilisation](https://openai.com/policies/terms-of-use/).

## Préparer la voix française

1. Vérifier la présence de Python 3.9 ou plus récent, OpenSSL et [Homebrew](https://brew.sh/fr/). Ouvrir `Installer-voix.command` dans le dossier complet. Il installe [whisper.cpp](https://formulae.brew.sh/formula/whisper.cpp) si nécessaire et vérifie le SHA-256 du [modèle multilingue base](https://huggingface.co/ggerganov/whisper.cpp/blob/main/ggml-base.bin) de 148 Mo. Le modèle reste dans `~/Library/Application Support/NexusBridge05/`. Si Whisper est absent, la conversation écrite reste disponible.
2. Choisir une voix française dans macOS si besoin. La synthèse utilise Thomas s’il est disponible, puis tente la voix par défaut. Lancer `Tester-voix.command`. Le Mac synthétise une phrase et la retranscrit localement sans activer le micro, démarrer le pont ou utiliser de crédits.
3. Suivre la connexion ci-dessous. La voix et les commandes Mac sont facultatives et désactivées par défaut. Répondre `oui` aux fonctions souhaitées. Les questions IA et les explications AI Live nécessitent la clé API sur le Mac. La transcription seule, les commandes Mac et les données brutes de Mission Control fonctionnent sans cette clé.

## Utiliser le micro du T-Embed

Dans **PRIME AI → Parler / PRIME AI → Parler / 6 secondes**, sélectionner **Activer le micro**. Parler seul ou avec l’accord des personnes présentes. Un clic termine la prise, Retour l’annule. La confirmation **Transcrire sur mon Mac** transfère le son en HTTPS au pont. Whisper traite le son en mémoire. Le Mac ne transmet aucun son à OpenAI. Relire le texte avant de confirmer l’envoi à l’API. Ne jamais approuver une transcription contenant des données personnelles ou une conversation involontaire.

Les phrases **musique**, **silence**, **état du Mac** et **note** suivie du texte utilisent les fonctions fixes du pont. La consultation de l’état ne change rien sur le Mac. Les modifications nécessitent une confirmation sur la carte. Vérifier la transcription à chaque fois. Une réponse de l’IA ne peut déclencher aucune commande.

La synthèse écrit temporairement le texte et le son de la réponse dans un dossier privé supprimé en fin de traitement normal. Les réponses lues sont limitées aux 30 premières secondes. Le texte reste consultable à l’écran. Les trois derniers échanges en mémoire sur le Mac peuvent faire partie de la question suivante. **Memoire OFF + effacer** coupe l’historique de session et le vide. Vérifier la confirmation du pont. Les notes sur disque restent indépendantes. Au redémarrage du pont la mémoire de conversation revient au réglage actif, avec un historique vide.

## Connexion

1. Conserver le dossier V0.4. Copier ce dossier entier, y compris mission.py et voice.py, séparément sur le Mac. Arrêter le précédent serveur avant d’utiliser le port 8443. Choisir un réseau privé de confiance. Ne pas ouvrir de redirection de port sur le routeur.
2. Lancer `Lancer.command` dans le nouveau dossier, ou `python3 -B bridge.py` depuis ce dossier. Choisir une ville (Paris par défaut), puis autoriser ou refuser séparément les commandes Mac, la voix et l’IA. La saisie de la clé reste masquée dans le terminal du Mac. Aucun fichier de clé API n’est créé.
3. Le pont détecte l’adresse de l’interface par défaut et se lie à cette seule adresse. Il crée un certificat valable sept jours et un jeton aléatoire. Finder ouvre le dossier sous `~/Library/Application Support/NexusBridge05/`. À chaque démarrage, recopier uniquement `nexus_bridge.txt` et `nexus_ca.pem` à la racine de la microSD. Préférer un transfert direct par carte. Le fichier texte contient un secret. Ne pas le publier ni le laisser accessible dans une interface de partage.
4. Régler la date et l’heure du T-Embed, puis le connecter au même réseau. Dans **NEXUS → PRIME AI → Load / renew pairing**, comparer l’IP et les 16 premiers caractères SHA-256 du fichier PEM avec le terminal. En cas de doute, choisir **Cancel**. Sinon sélectionner **Trust** sur la ligne de l’adresse. Pour un autre pont compatible, calculer le préfixe avec `shasum -a 256 nexus_ca.pem`.
5. **Test connection** vérifie le canal TLS et le jeton sans appel OpenAI. Seule une vraie question vérifie l’accès API et peut coûter des crédits. En cas de changement d’IP, le pont vérifie périodiquement la route et quitte son ancienne interface. Relancer et refaire les étapes 3 et 4. Le firmware peut rester allumé. Le pont V0.4 d’origine doit lui aussi écouter sur la nouvelle IP et présenter un certificat correspondant.
6. Arrêter avec Ctrl+C. Le jeton et le certificat de la session précédente ne sont plus acceptés au redémarrage. L’historique du Mac repart à zéro. Le menu du T-Embed permet d’effacer séparément les réponses locales.

## Limites techniques

Le service traite une demande à la fois. Les routes GET /health et POST /ask utilisent le même jeton que les services Mission Control. Il limite les questions à 256 octets, les réponses à 720 octets, la génération à 320 jetons et le contexte à trois échanges en mémoire. Les seules données conservées dans SQLite sont des horodatages de tentatives. Chaque tentative API, même infructueuse, compte pour les limites de 4 par fenêtre de 60 secondes et 40 par jour UTC. Ces limites ne constituent pas un plafond monétaire. Elles sont locales à cette installation. Le retour sur l’appareil ferme l’attente, sans remboursement d’une demande déjà envoyée.

## Mission Control

La consultation des sept [sources publiques](mission.py) fonctionne sans clé OpenAI. Le pont transmet les coordonnées de la ville choisie à Open-Meteo lors des demandes météo et air. Le cache dure 10 secondes pour l’ISS et 2 minutes pour les autres flux. Vérifier la date UTC des données.

Le mode Mac est désactivé par défaut. Une fois autorisé, tout client possédant le jeton peut consulter CPU et mémoire, basculer Musique ou le son et ajouter une ligne à `Notes.txt` dans le dossier du pont. macOS peut demander une autorisation d’automatisation. Les commandes sont fixes. Le jeton reste privé. Les notes persistent sur disque après arrêt. Le mode AI Scientist peut transmettre une valeur de fréquence après confirmation. Dans AI Scientist, les échantillons restent sur la carte ESP32.

`Creer-groupe.command` génère séparément une clé de groupe Pods dans Téléchargements. La conserver hors du dépôt.

Test depuis la racine du dépôt avec `python3 -B tests/nexus_bridge_test.py -v`.
