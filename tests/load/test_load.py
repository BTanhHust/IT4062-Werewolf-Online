import json
from collections import Counter
from pathlib import Path
import tempfile
import unittest
from report import write_report
from run_load import measure, percentile, summarize


class LoadTests(unittest.IsolatedAsyncioTestCase):
    def test_nearest_rank_and_rate(self):
        samples = list(range(100, 0, -1))
        row = summarize("TCP", 10, 10, samples, Counter(), 2)
        self.assertEqual([row["p50_ms"], row["p95_ms"], row["p99_ms"]], [50, 95, 99])
        self.assertEqual(row["rps"], 50)
        self.assertTrue(row["passed"])
        self.assertIsNone(percentile([], 95))

    async def test_bad_reply_and_closed_socket(self):
        async def wrong(_):
            return "wrong"

        async def closed(_):
            raise ConnectionError

        async def fine(text):
            return text
        sessions = [(f, [("ping", "ping")]) for f in (fine, wrong, closed)]
        row = await measure("test", sessions, 4)
        self.assertEqual([row[key] for key in ("planned","ok","failed","skipped")], [12,4,2,6])
        self.assertEqual(row["errors"], {"ValueError":1, "ConnectionError":1})
        self.assertAlmostEqual(row["error_pct"], 33.3333)
        self.assertFalse(row["passed"])

    def test_failure_report(self):
        row = summarize("TCP", 10, 10, [], Counter(), 0)
        row["issue"] = "<failure>"
        cap = dict(limit=128, connected=0, rejected=False, healthy=False, reused=False)
        data = dict(utc="2026-12-27T19:01:00+00:00", system="Linux", python="3",
                    aiohttp="3", per_client=10, timeout_seconds=8, rows=[row],
                    capacity=cap, passed=False)
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp)
            write_report(data, out)
            self.assertEqual(json.loads((out/"results.json").read_text()),data)
            page = (out/"index.html").read_text(encoding="utf-8")
            self.assertIn("28/12/2026 · 02:01:00", page)
            self.assertIn("Cần kiểm tra", page)
            self.assertIn("&lt;failure&gt;", page)
            self.assertIn("skipped", (out/"results.csv").read_text())


if __name__ == "__main__":
    unittest.main(verbosity=2)
