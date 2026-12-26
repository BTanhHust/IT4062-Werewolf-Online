"""Socket-level lobby tests."""
import unittest
import socket
from contextlib import ExitStack
import test_auth

class RoomTests(unittest.TestCase):
    setUp = test_auth.AuthTests.setUp
    start = test_auth.AuthTests.start
    stop = test_auth.AuthTests.stop
    client = test_auth.AuthTests.client
    cmd = test_auth.AuthTests.cmd

    def login(self, c, name):
        self.cmd(c, f"REGISTER {name} DemoPass123!", f"OK REGISTERED {name}")
        self.cmd(c, f"LOGIN {name} DemoPass123!", f"OK LOGGED_IN {name}")

    def test_lifecycle(self):
        with self.client() as a, self.client() as b:
            self.cmd(a, "ROOM_LIST", "ERR NOT_AUTHENTICATED")
            self.login(a, "Alice")
            self.login(b, "Bobby")
            self.cmd(a, "ROOM_CREATE 1", "OK ROOM 1")
            self.cmd(a, "READY", "OK READY")
            self.cmd(b, "ROOM_JOIN 1", "OK ROOM 1")
            self.cmd(a, "ROOM_INFO", "OK ROOM_INFO 1 1 2 Alice:1:0 Bobby:0:0")
            self.cmd(b, "START", "ERR NOT_HOST")
            self.cmd(a, "LOGOUT", "OK LOGGED_OUT")
            self.cmd(b, "ROOM_INFO", "OK ROOM_INFO 1 1 1 Bobby:1:0")
            self.cmd(b, "ROOM_LEAVE", "OK LEFT_ROOM")
            self.cmd(b, "ROOM_LIST", "OK ROOMS")

    def test_start_and_disconnect(self):
        with ExitStack() as stack:
            clients = [stack.enter_context(self.client()) for _ in range(6)]
            for i, c in enumerate(clients):
                self.login(c, f"user{i}")
                self.cmd(c, "ROOM_CREATE 1" if i == 0 else "ROOM_JOIN 1", "OK ROOM 1")
            self.cmd(clients[0], "START", "ERR NOT_ALL_READY")
            for c in clients:
                self.cmd(c, "READY", "OK READY")
            self.cmd(clients[0], "START", "OK GAME_STARTED")
            roles = []
            for c in clients:
                c[0].sendall(b"ROLE\n")
                response = c[1].readline().decode().strip()
                self.assertTrue(response.startswith("OK ROLE "), response)
                roles.append(response.split()[2])
            self.assertCountEqual(roles, ["WOLF", "SEER", "WITCH", "HUNTER", "GUARD", "VILLAGER"])
            public = "OK STATE 1 NIGHT 1 " + " ".join(f"{i}:1:1" for i in range(1, 7))
            for c in clients:
                self.cmd(c, "STATE", public)
            with self.client() as outsider:
                self.cmd(outsider, "ROLE", "ERR NOT_AUTHENTICATED")
                self.login(outsider, "outsider")
                self.cmd(outsider, "ROOM_JOIN 1", "ERR GAME_IN_PROGRESS")
                self.cmd(outsider, "STATE", "ERR NOT_IN_ROOM")
                self.cmd(outsider, "ROLE", "ERR NOT_IN_ROOM")
            clients[0][0].shutdown(socket.SHUT_WR)
            self.assertEqual(clients[0][1].readline(), b"")
            self.cmd(clients[1], "START", "ERR GAME_IN_PROGRESS")
            self.cmd(clients[1], "STATE", public.replace("1:1:1 ", "1:1:0 ", 1))
            self.cmd(clients[1], "ROOM_LIST", "OK ROOMS 1:1:5")

if __name__ == "__main__":
    unittest.main(verbosity=2)
