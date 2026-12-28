"""Machine-readable results and a self-contained, printable HTML summary."""
import csv
from html import escape
import json

def write_report(data, folder):
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "results.json").write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    rows = data["rows"]
    fields = [name for name in rows[0] if name not in ("errors", "issue")]
    with (folder / "results.csv").open("w", encoding="utf-8", newline="") as out:
        writer = csv.DictWriter(out, fields, extrasaction="ignore")
        writer.writeheader()
        writer.writerows(rows)
    (folder / "index.html").write_text(render(data), encoding="utf-8")


def fmt(value, digits=0):
    if value is None:
        return "—"
    return f"{value:,.{digits}f}".replace(",", " ").replace(".", ",")


def render(data):
    from datetime import datetime, timedelta
    from pathlib import Path
    from string import Template

    when = datetime.fromisoformat(data["utc"]).replace(tzinfo=None) + timedelta(hours=7)
    rows, cap = data["rows"], data["capacity"]
    total = sum(r["planned"] for r in rows)
    ok = sum(r["ok"] for r in rows)
    failed = sum(r["failed"] for r in rows)
    skipped = sum(r["skipped"] for r in rows)
    peak = max((r["p95_ms"] or 0) for r in rows) or 1
    table, notes = [], []
    for r in rows:
        name = escape(r["scenario"])
        level = "ok" if r["passed"] else "bad"
        width = 100 * (r["p95_ms"] or 0) / peak
        table.append(f"""<tr>
          <th scope="row"><i class="{level}"></i>{name}</th>
          <td>{r['clients']}</td><td>{fmt(r['ok'])} / {fmt(r['planned'])}</td>
          <td>{r['failed']}</td><td>{r['skipped']}</td><td>{fmt(r['seconds'],3)}</td>
          <td>{fmt(r['rps'])}</td><td>{fmt(r['p50_ms'],3)}</td>
          <td class="p95">{fmt(r['p95_ms'],3)}<b style="width:{width:.2f}%"></b></td>
          <td>{fmt(r['p99_ms'],3)}</td></tr>""")
        if not r["passed"]:
            problem = escape(r.get("issue") or str(r["errors"]))
            notes.append(f"<p>{name} · {r['clients']} kết nối · {problem}</p>")
    checks = [
        (cap["connected"] == cap["limit"], f"Giữ {cap['connected']} / {cap['limit']} kết nối"),
        (cap["rejected"], f"Từ chối kết nối thứ {cap['limit']+1}"),
        (cap["healthy"], "Phiên cũ vẫn trả lời PING"),
        (cap["reused"], "Nhận lại khách khi trống chỗ"),
    ]
    if cap.get("issue"):
        notes.append("<p>Kiểm tra giới hạn · " + escape(cap["issue"]) + "</p>")
    items = "".join(f'<li><strong class="{"ok" if passed else "bad"}">'
                    f'{"✓" if passed else "–"}</strong> {title}</li>' for passed, title in checks)
    template = Template(Path(__file__).with_name("report.html").read_text(encoding="utf-8"))
    return template.substitute(
        date=when.strftime("%d/%m/%Y · %H:%M:%S"), machine=escape(data["system"]),
        python=escape(data["python"]), aiohttp=escape(data["aiohttp"]),
        per=fmt(data["per_client"]), timeout=data["timeout_seconds"],
        heading="Đạt" if data["passed"] else "Cần kiểm tra",
        state="ok" if data["passed"] else "bad", table="\n".join(table),
        total=fmt(total), correct=fmt(ok), failed=fmt(failed), skipped=fmt(skipped),
        checks=items, issues="".join(notes))
