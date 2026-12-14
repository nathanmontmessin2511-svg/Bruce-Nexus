"""Optional NEXUS text bridge. Python 3.9+, openssl, standard library only."""
import getpass
import hashlib
import hmac
import http.client
from http.server import BaseHTTPRequestHandler, HTTPServer
import ipaddress
import json
import os
from pathlib import Path
import secrets
import sqlite3
import ssl
import subprocess
import tempfile
import time
from collections import deque
import mission

MODEL = "gpt-6-luna"
NETWORKS = tuple(map(ipaddress.ip_network, ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16")))


def lan_address():
    """Select the Mac's default interface. Never listen on all interfaces."""
    route = subprocess.check_output(["/sbin/route", "-n", "get", "default"], text=True)
    iface = next(line.split()[-1] for line in route.splitlines() if "interface:" in line)
    addr = subprocess.check_output(["/usr/sbin/ipconfig", "getifaddr", iface], text=True).strip()
    if not any(ipaddress.ip_address(addr) in net for net in NETWORKS):
        raise ValueError("Adresse LAN privée requise")
    return addr


def certificate(directory, addr):
    """Issue a short-lived self-signed trust anchor with an exact IP SAN."""
    addr = str(ipaddress.IPv4Address(addr))
    key = directory / "server.key"
    pem = directory / "cert.pem"
    cfg = directory / "openssl.cnf"
    cfg.write_text(f"""[req]
prompt = no
distinguished_name = dn
x509_extensions = server
[dn]
CN = {addr}
[server]
subjectAltName = IP:{addr},DNS:{addr}
basicConstraints = critical,CA:TRUE
keyUsage = critical,digitalSignature,keyEncipherment,keyCertSign
extendedKeyUsage = serverAuth
""")
    subprocess.run(["openssl", "req", "-new", "-x509", "-nodes", "-newkey", "rsa:2048",
                    "-sha256", "-days", "7", "-config", str(cfg), "-keyout", str(key),
                    "-out", str(pem)], check=True, stderr=subprocess.PIPE)
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.minimum_version = ssl.TLSVersion.TLSv1_2
    ctx.load_cert_chain(pem, key)
    return ctx, pem.read_bytes()


def reserve(db, now):
    """Count even failed upstream requests. All timestamps are UTC."""
    day = int(now // 86400) * 86400
    with db:
        db.execute("BEGIN IMMEDIATE")
        db.execute("CREATE TABLE IF NOT EXISTS calls (ts REAL NOT NULL)")
        db.execute("DELETE FROM calls WHERE ts < ?", (min(day, now - 60),))
        minute, daily = db.execute(
            "SELECT count(CASE WHEN ts>? THEN 1 END), count(CASE WHEN ts>=? THEN 1 END) FROM calls",
            (now - 60, day)).fetchone()
        if minute >= 4 or daily >= 40:
            return False
        db.execute("INSERT INTO calls VALUES (?)", (now,))
        return True


def bounded(text):
    data = text.encode("utf-8")
    return text if len(data) <= 720 else data[:717].decode("utf-8", "ignore") + "..."


def ask(key, messages):
    payload = {
        "model": MODEL, "store": False, "max_output_tokens": 320, "reasoning": {"effort": "none"},
        "instructions": (
            "Tu es NEXUS, assistant pédagogique pour adolescent. Réponds en français, sauf traduction. "
            "Reste sous 600 octets. Ne demande aucune donnée personnelle. Pas de commandes, "
            "d'accès à distance ou de conseils dangereux. Pour les sujets sensibles, privilégie la "
            "sécurité et l'aide d'un adulte de confiance. Tu ne peux ni lire ni contrôler l'appareil."
        ), "input": messages,
    }
    conn = http.client.HTTPSConnection("api.openai.com", timeout=22)
    try:
        conn.request("POST", "/v1/responses", json.dumps(payload).encode(),
                     {"Authorization": "Bearer " + key, "Content-Type": "application/json"})
        response = conn.getresponse()
        if response.status != 200:
            return response.status, "OpenAI HTTP %d" % response.status
        body = json.loads(response.read(65536))
        text = "\n".join(part["text"] for item in body["output"] if item.get("type") == "message"
                         for part in item["content"] if part.get("type") == "output_text").strip()
        if not text:
            return 502, "Pas de réponse texte."
        return 200, bounded(text)
    finally:
        conn.close()


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass  # No conversation or header logging.

    def reply(self, status, message):
        data = bounded(message).encode()
        self.send_response(status)
        self.send_header("Content-Type", "text/plain; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(data)

    def authorized(self):
        value = self.headers.get("Authorization", "").encode()
        return hmac.compare_digest(value, ("Bearer " + self.server.token).encode())

    def do_GET(self):
        if not self.authorized():
            return self.reply(401, "Pairing required")
        if self.path != "/health":
            try:
                status, text = self.server.mission.read(self.path)
            except (OSError, ValueError, TypeError, KeyError, IndexError, OverflowError,
                    http.client.HTTPException, subprocess.SubprocessError):
                return self.reply(502, "Source indisponible ou format inattendu")
            return self.reply(status, text)
        if not self.server.key and self.server.answer is ask:
            return self.reply(200, "Bridge 0.7 / Earth actif / IA desactivee")
        self.reply(200, "Bridge OK / " + MODEL + " / API non testée")

    def do_POST(self):
        if not self.authorized():
            return self.reply(401, "Pairing required")
        if self.path != "/ask" and self.path not in mission.ACTIONS:
            return self.reply(404, "Unknown path")
        if self.headers.get_content_type() != "text/plain" or "Transfer-Encoding" in self.headers:
            return self.reply(400, "Text only")
        try:
            n = int(self.headers.get("Content-Length", "0"))
            if not 1 <= n <= 256:
                return self.reply(413, "1-256 bytes")
            raw = self.rfile.read(n)
            question = raw.decode().strip()
            if not question or len(raw) != n:
                raise ValueError
        except ValueError:
            return self.reply(400, "Invalid UTF-8 input")
        server = self.server
        if self.path in mission.ACTIONS:
            try:
                status, text = server.mission.act(self.path, question)
            except (OSError, ValueError, subprocess.SubprocessError):
                return self.reply(502, "Action indisponible ou permission macOS refusee")
            return self.reply(status, text)
        if not server.key and server.answer is ask:
            return self.reply(403, "IA desactivee sur le pont Mac")
        try:
            if not reserve(server.db, time.time()):
                return self.reply(429, "Quota atteint")
            user = {"role": "user", "content": question}
            status, text = server.answer(server.key, [*server.history, user])
            if status == 200:
                server.history.extend([user, {"role": "assistant", "content": text}])
        except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, sqlite3.Error):
            return self.reply(502, "Service indisponible")
        self.reply(status, text)


class Bridge(HTTPServer):
    def get_request(self):
        conn, peer = super().get_request()
        conn.settimeout(6)
        try:
            return self.context.wrap_socket(conn, server_side=True), peer
        except OSError:
            conn.close()
            raise

    def handle_error(self, request, client_address):
        print("Connexion interrompue.")

    def configure(self, context, token, key, database, answer=ask):
        self.context, self.token, self.key, self.db = context, token, key, database
        self.answer = answer
        self.history = deque(maxlen=6)
        self.mission = mission.Mission()


def main():
    os.umask(0o077)
    addr = lan_address()
    print("NEXUS Bridge 0.7 / Earth Intelligence fonctionne sans clé OpenAI.")
    print("Ville météo publique, sans géolocalisation automatique")
    print("  ".join(i+" "+c[0] for i,c in mission.CITIES.items()))
    city = input("Ville [1] ").strip() or "1"
    if city not in mission.CITIES:
        raise SystemExit("Ville inconnue")
    mac = input("Autoriser état Mac, commandes Music, son et ajout de notes pour cette session ? [oui/N] ").strip() == "oui"
    key = ""
    if input("Activer aussi OpenAI ? [oui/N] ").strip() == "oui":
        print("Aucune donnée personnelle. Trois échanges récents en mémoire. Requêtes facturables.")
        if input("Adulte responsable, accord et conditions vérifiés ? [oui/N] ").strip() == "oui":
            key = getpass.getpass("Clé API sur le Mac (masquée) : ").strip()
    root = Path.home() / "Library" / "Application Support" / "NexusBridge05"
    root.mkdir(mode=0o700, parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp, Bridge((addr, 8443), Handler) as server:
        ctx, pem = certificate(Path(tmp), addr)
        token = secrets.token_hex(32)
        db = sqlite3.connect(root / "limits.sqlite3")
        server.configure(ctx, token, key, db)
        server.mission = mission.Mission(city, mac, root)
        folder = Path(tempfile.mkdtemp(prefix="pair-", dir=root))
        (folder / "nexus_ca.pem").write_bytes(pem)
        (folder / "nexus_bridge.txt").write_text(f"https://{addr}:8443\n{token}\n")
        print("Adresse", addr, " | SHA256 PEM", hashlib.sha256(pem).hexdigest()[:16])
        print("Copier les deux fichiers sur la microSD depuis", folder)
        subprocess.run(["/usr/bin/open", str(folder)], check=False)
        server.timeout = 1
        check_at = time.monotonic() + 10
        try:
            while True:
                server.handle_request()
                if time.monotonic() >= check_at:
                    if lan_address() != addr:
                        print("IP modifiée. Relancer le pont et renouveler l’appairage.")
                        break
                    check_at = time.monotonic() + 10
        except KeyboardInterrupt:
            pass
        finally:
            db.close()


if __name__ == "__main__":
    main()
