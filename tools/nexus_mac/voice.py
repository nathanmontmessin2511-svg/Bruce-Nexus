"""Local speech processing on the paired Mac. No cloud audio or shell evaluation."""
from array import array
import hashlib
import io
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import unicodedata
import wave

MODEL_HASH = "60ed5bc3dd14eea856493d334349b405782ddcaf0028d4b5df4088345fba2efe"
MAX_PCM = 960000


def engine(root):
    cli = shutil.which("whisper-cli", path="/opt/homebrew/bin:/usr/local/bin")
    model = Path(root) / "ggml-base.bin"
    if not cli or not model.is_file():
        return None
    digest = hashlib.sha256()
    with model.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return (cli, str(model)) if digest.hexdigest() == MODEL_HASH else None


def normalize(text):
    text = " ".join(text.split())
    key = "".join(c for c in unicodedata.normalize("NFD", text.lower()) if not unicodedata.combining(c))
    key = key.strip(" .!?…")
    if key in ("musique", "silence", "etat du mac"):
        return key
    note = re.fullmatch(r"note[ ,:]+(.+)", text, re.IGNORECASE)
    return "note " + note[1] if note else text


def transcribe(config, pcm):
    cli, model = config
    samples = array("h", pcm)
    if sys.byteorder != "little":
        samples.byteswap()
    if not samples or max(samples) - min(samples) < 40:
        raise ValueError("Signal trop faible")
    wav = io.BytesIO()
    with wave.open(wav, "wb") as stream:
        stream.setparams((1, 2, 16000, 0, "NONE", "NONE"))
        stream.writeframes(pcm)
    # Give the decoder context for proper names. This is not a command grammar.
    args = [cli, "-m", model, "-l", "fr", "-nt", "-np", "-otxt", "-of", "-", "-f", "-",
            "--prompt", "Bonjour Nexus. Musique. Silence. État du Mac. Note, mon expérience. Explique la science en français."]
    with tempfile.TemporaryDirectory() as tmp:
        output = subprocess.run(args, cwd=tmp, input=wav.getvalue(), stdout=subprocess.PIPE,
                                stderr=subprocess.DEVNULL, timeout=24, check=True).stdout
    text = normalize(output.decode())
    if not text or not text.isprintable() or len(text.encode()) > 256 or text.startswith(("[", "(")):
        raise ValueError("Transcription absente ou trop longue")
    return "TXT " + text


def synthesize(text):
    # Disable embedded Apple speech commands and never interpolate text into argv.
    clean = " ".join(text.replace("[", " ").replace("]", " ").split())
    if not clean:
        raise ValueError("Texte vide")
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        source, aiff, wav = (folder / f for f in ("answer.txt", "voice.aiff", "voice.wav"))
        source.write_text(clean, encoding="utf-8")
        args = ["/usr/bin/say", "-r", "180", "-o", str(aiff), "-f", str(source)]
        opts = dict(stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True, timeout=9)
        try:
            subprocess.run([*args, "-v", "Thomas"], **opts)
        except subprocess.CalledProcessError:
            subprocess.run(args, **opts)
        subprocess.run(["/usr/bin/afconvert", "-f", "WAVE", "-d", "LEI16@16000", "-c", "1",
                        str(aiff), str(wav)], **opts)
        with wave.open(str(wav), "rb") as stream:
            if (stream.getnchannels(), stream.getsampwidth(), stream.getframerate()) != (1, 2, 16000):
                raise ValueError("Format audio invalide")
            data = stream.readframes(MAX_PCM // 2)
            if not data:
                raise ValueError("Synthese vide")
            return data


def self_test():
    model = engine(Path.home() / "Library" / "Application Support" / "NexusBridge05")
    if not model:
        raise SystemExit("Lancer Installer-voix.command avant ce test.")
    sample = "Bonjour, ici la station scientifique. La température est de vingt degrés."
    print("Test local, sans microphone, commande Mac ni appel OpenAI.")
    print("Phrase de départ", sample)
    try:
        pcm = synthesize(sample)[:192000]
        result = transcribe(model, pcm)[4:]
    except (OSError, EOFError, ValueError, subprocess.SubprocessError, wave.Error) as error:
        raise SystemExit("Échec du test vocal. Vérifier la voix française et Whisper.") from error
    print("Transcription", result)
    if "station" not in result.lower() or "scientifique" not in result.lower():
        raise SystemExit("Vérifier la voix française par défaut dans macOS, puis recommencer.")
    print("Synthèse et transcription locales vérifiées.")


if __name__ == "__main__":
    self_test()
