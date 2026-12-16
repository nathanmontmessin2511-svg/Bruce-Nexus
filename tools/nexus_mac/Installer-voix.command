#!/bin/bash
set -eu
umask 077
export PATH="/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin"
if ! command -v whisper-cli >/dev/null; then
    if ! command -v brew >/dev/null; then
        echo "Installer Homebrew depuis https://brew.sh/ puis relancer cet assistant."
        exit 1
    fi
    brew install whisper.cpp
fi
root="$HOME/Library/Application Support/NexusBridge05"
mkdir -p "$root"
cd "$root"
expected=60ed5bc3dd14eea856493d334349b405782ddcaf0028d4b5df4088345fba2efe
if ! echo "$expected  ggml-base.bin" | shasum -a 256 -c - 2>/dev/null; then
    tmp=$(mktemp ./whisper.XXXXXXXX)
    trap 'rm -f "$tmp"' EXIT
    curl --fail --location --proto '=https' --proto-redir '=https' --retry 2 -o "$tmp" https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-base.bin
    echo "$expected  $tmp" | shasum -a 256 -c -
    mv "$tmp" ggml-base.bin
fi
echo "Modèle local vérifié. Relancer Lancer.command et autoriser la voix."
