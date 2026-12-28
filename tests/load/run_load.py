"""Loopback benchmark. Every scenario owns its server, accounts and log."""
import argparse
import asyncio
from collections import Counter
from contextlib import AsyncExitStack, asynccontextmanager
from datetime import datetime, timezone
from math import ceil
import os
from pathlib import Path
import platform
import sys
import tempfile
from time import perf_counter

import aiohttp
from aiohttp.test_utils import TestServer

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from gateway.bridge import create_app
from report import write_report

TIMEOUT = 8
LIMIT = 128
LOOPBACK = "127.0.0.1"


@asynccontextmanager
async def local_server():
    """Port 0 asks the OS for a free port. Never dial a user-supplied host."""
    with tempfile.TemporaryDirectory(prefix="ww-load-") as tmp:
        env = os.environ.copy()
        for key in ("WW_LOG_FILE", "WW_DEMO_FAST"):
            env.pop(key, None)
        proc = await asyncio.create_subprocess_exec(
            str(ROOT / "bin" / "werewolf_server"), "0", LOOPBACK, cwd=tmp,
            stdout=asyncio.subprocess.PIPE, env=env)
        try:
            line = await asyncio.wait_for(proc.stdout.readline(), TIMEOUT)
            if not line.startswith(b"Listening on 127.0.0.1:"):
                raise RuntimeError("Server startup failed")
            yield int(line.rsplit(b":", 1)[1])
            if proc.returncode is not None:
                raise RuntimeError("Server exited during measurement")
        finally:
            if proc.returncode is None:
                proc.terminate()
                try:
                    await asyncio.wait_for(proc.wait(), 5)
                except asyncio.TimeoutError:
                    proc.kill()
                    await proc.wait()
                    raise
        if proc.returncode:
            raise RuntimeError("Server shutdown failed")
        with (Path(tmp) / "runtime/server.log").open() as log:
            if not any("event=SERVER_STOP" in line for line in log):
                raise RuntimeError("Missing final audit event")


def verify(actual, expected):
    if actual != expected:
        # Never print a login command or private payload, including on error.
        raise ValueError("Unexpected response")


async def tcp_session(port, stack):
    reader, writer = await asyncio.wait_for(asyncio.open_connection(LOOPBACK, port), TIMEOUT)
    stack.callback(writer.close)

    async def exchange(command):
        writer.write((command + "\n").encode())
        await writer.drain()
        line = await reader.readline()
        if not line.endswith(b"\n"):
            raise ConnectionError("Incomplete response")
        return line[:-1].decode()

    return exchange


async def setup_tcp(port, n, stack):
    sessions = []
    for i in range(n):
        exchange = await tcp_session(port, stack)
        await check(exchange, "PING", "OK PONG")
        sessions.append((exchange, [("PING", "OK PONG"),
                                    (f"ECHO client-{i}", f"OK ECHO client-{i}")]))
    return sessions


async def check(exchange, command, expected):
    verify(await asyncio.wait_for(exchange(command), TIMEOUT), expected)


def web_exchange(ws):
    async def exchange(command):
        await ws.send_str(command)
        return await ws.receive_str()
    return exchange


async def setup_game(port, n, stack):
    """Prepare genuine multiplayer sessions via the existing gateway."""
    server = await stack.enter_async_context(TestServer(create_app(port), host=LOOPBACK))
    http = await stack.enter_async_context(aiohttp.ClientSession())
    origin = str(server.make_url("/")).rstrip("/")
    peers = []
    for i in range(n):
        ws = await stack.enter_async_context(http.ws_connect(
            origin + "/ws", origin=origin))
        exchange = web_exchange(ws)
        user, room = f"Load{i+1}", i // 6 + 1
        # These test credentials only exist in this temporary database.
        await check(exchange, f"REGISTER {user} LoadDemo123", f"OK REGISTERED {user}")
        await check(exchange, f"LOGIN {user} LoadDemo123", f"OK LOGGED_IN {user}")
        cmd = f"ROOM_JOIN {room}" if i % 6 else "ROOM_CREATE 1"
        await check(exchange, cmd, f"OK ROOM {room}")
        peers.append(exchange)
    for exchange in peers:
        await check(exchange, "READY", "OK READY")
    for i in range(0, n, 6):
        await check(peers[i], "START", "OK GAME_STARTED")
    sessions = []
    for i, exchange in enumerate(peers):
        room = i // 6 + 1
        ids = range(6*(room-1)+1, 6*room+1)
        state = f"OK STATE {room} NIGHT 1 " + " ".join(f"{j}:1:1" for j in ids)
        roster = "OK ROSTER " + " ".join(f"{j}:Load{j}" for j in ids)
        await check(exchange, "STATE", state)
        sessions.append((exchange, [
            ("STATE", state), ("ROSTER", roster),
            ("WHOAMI", f"OK USER Load{i+1}"), ("CHAT_READ 0", "OK EMPTY")]))
    return sessions


