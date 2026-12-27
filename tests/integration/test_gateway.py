"""Use an isolated C server and an actual WebSocket handshake on random ports."""
import asyncio
import os
from pathlib import Path
import sys
import tempfile
import unittest

from aiohttp import WSMsgType, WSServerHandshakeError
from aiohttp.test_utils import TestClient, TestServer

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from gateway.bridge import create_app


class GatewayTests(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        env = dict(os.environ)
        env.pop("WW_DEMO_FAST", None)
        self.proc = await asyncio.create_subprocess_exec(
            str(ROOT/"bin/werewolf_server"), "0", "127.0.0.1", str(Path(tmp.name)/"test.db"),
            stdout=asyncio.subprocess.PIPE, env=env)
        self.addAsyncCleanup(self.stop_server)
        line = await asyncio.wait_for(self.proc.stdout.readline(), 5)
        self.assertTrue(line.startswith(b"Listening on "), line)
        self.client = TestClient(TestServer(create_app(int(line.rsplit(b":",1)[1]))))
        self.addAsyncCleanup(self.client.close)
        await self.client.start_server()
        self.origin = str(self.client.make_url("/")).rstrip("/")

    async def stop_server(self):
        if self.proc.returncode is None:
            self.proc.terminate()
            await asyncio.wait_for(self.proc.wait(), 5)

    async def connect(self):
        return await self.client.ws_connect("/ws", origin=self.origin)

    async def cmd(self, ws, command, expected):
        await ws.send_str(command)
        self.assertEqual(await ws.receive_str(timeout=10), expected)

    async def test_page_and_origin(self):
        response = await self.client.get("/check")
        self.assertIn("OK PONG", await response.text())
        for path in ("/src/server/main.c", "/runtime/accounts.db", "/gateway/bridge.py"):
            self.assertEqual((await self.client.get(path)).status, 404)
        for origin in (None, "http://example.org"):
            with self.assertRaises(WSServerHandshakeError) as exc:
                await self.client.ws_connect("/ws", origin=origin)
            self.assertEqual(exc.exception.status, 403)

    async def test_order_and_encoding(self):
        ws = await self.connect()
        commands = ["PING", "ECHO Sói và Dân làng", "ECHO "+"z"*1019, "WHOAMI", "QUIT"]
        for text in commands:
            await ws.send_str(text)
        for expected in ("OK PONG", "OK ECHO Sói và Dân làng", "OK ECHO "+"z"*1019,
                         "ERR NOT_AUTHENTICATED", "OK BYE"):
            self.assertEqual(await ws.receive_str(timeout=5), expected)
        self.assertEqual((await ws.receive(timeout=5)).type, WSMsgType.CLOSE)
        self.assertEqual(ws.close_code, 1000)

    async def test_isolation_and_cleanup(self):
        a, b = await asyncio.gather(self.connect(), self.connect())
        await self.cmd(a, "REGISTER Alice TestPass123!", "OK REGISTERED Alice")
        await self.cmd(a, "LOGIN Alice TestPass123!", "OK LOGGED_IN Alice")
        await self.cmd(a, "ROOM_CREATE 1", "OK ROOM 1")
        await self.cmd(b, "WHOAMI", "ERR NOT_AUTHENTICATED")
        await self.cmd(b, "LOGIN Alice TestPass123!", "ERR ACCOUNT_IN_USE")
        await a.close()
        for _ in range(10):
            await b.send_str("LOGIN Alice TestPass123!")
            reply = await b.receive_str(timeout=10)
            if reply == "OK LOGGED_IN Alice":
                break
            self.assertEqual(reply, "ERR ACCOUNT_IN_USE")
            await asyncio.sleep(.05)
        self.assertEqual(reply, "OK LOGGED_IN Alice")
        await self.cmd(b, "ROOM_LIST", "OK ROOMS")
        await b.close()

    async def test_six_websocket_players(self):
        clients = await asyncio.gather(*(self.connect() for _ in range(6)))
        for i, ws in enumerate(clients):
            await self.cmd(ws, f"REGISTER web{i} DemoPass123!", f"OK REGISTERED web{i}")
            await self.cmd(ws, f"LOGIN web{i} DemoPass123!", f"OK LOGGED_IN web{i}")
            await self.cmd(ws, "ROOM_CREATE 1" if i == 0 else "ROOM_JOIN 1", "OK ROOM 1")
        for ws in clients:
            await self.cmd(ws, "READY", "OK READY")
        await self.cmd(clients[0], "START", "OK GAME_STARTED")
        roles = []
        for ws in clients:
            await ws.send_str("ROLE")
            roles.append(await ws.receive_str(timeout=5))
            await self.cmd(ws, "STATE", "OK STATE 1 NIGHT 1 " +
                           " ".join(f"{n}:1:1" for n in range(1,7)))
        self.assertCountEqual(roles, ["OK ROLE "+r for r in
                             ("WOLF","SEER","WITCH","HUNTER","GUARD","VILLAGER")])
        await asyncio.gather(*(ws.close() for ws in clients))

    async def test_reject_invalid_frames(self):
        for payload, code in (("PING\nQUIT", 1008), (b"PING", 1003), ("é"*513, 1009)):
            ws = await self.connect()
            if isinstance(payload, bytes):
                await ws.send_bytes(payload)
            else:
                await ws.send_str(payload)
            self.assertEqual((await ws.receive(timeout=5)).type, WSMsgType.CLOSE)
            self.assertEqual(ws.close_code, code)

    async def test_backend_down(self):
        ws = await self.connect()
        await self.cmd(ws, "PING", "OK PONG")
        await self.stop_server()
        self.assertEqual((await ws.receive(timeout=5)).type, WSMsgType.CLOSE)
        self.assertEqual(ws.close_code, 1011)
        other = await self.connect()
        self.assertEqual(await other.receive_str(timeout=5), "ERR BACKEND_UNAVAILABLE")
        await other.close()


if __name__ == "__main__":
    unittest.main(verbosity=2)
