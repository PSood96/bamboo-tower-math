#!/usr/bin/env python3
"""Embed C++ sim results (cpp/results/bamboo_tower_*_stats.txt) into the proto Stats tab.

Same idea as coin-smack `scripts/sync_proto_stats.py` and wild-descent
`scripts/update_proto_stats.py`: parse the CSV reports and write them into the
marker block so the Stats tab can show the sim results without a server.

CSV columns: section,label,hits,odds_pct,avg_x,rtp_pct
meta rows carry their value in the hits column as text.

Usage:
  python3 scripts/sync_proto_stats.py
  python3 scripts/sync_proto_stats.py --check
"""
from __future__ import annotations

import argparse
import csv
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
HTML = ROOT / "proto" / "bamboo-tower.html"
RESULTS = ROOT / "cpp" / "results"
BEGIN = "/* BEGIN_SIM_STATS */"
END = "/* END_SIM_STATS */"
FILES = {
    "main": "bamboo_tower_main_stats.txt",
    "ante": "bamboo_tower_ante_stats.txt",
    "bb1": "bamboo_tower_bb1_stats.txt",
    "bb3": "bamboo_tower_bb3_stats.txt",
}


def num(text: str):
    try:
        v = float(text)
    except (TypeError, ValueError):
        return 0
    if v.is_integer() and abs(v) < 1e15:
        return int(v)
    return v


def parse_csv(path: Path) -> dict | None:
    if not path.exists():
        return None
    text = path.read_text()
    lines = [ln for ln in text.splitlines() if ln.strip()]
    if len(lines) < 2:
        return None
    sections: dict[str, list] = {}
    reader = csv.reader(lines)
    header = next(reader)
    if header[:6] != ["section", "label", "hits", "odds_pct", "avg_x", "rtp_pct"]:
        raise SystemExit(f"{path}: unexpected header {header}")
    mode = None
    spins = 0
    for row in reader:
        if len(row) < 2:
            continue
        sec, lab = row[0].strip(), row[1].strip()
        if sec == "meta":
            sections.setdefault("meta", []).append({"label": lab, "value": row[2] if len(row) > 2 else ""})
            if lab == "mode":
                mode = row[2].strip()
            continue
        item = {
            "label": lab,
            "hits": num(row[2] if len(row) > 2 else "0"),
            "odds_pct": num(row[3] if len(row) > 3 else "0"),
            "avg_x": num(row[4] if len(row) > 4 else "0"),
            "rtp_pct": num(row[5] if len(row) > 5 else "0"),
        }
        sections.setdefault(sec, []).append(item)
        if sec == "summary" and lab == "spins":
            spins = item["hits"]
    key = mode or path.stem
    return {
        "source": str(path.relative_to(ROOT)),
        "mode": key,
        "spins": spins,
        "sections": sections,
    }


def render_block(packs: dict) -> str:
    body = json.dumps(packs, separators=(",", ":"), ensure_ascii=False)
    return f"{BEGIN}\nconst SIM_STATS={body};\n{END}"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--html", default=str(HTML))
    args = ap.parse_args()
    html_path = Path(args.html)
    packs = {}
    for mode, name in FILES.items():
        parsed = parse_csv(RESULTS / name)
        if parsed:
            packs[mode] = parsed
    for path in sorted(RESULTS.glob("bamboo_tower_*_stats.txt")):
        parsed = parse_csv(path)
        if not parsed:
            continue
        key = parsed["mode"]
        if key not in packs:
            packs[key] = parsed
    block = render_block(packs)
    html = html_path.read_text()
    start = html.find(BEGIN)
    end = html.find(END)
    if start < 0 or end < 0 or end < start:
        print("marker block missing", file=sys.stderr)
        return 1
    end += len(END)
    current = html[start:end]
    if args.check:
        if current.strip() != block.strip():
            print("proto SIM_STATS is out of date; run scripts/sync_proto_stats.py")
            return 1
        print("proto SIM_STATS matches cpp/results")
        return 0
    html_path.write_text(html[:start] + block + html[end:])
    print("embedded", ", ".join(f"{k}:{v['source']}" for k, v in packs.items()))
    return 0


if __name__ == "__main__":
    sys.exit(main())
