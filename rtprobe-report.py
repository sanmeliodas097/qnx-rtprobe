#!/usr/bin/env python3
"""rtprobe-report.py — host companion for qnx-rtprobe.

Parses the CSV output of rtprobe (sample,latency_us) and renders a
latency report as plain text (default) or a small self-contained HTML page.

Usage:
    python3 rtprobe-report.py results.csv [--html report.html] [--budget 500]

No third-party dependencies. License: MIT.
"""

import argparse
import csv
import math
import sys


def load_csv(path):
    lat = []
    with open(path, newline="") as f:
        r = csv.DictReader(f)
        for row in r:
            try:
                lat.append(float(row["latency_us"]))
            except (KeyError, ValueError):
                continue
    return lat


def percentile(sorted_vals, q):
    if not sorted_vals:
        return 0.0
    idx = min(len(sorted_vals) - 1, int(q * len(sorted_vals)))
    return sorted_vals[idx]


def summarize(lat, budget_us):
    s = sorted(lat)
    n = len(s)
    mean = sum(s) / n if n else 0.0
    over = sum(1 for v in s if v > budget_us)
    return {
        "n": n,
        "min": s[0] if n else 0.0,
        "mean": mean,
        "p50": percentile(s, 0.50),
        "p90": percentile(s, 0.90),
        "p99": percentile(s, 0.99),
        "max": s[-1] if n else 0.0,
        "over": over,
        "over_pct": 100.0 * over / n if n else 0.0,
        "pass": percentile(s, 0.99) <= budget_us if n else False,
    }


def text_report(stats, budget_us):
    lines = [
        "rtprobe report — QNX 8.0 scheduling latency",
        f"samples : {stats['n']}",
        f"min     : {stats['min']:.1f} us",
        f"mean    : {stats['mean']:.1f} us",
        f"p50     : {stats['p50']:.1f} us",
        f"p90     : {stats['p90']:.1f} us",
        f"p99     : {stats['p99']:.1f} us",
        f"max     : {stats['max']:.1f} us",
        f"over {budget_us} us : {stats['over']} ({stats['over_pct']:.2f}%)",
        f"verdict : {'PASS' if stats['pass'] else 'FAIL'} "
        f"(p99 {stats['p99']:.1f} us vs budget {budget_us} us)",
    ]
    return "\n".join(lines)


def html_report(lat, stats, budget_us):
    buckets = 20
    top = max(lat) if lat else 1.0
    counts = [0] * buckets
    for v in lat:
        b = min(buckets - 1, int(v * buckets / (top + 1e-9)))
        counts[b] += 1
    peak = max(counts) if counts else 1
    bars = "".join(
        f'<div class="row"><span>{i * top / buckets:7.1f} us</span>'
        f'<div class="bar" style="width:{c * 100 / peak:.1f}%"></div>'
        f'<span>{c}</span></div>'
        for i, c in enumerate(counts)
    )
    verdict = "PASS" if stats["pass"] else "FAIL"
    color = "#1a7f37" if stats["pass"] else "#cf222e"
    return f"""<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<title>rtprobe report — QNX 8.0 latency</title>
<style>body{{font-family:monospace;max-width:720px;margin:2em auto}}
.row{{display:flex;gap:8px;align-items:center}}.bar{{background:#0969da;height:14px}}
h1{{font-size:1.2em}} .verdict{{color:{color};font-weight:bold}}</style>
</head><body>
<h1>rtprobe report — QNX 8.0 scheduling latency</h1>
<p>samples: {stats['n']} &nbsp; min: {stats['min']:.1f} us &nbsp;
mean: {stats['mean']:.1f} us &nbsp; p50: {stats['p50']:.1f} us &nbsp;
p90: {stats['p90']:.1f} us &nbsp; p99: {stats['p99']:.1f} us &nbsp;
max: {stats['max']:.1f} us</p>
<p>over {budget_us} us: {stats['over']} ({stats['over_pct']:.2f}%)</p>
<p class="verdict">verdict: {verdict} (p99 {stats['p99']:.1f} us vs budget {budget_us} us)</p>
<h2>histogram</h2>
{bars}
</body></html>
"""


def main():
    ap = argparse.ArgumentParser(description="rtprobe CSV report")
    ap.add_argument("csv", help="CSV from rtprobe --csv")
    ap.add_argument("--html", help="also write an HTML report to this path")
    ap.add_argument("--budget", type=float, default=500.0,
                    help="p99 jitter budget in us (default 500)")
    args = ap.parse_args()

    lat = load_csv(args.csv)
    if not lat:
        print(f"rtprobe-report: no samples in {args.csv}", file=sys.stderr)
        return 1
    stats = summarize(lat, args.budget)
    print(text_report(stats, args.budget))
    if args.html:
        with open(args.html, "w") as f:
            f.write(html_report(lat, stats, args.budget))
        print(f"html written: {args.html}")
    return 0 if stats["pass"] else 1


if __name__ == "__main__":
    sys.exit(main())
