"""Run the M6 static asset checks and a six-player game on two temporary ports."""
import asyncio
import os
from pathlib import Path
import sys
import tempfile
import unittest

from aiohttp.test_utils import TestClient, TestServer

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from gateway.bridge import create_app


class WebTests(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.proc = await asyncio.create_subprocess_exec(
            str(ROOT / "bin/werewolf_server"), "0", "127.0.0.1", str(Path(tmp.name) / "demo.db"),
            stdout=asyncio.subprocess.PIPE, env=dict(os.environ, WW_DEMO_FAST="1"))
        self.addAsyncCleanup(self.stop)
        line = await asyncio.wait_for(self.proc.stdout.readline(), 5)
        self.assertTrue(line.startswith(b"Listening on "), line)
        self.client = TestClient(TestServer(create_app(int(line.rsplit(b":", 1)[1]))))
        self.addAsyncCleanup(self.client.close)
        await self.client.start_server()
        self.origin = str(self.client.make_url("/")).rstrip("/")

    async def stop(self):
        if self.proc.returncode is None:
            self.proc.terminate()
            await asyncio.wait_for(self.proc.wait(), 5)

    async def test_files(self):
        page = await (await self.client.get("/")).text()
        self.assertIn("Làng Trăng Đỏ", page)
        self.assertIn('/assets/js/app.js', page)
        self.assertIn('/assets/css/moon.css', page)
        for name in ("css/moon.css", "js/app.js", "js/link.js", "js/play.js",
                     "images/village.webp", "images/roles.webp"):
            res = await self.client.get("/assets/" + name)
            self.assertEqual(res.status, 200)
            self.assertEqual(await res.read(), (ROOT / "web/assets" / name).read_bytes())
            if name.endswith(".js"):
                self.assertIn("javascript", res.content_type)

    async def request(self, ws, text):
        await ws.send_str(text)
        return await ws.receive_str(timeout=8)

    async def expect(self, ws, text, expected):
        self.assertEqual(await self.request(ws, text), expected, text.split()[0])

    async def wait_for(self, ws, cmd, phase):
        for _ in range(150):
            reply = await self.request(ws, cmd)
            if phase in reply.split():
                return reply
            await asyncio.sleep(.05)
        self.fail(f"Timeout waiting for {phase}, last reply {reply}")

    async def test_solo(self):
        ws = await self.client.ws_connect("/ws", origin=self.origin)
        self.addAsyncCleanup(ws.close)
        observer = await self.client.ws_connect("/ws", origin=self.origin)
        self.addAsyncCleanup(observer.close)
        for client, name in [(ws, "Solo"), (observer, "Other")]:
            await self.expect(client, f"REGISTER {name} DemoPass123!", f"OK REGISTERED {name}")
            await self.expect(client, f"LOGIN {name} DemoPass123!", f"OK LOGGED_IN {name}")
        await self.expect(ws, "SOLO 1", "OK ROOM 1")
        await self.expect(observer, "ROOM_LIST", "OK ROOMS")
        await self.expect(observer, "ROOM_JOIN 1", "ERR ROOM_NOT_FOUND")
        await self.expect(observer, "ROOM_CREATE 2", "OK ROOM 2")
        await self.expect(observer, "SOLO_NEXT 1-ACTIONS", "ERR SOLO_ONLY")
        await self.expect(observer, "SOLO_CLOCK MANUAL", "ERR SOLO_ONLY")
        await self.expect(observer, "SOLO_ROLE SEER", "ERR SOLO_ONLY")
        for mode, count in [(1, 6), (2, 8), (3, 10)]:
            await self.expect(ws, f"ROOM_MODE {mode}", "OK MODE_CHANGED")
            info = (await self.request(ws, "ROOM_INFO")).split()
            self.assertEqual(info[2:6], ["1", str(mode), str(count), "Solo:1:1"])
            self.assertEqual(len(info[6:]), count-1)
            self.assertTrue(all(bot.endswith(".bot:0:1") for bot in info[6:]))
            clock = "AUTO" if mode == 1 else "MANUAL"
            await self.expect(ws, "SOLO_CLOCK " + clock, "OK CLOCK_SET")
            await self.expect(ws, "SOLO_ROLE " + ("SEER" if mode == 2 else "NONE"), "OK ROLE_SET")
            await self.expect(ws, "START", "OK GAME_STARTED")
            if mode == 2:
                await asyncio.sleep(2.8)
                await self.expect(ws, "NIGHT_INFO", "OK NIGHT_INFO ACTIONS 0")
                await self.expect(ws, "ROLE", "OK ROLE SEER")
                target = (await self.request(ws, "ROSTER")).split()[3].split(":")[0]
                peek = await self.request(ws, f"SEER_CHECK {target}")
                self.assertIn(peek, ("OK SEER WOLF", "OK SEER VILLAGE"))
                await self.expect(ws, f"SEER_CHECK {target}", "ERR ALREADY_USED")
                await self.expect(ws, "CHAT_READ 0", "OK EMPTY")
            await self.expect(ws, "REVEAL", "ERR WRONG_PHASE")
            role = (await self.request(ws, "ROLE")).split()[2]
            pack = (await self.request(ws, "WOLF_TEAM")).split()[2:] if role == "WOLF" else []
            if mode == 1:
                await self.wait_for(ws, "NIGHT_INFO", "WITCH")
                await self.expect(ws, "SOLO_NEXT 1-ACTIONS", "ERR WRONG_STAGE")
            for _ in range(150):
                state = (await self.request(ws, "STATE")).split()
                phase, day = state[3:5]
                alive = [p.split(":")[0] for p in state[5:] if p.endswith(":1:1")]
                if phase == "GAME_OVER":
                    break
                step = phase
                if phase == "NIGHT":
                    step = (await self.request(ws, "NIGHT_INFO")).split()[2]
                    if step == "ACTIONS" and "1" in alive and pack:
                        target = next(x for x in alive if x not in pack)
                        await self.expect(ws, f"WOLF_TARGET {target}", "OK SKILL_ACCEPTED")
                if phase == "DAY_DISCUSSION":
                    self.assertTrue((await self.request(ws, "CHAT_READ 0")).startswith("OK MESSAGE "))
                await self.expect(ws, f"SOLO_NEXT {day}-{step}", "OK ADVANCED")
            else:
                self.fail("Solo did not finish")
            self.assertIn(await self.request(ws, "RESULT"), ("OK RESULT VILLAGE", "OK RESULT WOLVES"))
            reveal = (await self.request(ws, "REVEAL")).split()[2:]
            self.assertEqual(sum(x.endswith(":WOLF") for x in reveal), mode)
            self.assertEqual(len(reveal), count)
            await self.expect(ws, "REMATCH", "OK LOBBY")
            await self.expect(ws, "STATE", "ERR GAME_NOT_STARTED")
        await self.expect(ws, "ROOM_LEAVE", "OK LEFT_ROOM")
        await self.expect(ws, "ROOM_JOIN 2", "OK ROOM 2")
        await self.expect(observer, "ROOM_INFO", "OK ROOM_INFO 2 2 2 Other:1:0 Solo:0:0")

    async def test_game_and_rematch(self):
        group = []
        for i in range(6):
            ws = await self.client.ws_connect("/ws", origin=self.origin)
            group.append(ws)
            self.addAsyncCleanup(ws.close)
            await self.expect(ws, f"REGISTER demo{i} LocalTest123!", f"OK REGISTERED demo{i}")
            await self.expect(ws, f"LOGIN demo{i} LocalTest123!", f"OK LOGGED_IN demo{i}")
            await self.expect(ws, "ROOM_JOIN 1" if i else "ROOM_CREATE 1", "OK ROOM 1")
        host = group[0]
        for ws in group:
            await self.expect(ws, "READY", "OK READY")
        await self.expect(host, "START", "OK GAME_STARTED")
        roles = [(await self.request(ws, "ROLE")).split()[2] for ws in group]
        wolf = roles.index("WOLF") + 1
        villager = roles.index("VILLAGER") + 1
        seer = group[roles.index("SEER")]
        witch = group[roles.index("WITCH")]
        await self.expect(host, "REVEAL", "ERR WRONG_PHASE")
        await self.expect(group[wolf-1], "WOLF_CHAT riêng", "OK SENT 1")
        await self.expect(seer, "WOLF_READ 0", "ERR WRONG_ROLE")
        await self.expect(seer, f"SEER_CHECK {wolf}", "OK SEER WOLF")
        await self.expect(seer, f"SEER_CHECK {villager}", "ERR ALREADY_USED")
        await self.expect(witch, f"SEER_CHECK {wolf}", "ERR WRONG_ROLE")
        await self.expect(group[wolf-1], f"WOLF_TARGET {villager}", "OK SKILL_ACCEPTED")
        await self.wait_for(witch, "NIGHT_INFO", "WITCH")
        await self.expect(witch, "WITCH_INFO", f"OK WITCH_INFO {villager} 1 1")
        await self.expect(witch, "WITCH_SAVE", "OK SKILL_ACCEPTED")
        await self.wait_for(host, "STATE", "DAY_DISCUSSION")
        await self.expect(host, "CHAT Chào cả làng!", "OK SENT 1")
        await self.expect(group[1], "CHAT_READ 0", "OK MESSAGE 1 1 1 Chào cả làng!")
        await self.wait_for(host, "STATE", "DAY_VOTE")
        await self.expect(seer, f"VOTE {villager}", "OK VOTED")
        await self.expect(seer, "BALLOT", f"OK BALLOT 1 6 {villager} 0 0")
        await self.expect(seer, f"VOTE {wolf}", "OK VOTED")
        await self.expect(seer, "BALLOT", f"OK BALLOT 1 6 {wolf} 0 0")
        await self.expect(witch, "BALLOT", "OK BALLOT 1 6 0 0 0")
        await self.wait_for(host, "STATE", "GAME_OVER")
        await self.expect(host, "RESULT", "OK RESULT VILLAGE")
        await self.expect(witch, "BALLOT", f"OK BALLOT 0 0 0 1 {wolf} {wolf}:1")
        reveal = "OK REVEAL " + " ".join(f"{i}:{r}" for i, r in enumerate(roles, 1))
        for ws in group:
            await self.expect(ws, "REVEAL", reveal)
        await self.expect(group[1], "REMATCH", "ERR NOT_HOST")
        await self.expect(host, "REMATCH", "OK LOBBY")
        await self.expect(host, "START", "ERR NOT_ALL_READY")
        for ws in group:
            await self.expect(ws, "STATE", "ERR GAME_NOT_STARTED")


if __name__ == "__main__":
    unittest.main(verbosity=2)
