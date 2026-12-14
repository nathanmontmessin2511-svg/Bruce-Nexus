"""Loopback only. No account, external requests or API key needed."""
import http.client
import json
from unittest.mock import patch
from pathlib import Path
import secrets
import sqlite3
import ssl
import sys
import tempfile
import threading
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools/nexus_mac"))
import bridge


class BridgeTest(unittest.TestCase):
    @patch("bridge.http.client.HTTPSConnection")
    def test_responses_contract(self, connect):
        conn = connect.return_value
        response = conn.getresponse.return_value
        response.status = 200
        response.read.return_value = json.dumps({"output": [
            {"type": "reasoning"},
            {"type": "message", "content": [{"type": "output_text", "text": "Bonjour"}]}
        ]}).encode()
        messages = [{"role": "user", "content": "Question"}]
        self.assertEqual(bridge.ask("unused", messages), (200, "Bonjour"))
        method, path, body, headers = conn.request.call_args.args
        self.assertEqual((method, path), ("POST", "/v1/responses"))
        data = json.loads(body)
        self.assertEqual(data["input"], messages)
        self.assertFalse(data["store"])
        self.assertNotIn("tools", data)
        self.assertLessEqual(data["max_output_tokens"], 320)
        self.assertTrue(conn.close.called)
        response.status = 403
        self.assertEqual(bridge.ask("unused", messages), (403, "OpenAI HTTP 403"))

    @patch("bridge.subprocess.check_output")
    def test_route_change(self, run):
        run.side_effect = ["interface: en0", "10.1.1.2", "interface: en1", "192.168.10.8",
                           "interface: en1", "203.0.113.1"]
        self.assertEqual(bridge.lan_address(), "10.1.1.2")
        self.assertEqual(bridge.lan_address(), "192.168.10.8")
        with self.assertRaises(ValueError):
            bridge.lan_address()

    def test_limit(self):
        db = sqlite3.connect(":memory:")
        for i in range(40):
            self.assertTrue(bridge.reserve(db, 1000 + 61 * i))
        self.assertFalse(bridge.reserve(db, 7000))
        self.assertTrue(bridge.reserve(db, 86401))
        db.close()

    def test_utf8(self):
        self.assertEqual(len(bridge.bounded("é" * 400).encode()), 719)

    def test_loopback(self):
        with tempfile.TemporaryDirectory() as tmp, bridge.Bridge(("127.0.0.1", 0), bridge.Handler) as server:
            ctx, cert = bridge.certificate(Path(tmp), "127.0.0.1")
            db = sqlite3.connect(":memory:", check_same_thread=False)
            token = secrets.token_hex(32)
            def answer(key, messages):
                return 200, "réponse " + str(len(messages))
            server.configure(ctx, token, None, db, answer)
            thread = threading.Thread(target=server.serve_forever, daemon=True)
            thread.start()
            self.addCleanup(db.close)
            trusted = ssl.create_default_context(cadata=cert.decode())

            def call(path, body=None, auth=token, context=trusted):
                conn = http.client.HTTPSConnection(*server.server_address, context=context, timeout=4)
                try:
                    conn.request("GET" if body is None else "POST", path, body,
                                 {"Authorization": "Bearer " + auth, "Content-Type": "text/plain"})
                    r = conn.getresponse()
                    return r.status, r.read().decode()
                finally:
                    conn.close()
            try:
                with self.assertRaises(ssl.SSLCertVerificationError):
                    call("/health", context=ssl.create_default_context())
                self.assertEqual(call("/health", auth="invalid")[0], 401)
                self.assertEqual(call("/health")[0], 200)
                self.assertEqual(call("/ask", b"x" * 257)[0], 413)
                self.assertEqual(call("/ask", b"\xff")[0], 400)
                self.assertEqual(call("/other", b"x")[0], 404)
                self.assertEqual(call("/mac/status")[0], 403)
                self.assertEqual(call("/mac/play", b"ok")[0], 403)
                server.mission.allow_mac = True
                server.mission.root = tmp
                with patch("mission.command") as cmd:
                    self.assertEqual(call("/mac/play", b"ok", auth="invalid")[0], 401)
                    self.assertEqual(call("/mac/play", b"bad")[0], 400)
                    self.assertEqual(call("/mac/run", b"ok")[0], 404)
                    cmd.assert_not_called()
                    self.assertEqual(call("/mac/play", b"ok")[0], 200)
                    cmd.assert_called_once_with(["/usr/bin/osascript", "-e", 'tell application "Music" to playpause'])
                    self.assertEqual(call("/mac/mute", b"ok")[0], 429)
                    server.mission.last = -100
                    self.assertEqual(call("/mac/note", b"bonjour")[0], 200)
                    self.assertIn("bonjour", Path(tmp, "Notes.txt").read_text())
                with patch("mission.get_json") as fetch:
                    fetch.return_value = dict(latitude=1, longitude=2, timestamp=0, altitude=400, velocity=27000)
                    self.assertEqual(call("/earth/iss", auth="bad")[0], 401)
                    fetch.assert_not_called()
                    for _ in range(2):
                        self.assertIn("@1.0000 2.0000 ISS", call("/earth/iss")[1])
                    fetch.assert_called_once()
                for n in (1, 3, 5, 7):
                    self.assertEqual(call("/ask", b"x"), (200, "réponse " + str(n)))
                self.assertEqual(len(server.history), 6)
                self.assertEqual(call("/ask", b"x")[0], 429)
            finally:
                server.shutdown()
                thread.join()


if __name__ == "__main__":
    unittest.main()
