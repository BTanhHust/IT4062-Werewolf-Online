"""Protocol boundary tests without live sockets."""
import asyncio
from pathlib import Path
import sys
import unittest
from unittest.mock import AsyncMock, Mock

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from gateway import bridge


class FrameTests(unittest.TestCase):
    def test_origin(self):
        for host in ("localhost:8080", "127.0.0.1:8000", "localhost"):
            self.assertTrue(bridge.valid_origin(host, ["http://" + host]))
        for host in ("", "localhost:", "127.0.0.1:0", "localhost:80000",
                     "localhost:bad", "example.org", "localhost.evil:8080"):
            self.assertFalse(bridge.valid_origin(host, ["http://" + host]))
        for origins in ([], ["null"], ["http://localhost:8080"]*2,
                        ["http://127.0.0.1:8080"], ["http://localhost:8081"]):
            self.assertFalse(bridge.valid_origin("localhost:8080", origins))

    def test_framing_and_byte_limit(self):
        self.assertEqual(bridge.command_frame("ECHO chào"), "ECHO chào\n".encode())
        self.assertEqual(bridge.command_frame(""), b"\n")
        self.assertEqual(bridge.command_frame("\t"), b"\t\n")
        self.assertEqual(bridge.command_frame("é"*512), ("é"*512+"\n").encode())
        with self.assertRaises(OverflowError):
            bridge.command_frame("é"*513)
        for text in ("PING\nQUIT", "X\r", "\0", "\x7f", "\x01"):
            with self.assertRaises(ValueError):
                bridge.command_frame(text)

    def test_reply(self):
        self.assertEqual(bridge.reply_text(b"OK ECHO a  \n"), "OK ECHO a  ")
        for line in (b"unexpected eof", b"X"*1056+b"\n", b"\xff\n"):
            with self.assertRaises(ValueError):
                bridge.reply_text(line)


class PumpTests(unittest.IsolatedAsyncioTestCase):
    async def test_server_shutdown(self):
        for data, code in ((b"",1011), (b"ERR SERVER_FULL\n",1013), (b"OK BYE\n",1000)):
            reader = asyncio.StreamReader()
            reader.feed_data(data)
            reader.feed_eof()
            ws = AsyncMock()
            self.assertEqual(await bridge.to_browser(ws, reader), code)
            if data:
                ws.send_str.assert_awaited_once_with(data.decode().rstrip("\n"))

    async def test_client_frames(self):
        async def frames(kind, data):
            yield Mock(type=kind, data=data)

        for kind, data, code in [(bridge.WSMsgType.BINARY,b"PING",1003),
                                 (bridge.WSMsgType.TEXT,"PING\nQUIT",1008),
                                 (bridge.WSMsgType.TEXT,"a"*1025,1009),
                                 (bridge.WSMsgType.TEXT,"PING",1000)]:
            writer = Mock(drain=AsyncMock())
            self.assertEqual(await bridge.to_server(frames(kind, data), writer), code)
            if code == 1000:
                writer.write.assert_called_once_with(b"PING\n")
                writer.drain.assert_awaited_once()
            else:
                writer.write.assert_not_called()


if __name__ == "__main__":
    unittest.main(verbosity=2)
