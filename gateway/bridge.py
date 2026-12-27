"""One browser WebSocket corresponds to exactly one Werewolf TCP session."""
import argparse
import asyncio
from contextlib import suppress
from pathlib import Path

from aiohttp import WSMsgType, web

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "web"
MAX_COMMAND = 1024
MAX_REPLY = 1056
TIMEOUT = 8


def valid_origin(host, origins):
    """Only accept a browser page served by this local gateway."""
    if not host or len(origins) != 1:
        return False
    name, sep, port = host.partition(":")
    if name not in ("localhost", "127.0.0.1"):
        return False
    if sep and (not port.isascii() or not port.isdigit() or len(port) > 5
                or not 1 <= int(port) <= 65535):
        return False
    return origins[0] == "http://" + host


def command_frame(text):
    data = text.encode("utf-8")
    if len(data) > MAX_COMMAND:
        raise OverflowError
    if any((b < 32 and b != 9) or b == 127 for b in data):
        raise ValueError
    return data + b"\n"


def reply_text(line):
    if not line.endswith(b"\n") or len(line) > MAX_REPLY:
        raise ValueError
    return line[:-1].decode("utf-8")


async def to_server(ws, writer):
    async for msg in ws:
        if msg.type != WSMsgType.TEXT:
            return 1003
        try:
            frame = command_frame(msg.data)
        except OverflowError:
            return 1009
        except ValueError:
            return 1008
        writer.write(frame)
        await asyncio.wait_for(writer.drain(), TIMEOUT)
    return 1000


async def to_browser(ws, reader):
    while True:
        line = await reader.readline()
        if not line:
            return 1011
        text = reply_text(line)
        await asyncio.wait_for(ws.send_str(text), TIMEOUT)
        if text == "OK BYE":
            return 1000
        if text == "ERR SERVER_FULL":
            return 1013


async def relay(ws, reader, writer):
    tasks = [asyncio.create_task(to_server(ws, writer)),
             asyncio.create_task(to_browser(ws, reader))]
    try:
        done, _ = await asyncio.wait(tasks, return_when=asyncio.FIRST_COMPLETED)
        return next(iter(done)).result()
    finally:
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)


def create_app(tcp_port=5555):
    app = web.Application()
    sockets = set()

    async def websocket(request):
        if not valid_origin(request.headers.get("Host"), request.headers.getall("Origin", [])):
            raise web.HTTPForbidden()
        ws = web.WebSocketResponse(heartbeat=20, max_msg_size=MAX_COMMAND + 1,
                                   compress=False, timeout=3)
        await ws.prepare(request)
        sockets.add(ws)
        writer = None
        code = 1011
        try:
            try:
                reader, writer = await asyncio.wait_for(
                    asyncio.open_connection("127.0.0.1", tcp_port, limit=MAX_REPLY), 3)
            except (OSError, asyncio.TimeoutError):
                await ws.send_str("ERR BACKEND_UNAVAILABLE")
            else:
                code = await relay(ws, reader, writer)
        except (OSError, asyncio.TimeoutError, ValueError):
            # No command text in logs. LOGIN and REGISTER include passwords.
            code = 1011
        finally:
            sockets.discard(ws)
            if writer is not None:
                writer.close()
                with suppress(OSError, asyncio.TimeoutError):
                    await asyncio.wait_for(writer.wait_closed(), 2)
            await ws.close(code=code)
        return ws

    async def shutdown(_app):
        await asyncio.gather(*(ws.close(code=1001) for ws in tuple(sockets)),
                             return_exceptions=True)

    async def index(request):
        page = WEB / "index.html"
        if request.path == "/check" or not page.is_file():
            page = ROOT / "gateway" / "check.html"
        return web.FileResponse(page, headers={"Cache-Control": "no-store"})

    app.on_shutdown.append(shutdown)
    app.router.add_get("/ws", websocket)
    app.router.add_get("/", index)
    app.router.add_get("/check", index)
    app.router.add_static("/assets/", WEB / "assets", show_index=False)
    return app


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8080)
    parser.add_argument("--tcp-port", type=int, default=5555)
    args = parser.parse_args()
    if not all(1 <= p <= 65535 for p in (args.port, args.tcp_port)):
        parser.error("Ports must be between 1 and 65535")
    web.run_app(create_app(args.tcp_port), host="127.0.0.1", port=args.port, access_log=None)


if __name__ == "__main__":
    main()
