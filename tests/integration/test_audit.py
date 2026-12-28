"""Real sockets, isolated DB and event log. No live game account is used."""
import os
from pathlib import Path
import select
import socket
import subprocess
import tempfile
import unittest

SERVER = Path(__file__).resolve().parents[2] / "bin" / "werewolf_server"


class AuditTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.log = self.root / "runtime" / "server.log"
        env = os.environ.copy()
        env.pop("WW_LOG_FILE", None)
        self.proc = subprocess.Popen([SERVER, "0"], cwd=self.root, env=env,
                                     stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.addCleanup(self.stop)
        self.assertTrue(select.select([self.proc.stdout], [], [], 6)[0])
        self.port = int(self.proc.stdout.readline().rsplit(b":", 1)[1])

    def stop(self):
        if self.proc is None:
            return
        self.proc.terminate()
        try:
            _, error = self.proc.communicate(timeout=5)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            self.proc.communicate()
            raise
        self.assertEqual(self.proc.returncode, 0, error)
        self.proc = None

    def connect(self):
        return socket.create_connection(("127.0.0.1", self.port), timeout=10)

    def test_disconnect_and_redaction(self):
        with self.connect() as sock, sock.makefile("rb") as f:
            def command(text):
                sock.sendall((text + "\n").encode())
                return f.readline().decode().strip()

            for cmd in ("REGISTER Alice AuditOnly123", "LOGIN Alice AuditOnly123",
                        "SOLO 1", "SOLO_CLOCK MANUAL", "SOLO_ROLE SEER", "START"):
                self.assertTrue(command(cmd).startswith("OK "))
            self.assertTrue(command("SEER_CHECK 1000000000").startswith("OK SEER "))
            self.assertEqual(command("SOLO_NEXT 1-ACTIONS"), "OK ADVANCED")
            self.assertEqual(command("SOLO_NEXT 1-WITCH"), "OK ADVANCED")
            self.assertTrue(command("CHAT PrivateTestData").startswith("OK SENT "))
            self.assertEqual(command("SOLO_NEXT 1-DAY_DISCUSSION"), "OK ADVANCED")
            self.assertEqual(command("VOTE 1000000000"), "OK VOTED")
            sock.shutdown(socket.SHUT_WR)
            self.assertEqual(f.readline(), b"")

        with self.connect() as sock, sock.makefile("rb") as f:
            sock.sendall(b"LOGIN Alice AuditOnly123\nROOM_CREATE 1\nLOGOUT\nQUIT\n")
            for reply in ("OK LOGGED_IN Alice","OK ROOM 2","OK LOGGED_OUT","OK BYE"):
                self.assertEqual(f.readline().decode().strip(),reply)
            self.assertEqual(f.readline(), b"")
        self.stop()
        log = self.log.read_text()
        self.assertRegex(log, r"^\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d\.\d{3}Z pid=\d+ ")
        self.assertIn("conn=1 uid=1 room=1 event=DISCONNECT reason=EOF", log)
        self.assertIn("conn=2 uid=1 room=2 event=COMMAND cmd=LOGOUT result=OK", log)
        self.assertIn("conn=2 uid=0 room=0 event=DISCONNECT reason=QUIT", log)
        self.assertIn("event=PHASE round=1 phase=DAY_VOTE", log)
        self.assertIn("cmd=VOTE result=OK", log)
        self.assertIn("event=SERVER_STOP", log)
        for secret in ("AuditOnly123", "PrivateTestData", "Alice", "1000000000", "SEER"):
            self.assertNotIn(secret, log)

    def test_bad_frame_and_unknown_command(self):
        with self.connect() as sock, sock.makefile("rb") as f:
            sock.sendall(b"SecretWord private\nbad\x00frame\n")
            self.assertEqual(f.readline(), b"ERR UNKNOWN_COMMAND\n")
            self.assertEqual(f.readline(), b"ERR BAD_FRAME\n")
            self.assertEqual(f.readline(), b"")
        log = self.log.read_text()
        self.assertIn("cmd=UNKNOWN result=ERR code=UNKNOWN_COMMAND", log)
        self.assertIn("event=DISCONNECT reason=BAD_FRAME", log)
        self.assertNotIn("SecretWord", log)

    def test_write_failure_keeps_server_alive(self):
        if not Path("/dev/full").exists():
            self.skipTest("Linux /dev/full only")
        proc = subprocess.Popen([SERVER, "0", "127.0.0.1", ":memory:"], cwd=self.root,
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                env=dict(os.environ, WW_LOG_FILE="/dev/full"))
        try:
            self.assertTrue(select.select([proc.stdout], [], [], 6)[0])
            port = int(proc.stdout.readline().rsplit(b":", 1)[1])
            with socket.create_connection(("127.0.0.1", port), timeout=5) as sock:
                sock.sendall(b"PING\n")
                with sock.makefile("rb") as f:
                    self.assertEqual(f.readline(), b"OK PONG\n")
        finally:
            proc.terminate()
            _, error = proc.communicate(timeout=5)
        self.assertEqual(error.count(b"Audit log write failed"), 1)


if __name__ == "__main__":
    unittest.main(verbosity=2)
