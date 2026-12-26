"""Socket-level lobby tests."""
import unittest
import socket
import time
import os
from unittest.mock import patch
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

    def test_night_skills(self):
        self.stop()
        with patch.dict(os.environ, {"WW_DEMO_FAST": "1"}):
            self.start()
        with ExitStack() as stack:
            clients = [stack.enter_context(self.client()) for _ in range(6)]
            for i, c in enumerate(clients):
                self.login(c, f"night{i}")
                self.cmd(c, "ROOM_CREATE 1" if i == 0 else "ROOM_JOIN 1", "OK ROOM 1")
            for c in clients:
                self.cmd(c, "READY", "OK READY")
            self.cmd(clients[0], "START", "OK GAME_STARTED")
            by_role = {}
            # Accounts from a fresh database are numbered 1-6.
            for i, c in enumerate(clients, 1):
                c[0].sendall(b"ROLE\n")
                by_role[c[1].readline().decode().split()[2]] = (i, c)
            w, wolf = by_role["WOLF"]
            v, villager = by_role["VILLAGER"]
            _, seer = by_role["SEER"]
            _, witch = by_role["WITCH"]
            _, guard = by_role["GUARD"]
            self.cmd(wolf, "WOLF_TEAM", f"OK WOLF_TEAM {w}")
            self.cmd(villager, "WOLF_TEAM", "ERR WRONG_ROLE")
            self.cmd(wolf, f"WOLF_TARGET {v}", "OK SKILL_ACCEPTED")
            self.cmd(seer, f"SEER_CHECK {w}", "OK SEER WOLF")
            self.cmd(seer, f"SEER_CHECK {v}", "ERR ALREADY_USED")
            self.cmd(guard, f"GUARD_TARGET {v}", "OK SKILL_ACCEPTED")
            end = time.monotonic() + 6
            while time.monotonic() < end:
                witch[0].sendall(b"WITCH_INFO\n")
                result = witch[1].readline().decode().strip()
                if result.startswith("OK WITCH_INFO"):
                    break
                self.assertEqual(result, "ERR WRONG_STAGE")
                time.sleep(0.05)
            self.assertEqual(result, f"OK WITCH_INFO {v} 1 1")
            self.cmd(villager, "WITCH_INFO", "ERR WRONG_ROLE")
            self.cmd(witch, "WITCH_SAVE", "OK SKILL_ACCEPTED")
            self.cmd(witch, f"WITCH_POISON {w}", "OK SKILL_ACCEPTED")
            # No poll from any clients while the timer expires.
            time.sleep(2.2)
            self.cmd(villager, "RESULT", "OK RESULT VILLAGE")
            villager[0].sendall(b"STATE\n")
            state = villager[1].readline().decode().split()
            self.assertEqual(state[:5], ["OK", "STATE", "1", "GAME_OVER", "1"])
            self.assertIn(f"{w}:0:1", state)
            self.assertIn(f"{v}:1:1", state)
            self.assertNotIn("WOLF", state)

    def request(self, c, line):
        c[0].sendall((line + "\n").encode())
        return c[1].readline().decode().rstrip("\n")

    def wait_phase(self, c, phase, round_no):
        deadline = time.monotonic() + 12
        while time.monotonic() < deadline:
            state = self.request(c, "STATE").split()
            if state[3:5] == [phase, str(round_no)]:
                return state
            time.sleep(0.05)
        self.fail(f"Expected {phase} round {round_no}, got {state}")

    def test_day_cycle_and_rematch(self):
        self.stop()
        with patch.dict(os.environ, {"WW_DEMO_FAST": "1"}):
            self.start()
        with ExitStack() as stack:
            clients = [stack.enter_context(self.client()) for _ in range(6)]
            for i, c in enumerate(clients):
                self.login(c, f"daily{i}")
                self.cmd(c, "ROOM_CREATE 1" if i == 0 else "ROOM_JOIN 1", "OK ROOM 1")
            for c in clients:
                self.cmd(c, "READY", "OK READY")
            host = clients[0]
            self.cmd(host, "START", "OK GAME_STARTED")
            roles = [self.request(c, "ROLE").split()[2] for c in clients]
            w, h = roles.index("WOLF")+1, roles.index("HUNTER")+1
            wolf, hunter = clients[w-1], clients[h-1]
            self.cmd(host, "REVEAL", "ERR WRONG_PHASE")
            self.cmd(wolf, "WOLF_CHAT secret", "OK SENT 1")
            self.cmd(hunter, "WOLF_READ 0", "ERR WRONG_ROLE")
            self.cmd(wolf, "WOLF_READ 0", f"OK MESSAGE 1 1 {w} secret")
            self.wait_phase(host, "DAY_DISCUSSION", 1)
            self.cmd(hunter, "CHAT_READ 0", "OK EMPTY")
            self.cmd(hunter, "CHAT Chào mọi người", "OK SENT 1")
            self.cmd(wolf, "CHAT_READ 0", f"OK MESSAGE 1 1 {h} Chào mọi người")
            self.cmd(wolf, f"VOTE {h}", "ERR WRONG_PHASE")
            self.wait_phase(host, "DAY_VOTE", 1)
            self.cmd(wolf, f"VOTE {h}", "OK VOTED")
            self.cmd(hunter, f"VOTE {w}", "OK VOTED")
            state = self.wait_phase(host, "NIGHT", 2)
            self.assertTrue(all(x.endswith(":1:1") for x in state[5:]))
            self.wait_phase(host, "DAY_VOTE", 2)
            self.cmd(wolf, f"VOTE {h}", "OK VOTED")
            self.wait_phase(host, "DAY_HUNTER", 2)
            self.cmd(hunter, f"HUNTER_SHOT {w}", "OK SKILL_ACCEPTED")
            state = self.wait_phase(host, "GAME_OVER", 2)
            self.assertIn(f"{w}:0:1", state)
            self.assertIn(f"{h}:0:1", state)
            self.cmd(host, "RESULT", "OK RESULT VILLAGE")
            self.cmd(host, "REVEAL", "OK REVEAL " + " ".join(
                f"{i}:{role}" for i, role in enumerate(roles, 1)))
            self.cmd(clients[1], "REMATCH", "ERR NOT_HOST")
            self.cmd(host, "REMATCH", "OK LOBBY")
            self.cmd(host, "START", "ERR NOT_ALL_READY")
            for c in clients:
                self.cmd(c, "READY", "OK READY")
            self.cmd(host, "START", "OK GAME_STARTED")
            self.cmd(host, "CHAT_READ 0", "OK EMPTY")
            self.cmd(host, "REVEAL", "ERR WRONG_PHASE")


if __name__ == "__main__":
    unittest.main(verbosity=2)
