#!/bin/bash
# Finder selects one input. No serial access, flash writes or automatic upload.
set -eu
cd "$(dirname "$0")"
source_file=$(/usr/bin/osascript -e 'POSIX path of (choose file with prompt "Choisis le ZIP GitHub NEXUS ou son binaire fusionné")') || exit 0
/usr/bin/env python3 -B extract_app.py "$source_file"
echo "Application extraite à côté du fichier choisi. Aucun appareil modifié."
