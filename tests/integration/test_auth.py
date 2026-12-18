"""Socket-level authentication, persistence and session cleanup."""
import contextlib
import pathlib
import select
import socket
import sqlite3
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


class AuthTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.db = pathlib.Path(self.tmp.name) / "accounts.db"
        self.server = None
        self.addCleanup(self.stop)
        self.start()

    def start(self):
        self.server = subprocess.Popen(
            [str(ROOT / "bin/werewolf_server"), "0", "127.0.0.1", str(self.db)],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
        )
        if not select.select([self.server.stdout], [], [], 5)[0]:
            self.fail("Server startup timeout")
        line = self.server.stdout.readline().strip()
        self.assertTrue(line.startswith("Listening on "), line)
        self.port = int(line.rsplit(":", 1)[1])

    def stop(self):
        if self.server is None:
            return
        if self.server.poll() is None:
            self.server.terminate()
        try:
            self.server.communicate(timeout=5)
        except subprocess.TimeoutExpired:
            self.server.kill()
            self.server.communicate()
        self.server = None

    @contextlib.contextmanager
    def client(self):
        with socket.create_connection(("127.0.0.1", self.port), timeout=10) as sock:
            with sock.makefile("rb") as stream:
                yield sock, stream

    def cmd(self, client, line, expected):
        sock, stream = client
        sock.sendall((line + "\n").encode())
        self.assertEqual(stream.readline().decode().strip(), expected)

    def test_register_login_logout(self):
        with self.client() as a, self.client() as b:
            self.cmd(a, "REGISTER Alice DemoPass123!", "OK REGISTERED Alice")
            self.cmd(b, "REGISTER Alice DemoPass123!", "ERR USER_EXISTS")
            self.cmd(a, "WHOAMI", "ERR NOT_AUTHENTICATED")
            self.cmd(a, "LOGIN Alice wrongpass", "ERR INVALID_CREDENTIALS")
            self.cmd(a, "LOGIN Ghost DemoPass123!", "ERR INVALID_CREDENTIALS")
            self.cmd(a, "LOGIN Alice DemoPass123!", "OK LOGGED_IN Alice")
            self.cmd(b, "LOGIN Alice DemoPass123!", "ERR ACCOUNT_IN_USE")
            self.cmd(b, "WHOAMI", "ERR NOT_AUTHENTICATED")
            self.cmd(a, "WHOAMI", "OK USER Alice")
            self.cmd(a, "LOGOUT", "OK LOGGED_OUT")
            self.cmd(b, "LOGIN Alice DemoPass123!", "OK LOGGED_IN Alice")
            self.cmd(b, "WHOAMI", "OK USER Alice")

    def test_disconnect_cleans_session(self):
        with self.client() as a:
            self.cmd(a, "REGISTER Alice DemoPass123!", "OK REGISTERED Alice")
            self.cmd(a, "LOGIN Alice DemoPass123!", "OK LOGGED_IN Alice")
            # Close the write side, wait for server EOF (session cleanup).
            a[0].shutdown(socket.SHUT_WR)
            self.assertEqual(a[1].readline(), b"")
        with self.client() as b:
            self.cmd(b, "LOGIN Alice DemoPass123!", "OK LOGGED_IN Alice")
            self.cmd(b, "QUIT", "OK BYE")
            self.assertEqual(b[1].readline(), b"")
        with self.client() as c:
            self.cmd(c, "LOGIN Alice DemoPass123!", "OK LOGGED_IN Alice")

    def test_persistence_and_salted_hashes(self):
        with self.client() as a:
            self.cmd(a, "REGISTER Alice DemoPass123!", "OK REGISTERED Alice")
            self.cmd(a, "REGISTER Bobby DemoPass123!", "OK REGISTERED Bobby")
        self.stop()
        with contextlib.closing(sqlite3.connect(self.db)) as db:
            rows = db.execute("SELECT username,salt,password_hash,rounds FROM accounts ORDER BY username").fetchall()
        self.assertEqual(len(rows), 2)
        self.assertEqual([len(row[1]) for row in rows], [16, 16])
        self.assertEqual([len(row[2]) for row in rows], [32, 32])
        self.assertNotEqual(rows[0][1], rows[1][1])
        self.assertNotEqual(rows[0][2], rows[1][2])
        self.assertEqual([row[3] for row in rows], [600000, 600000])
        self.assertNotIn(b"DemoPass123!", self.db.read_bytes())
        self.start()
        with self.client() as b:
            self.cmd(b, "LOGIN Alice DemoPass123!", "OK LOGGED_IN Alice")
            self.cmd(b, "WHOAMI", "OK USER Alice")

    def test_fragmentation_and_validation(self):
        with self.client() as a:
            self.cmd(a, "REGISTER A!ice DemoPass123!", "ERR INVALID_USERNAME")
            self.cmd(a, "REGISTER Alice tiny", "ERR INVALID_PASSWORD")
            self.cmd(a, "REGISTER Alice x y", "ERR INVALID_ARGUMENTS")
            self.cmd(a, "REGISTER Alice DemoPass123!", "OK REGISTERED Alice")
            a[0].sendall(b"LOG")
            a[0].sendall(b"IN Alice DemoPass123!\r\nWHOAMI\nLOGOUT\n")
            self.assertEqual(a[1].readline(), b"OK LOGGED_IN Alice\n")
            self.assertEqual(a[1].readline(), b"OK USER Alice\n")
            self.assertEqual(a[1].readline(), b"OK LOGGED_OUT\n")


if __name__ == "__main__":
    unittest.main(verbosity=2)
