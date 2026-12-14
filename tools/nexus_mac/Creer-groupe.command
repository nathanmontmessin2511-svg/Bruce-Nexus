#!/bin/bash
set -eu
umask 077
group_dir=$(/usr/bin/mktemp -d "$HOME/Downloads/NexusPods.XXXXXXXX")
/usr/bin/openssl rand -out "$group_dir/nexus_pods.key" 32
echo "Copie le même fichier privé nexus_pods.key à la racine des cartes microSD du groupe."
/usr/bin/open "$group_dir"