def percentile(ordered, percent):
    return round(ordered[ceil(len(ordered) * percent / 100) - 1], 3) if ordered else None


def summarize(name, clients, requests, samples, errors, elapsed):
    ordered = sorted(samples)
    ok = len(ordered)
    planned = clients * requests
    failed = sum(errors.values())
    skipped = planned - ok - failed
    return dict(scenario=name, clients=clients, planned=planned, attempted=ok+failed,
                ok=ok, failed=failed, skipped=skipped,
                error_pct=round(100 * failed / (ok+failed), 4) if ok+failed else None,
                seconds=round(elapsed, 6), rps=round(ok / elapsed, 2) if elapsed else 0,
                p50_ms=percentile(ordered, 50), p95_ms=percentile(ordered, 95),
                p99_ms=percentile(ordered, 99), max_ms=percentile(ordered, 100),
                errors=dict(errors), passed=(ok == planned and not failed))


async def measure(name, sessions, requests):
    # Start all warm connections together. One outstanding request per client.
    start = asyncio.Event()
    samples, errors = [], Counter()

    async def worker(exchange, commands):
        await start.wait()
        for i in range(requests):
            command, expected = commands[i % len(commands)]
            begin = perf_counter()
            try:
                await check(exchange, command, expected)
            except Exception as exc:
                errors[type(exc).__name__] += 1
                # A late response must not be attributed to another command.
                break
            samples.append((perf_counter() - begin) * 1000)

    tasks = [asyncio.create_task(worker(*pair)) for pair in sessions]
    await asyncio.sleep(0)
    begin = perf_counter()
    start.set()
    await asyncio.gather(*tasks)
    return summarize(name, len(sessions), requests, samples, errors, perf_counter()-begin)


async def scenario(name, n, requests, setup):
    result = None
    try:
        async with local_server() as port, AsyncExitStack() as stack:
            peers = await asyncio.wait_for(setup(port, n, stack), timeout=120)
            result = await measure(name, peers, requests)
    except Exception as exc:
        if result is None:
            result = summarize(name, n, requests, [], Counter(), 0)
        result["passed"] = False
        result["issue"] = type(exc).__name__ + " during startup, setup or cleanup"
    return result


async def capacity():
    """All 128 sockets are live, the 129th is rejected, then a slot is reused."""
    result = dict(limit=LIMIT, connected=0, rejected=False, healthy=False, reused=False,
                  passed=False)
    try:
        async with local_server() as port, AsyncExitStack() as stack:
            clients = []
            for _ in range(LIMIT):
                exchange = await tcp_session(port, stack)
                await check(exchange, "PING", "OK PONG")
                clients.append(exchange)
                result["connected"] += 1
            reader, writer = await asyncio.wait_for(
                asyncio.open_connection(LOOPBACK, port), TIMEOUT)
            stack.callback(writer.close)
            verify(await asyncio.wait_for(reader.readline(), TIMEOUT), b"ERR SERVER_FULL\n")
            result["rejected"] = True
            await check(clients[-1], "PING", "OK PONG")
            result["healthy"] = True
            await check(clients[0], "QUIT", "OK BYE")
            replacement = await tcp_session(port, stack)
            await check(replacement, "PING", "OK PONG")
            result["reused"] = True
        result["passed"] = True
    except Exception as exc:
        result["issue"] = type(exc).__name__
    return result


async def run(requests, output):
    result = dict(utc=datetime.now(timezone.utc).isoformat(timespec="seconds"),
                  system=f"{platform.system()} {platform.release()} {platform.machine()}",
                  python=platform.python_version(), aiohttp=aiohttp.__version__,
                  per_client=requests, timeout_seconds=TIMEOUT, rows=[])
    print("Benchmark on loopback, logging on, temporary SQLite database.", flush=True)
    for name, n, setup in [("TCP", 10, setup_tcp), ("TCP", 50, setup_tcp),
                           ("TCP", 100, setup_tcp), ("WebSocket", 12, setup_game)]:
        row = await scenario(name, n, requests, setup)
        result["rows"].append(row)
        status = "PASS" if row["passed"] else "FAIL"
        print(f"{status} {name:10} {n:3} clients | {row['ok']}/{row['planned']} OK | "
              f"{row['rps']} req/s | p95 {row['p95_ms']} ms | {row.get('issue', row['errors'])}",
              flush=True)
    result["capacity"] = await capacity()
    result["passed"] = result["capacity"]["passed"] and all(x["passed"] for x in result["rows"])
    print("Capacity:", result["capacity"])
    write_report(result, output)
    print("Report:", output / "index.html")
    return 0 if result["passed"] else 1


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--requests", type=int, default=1000, help="requests per client (4-1000)")
    args = parser.parse_args()
    if not 4 <= args.requests <= 1000:
        parser.error("--requests must be 4 to 1000")
    raise SystemExit(asyncio.run(run(args.requests, ROOT / "reports" / "load")))
