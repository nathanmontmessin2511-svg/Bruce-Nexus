"""Authenticated TLS voice tests with offline speech and Responses substitutes."""
import http.client
import io
from pathlib import Path
import sqlite3
import ssl
import sys
import tempfile
import threading
import unittest
from unittest.mock import patch, Mock
import wave

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools/nexus_mac"))
import bridge
import voice


class VoiceTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        server = bridge.Bridge(("127.0.0.1", 0), bridge.Handler)
        self.addCleanup(server.server_close)
        context, cert = bridge.certificate(Path(folder.name), "127.0.0.1")
        self.ctx = ssl.create_default_context(cadata=cert.decode())
        db = sqlite3.connect(":memory:", check_same_thread=False)
        self.addCleanup(db.close)
        self.answer = Mock(return_value=(200, "ok"))
        server.configure(context, "local", "", db, self.answer)
        thread = threading.Thread(target=server.serve_forever, args=(.03,), daemon=True)
        thread.start()
        self.addCleanup(thread.join)
        self.addCleanup(server.shutdown)
        self.server = server

    def post(self, path, body, token="local"):
        conn = http.client.HTTPSConnection(*self.server.server_address, context=self.ctx, timeout=4)
        try:
            kind = "application/octet-stream" if path == "/voice" else "text/plain"
            conn.request("POST", path, body, {"Authorization": "Bearer " + token, "Content-Type": kind})
            response = conn.getresponse()
            return response.status, response.read()
        finally:
            conn.close()

    @patch("voice.subprocess.run")
    def test_microphone_gate_and_format(self, run):
        pcm = bytes(range(256))*750
        self.assertEqual(self.post("/voice", b"x")[0], 403)
        self.server.voice_enabled = True
        self.assertEqual(self.post("/voice", b"x")[0], 403)
        self.server.engine = ("whisper-cli", "model")
        self.assertEqual(self.post("/voice", b"x", "bad")[0], 401)
        self.assertEqual(self.post("/voice", bytes(16001))[0], 413)
        self.assertEqual(self.post("/voice", bytes(16000))[0], 502)
        run.assert_not_called()
        run.return_value.stdout = " État du Mac.\n".encode()
        with patch.object(self.server.mission, "act") as act:
            self.assertEqual(self.post("/voice", pcm), (200, b"TXT etat du mac"))
            act.assert_not_called()
        self.answer.assert_not_called()
        args = run.call_args.args[0]
        self.assertIn("-otxt", args)
        self.assertEqual(args[args.index("-of")+1], "-")
        with wave.open(io.BytesIO(run.call_args.kwargs["input"]), "rb") as wav:
            self.assertEqual(wav.getframerate(), 16000)
            self.assertEqual(wav.readframes(96000), pcm)
        run.return_value.stdout = b"a"*257
        self.assertEqual(self.post("/voice", pcm)[0], 502)

    @patch("voice.subprocess.run")
    def test_synthesis(self, run):
        self.assertEqual(self.post("/speech", b"bonjour")[0], 403)
        self.server.voice_enabled = True
        self.assertEqual(self.post("/speech", b"x"*721)[0], 413)
        def fake(argv, **kwargs):
            if argv[0] == "/usr/bin/say":
                source = Path(argv[argv.index("-f")+1])
                self.assertNotIn("[", source.read_text())
                self.assertNotIn("bonjour", " ".join(argv))
            else:
                self.assertEqual(argv[0], "/usr/bin/afconvert")
                with wave.open(argv[-1], "wb") as wav:
                    wav.setparams((1, 2, 16000, 0, "NONE", "NONE"))
                    wav.writeframes(bytes(960002))
        run.side_effect = fake
        self.assertEqual(self.post("/speech", b"bonjour [[test]]"), (200, bytes(960000)))
        self.answer.assert_not_called()

    def test_live_and_forget(self):
        self.assertEqual(self.post("/live", b"../mac/play")[0], 404)
        with patch.object(self.server.mission, "read", return_value=(200,"Altitude 410 km")) as read:
            self.assertEqual(self.post("/live", b"iss"), (200,b"ok"))
            read.assert_called_once_with("/earth/iss")
            self.assertIn("410 km", self.answer.call_args.args[1][-1]["content"])
        self.assertEqual(len(self.server.history), 2)
        self.assertEqual(self.post("/memory", b"off")[0], 200)
        self.assertEqual(self.post("/ask", b"question")[0], 200)
        self.assertFalse(self.server.history)
        self.assertEqual(self.post("/memory", b"on")[0], 200)
        self.assertEqual(self.post("/ask", b"question")[0], 200)
        self.assertEqual(len(self.server.history), 2)
        self.assertEqual(self.post("/memory", b"clear")[0], 200)
        self.assertFalse(self.server.history)

    def test_exact_phrases(self):
        self.assertEqual(voice.normalize("Musique !"), "musique")
        self.assertEqual(voice.normalize("Note, idée de moteur"), "note idée de moteur")
        self.assertEqual(voice.normalize("Parle de musique."), "Parle de musique.")


if __name__ == "__main__":
    unittest.main()
