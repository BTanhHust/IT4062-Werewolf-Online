"""Exercise real TCP sockets and the CLI against a local ephemeral-port server."""
import contextlib
import pathlib
import select
import socket
import subprocess
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


class NetworkTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.server = subprocess.Popen(
            [str(ROOT / "bin/werewolf_server"), "0", "127.0.0.1", ":memory:"],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
        try:
            if not select.select([cls.server.stdout], [], [], 5)[0]:
                raise RuntimeError("Server did not become ready")
            line = cls.server.stdout.readline().strip()
            if not line.startswith("Listening on "):
                raise RuntimeError(f"Unexpected startup: {line!r}")
            cls.port = int(line.rsplit(":", 1)[1])
        except Exception:
            cls.tearDownClass()
            raise

    @classmethod
    def tearDownClass(cls):
        if cls.server.poll() is None:
            cls.server.terminate()
        try:
            cls.server.communicate(timeout=3)
        except subprocess.TimeoutExpired:
            cls.server.kill()
            cls.server.communicate()

    @contextlib.contextmanager
    def connect(self):
        with socket.create_connection(("127.0.0.1", self.port), timeout=3) as sock:
            with sock.makefile("rb") as stream:
                yield sock, stream

    def test_fragmented_and_pipelined(self):
        with self.connect() as (sock, stream):
            sock.sendall(b"PI")
            sock.sendall(b"NG\r")
            sock.sendall(b"\nECHO hello\nPING\n")
            self.assertEqual(stream.readline(), b"OK PONG\n")
            self.assertEqual(stream.readline(), b"OK ECHO hello\n")
            self.assertEqual(stream.readline(), b"OK PONG\n")

    def test_unknown_empty_and_help(self):
        with self.connect() as (sock, stream):
            sock.sendall(b"\nNOT_A_COMMAND\nHELP\n")
            self.assertEqual(stream.readline(), b"ERR EMPTY_COMMAND\n")
            self.assertEqual(stream.readline(), b"ERR UNKNOWN_COMMAND\n")
            self.assertEqual(stream.readline(), b"OK COMMANDS PING ECHO HELP QUIT REGISTER LOGIN LOGOUT WHOAMI ROOM_CREATE ROOM_JOIN ROOM_LEAVE ROOM_LIST ROOM_INFO ROOM_MODE READY UNREADY START ROLE STATE NIGHT_INFO RESULT WOLF_TARGET SEER_CHECK GUARD_TARGET WITCH_SAVE WITCH_POISON HUNTER_SHOT WITCH_INFO WOLF_TEAM VOTE CHAT CHAT_READ WOLF_CHAT WOLF_READ TIMER ROSTER REVEAL REMATCH SOLO SOLO_NEXT SOLO_CLOCK BALLOT SOLO_ROLE\n")

    def test_quit_stops_pipeline(self):
        with self.connect() as (sock, stream):
            sock.sendall(b"QUIT\nPING\n")
            self.assertEqual(stream.readline(), b"OK BYE\n")
            self.assertEqual(stream.readline(), b"")

    def test_invalid_frames(self):
        for payload in [b"x" * 1025 + b"\n", b"PING\x00\n", b"PI\rNG\n"]:
            with self.subTest(payload=payload[:20]), self.connect() as (sock, stream):
                sock.sendall(payload)
                self.assertEqual(stream.readline(), b"ERR BAD_FRAME\n")
                self.assertEqual(stream.readline(), b"")

    def test_maximum_frame(self):
        content = b"x" * (1024 - len(b"ECHO "))
        with self.connect() as (sock, stream):
            sock.sendall(b"ECHO " + content + b"\r\n")
            self.assertEqual(stream.readline(), b"OK ECHO " + content + b"\n")

    def test_half_close(self):
        with self.connect() as (sock, stream):
            sock.sendall(b"PING\nECHO abc\n")
            sock.shutdown(socket.SHUT_WR)
            self.assertEqual(stream.readline(), b"OK PONG\n")
            self.assertEqual(stream.readline(), b"OK ECHO abc\n")
            self.assertEqual(stream.readline(), b"")

    def test_client_independence(self):
        with self.connect() as (a, ar), self.connect() as (b, br):
            a.sendall(b"PI")
            b.sendall(b"PING\n")
            self.assertEqual(br.readline(), b"OK PONG\n")
            a.sendall(b"NG\n")
            self.assertEqual(ar.readline(), b"OK PONG\n")

    def test_100_concurrent_connections(self):
        # All sockets remain open for the entire round; no artificial sleeps.
        with contextlib.ExitStack() as stack:
            clients = [stack.enter_context(self.connect()) for _ in range(100)]
            for i, (sock, _) in enumerate(clients):
                sock.sendall(f"ECHO client-{i}\nPING\n".encode())
            for i, (_, stream) in enumerate(clients):
                self.assertEqual(stream.readline(), f"OK ECHO client-{i}\n".encode())
                self.assertEqual(stream.readline(), b"OK PONG\n")

    def test_abrupt_disconnect_does_not_kill_server(self):
        with self.connect() as (sock, _):
            sock.sendall(b"ECHO abandoned")
        with self.connect() as (sock, stream):
            sock.sendall(b"PING\n")
            self.assertEqual(stream.readline(), b"OK PONG\n")

    def test_cli(self):
        result = subprocess.run(
            [str(ROOT / "bin/werewolf_client"), "127.0.0.1", str(self.port)],
            input=b"PING\nECHO hello from cli\nQUIT\n",
            capture_output=True,
            timeout=5,
            check=True,
        )
        self.assertEqual(result.stdout, b"OK PONG\nOK ECHO hello from cli\nOK BYE\n")


if __name__ == "__main__":
    unittest.main(verbosity=2)
