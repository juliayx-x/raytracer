#!/usr/bin/env python3
"""Speedup vs thread count from bench/results.csv, written as an SVG.

usage: python3 scripts/plot.py bench/results.csv bench/speedup.svg
Standard library only, so it runs without installing anything.
"""
import csv
import sys

src = sys.argv[1] if len(sys.argv) > 1 else "bench/results.csv"
dst = sys.argv[2] if len(sys.argv) > 2 else "bench/speedup.svg"

# {schedule: [(threads, seconds), ...]}
data = {}
with open(src) as f:
    for row in csv.DictReader(f):
        data.setdefault(row["schedule"], []).append((int(row["threads"]), float(row["seconds"])))

max_threads = max(n for points in data.values() for n, _ in points)
max_speedup = max_threads   # the ideal line sets the top of the chart

W, H = 640, 420
left, right, top, bottom = 60, 140, 30, 50
pw, ph = W - left - right, H - top - bottom


def x(n):
    return left + (n - 1) / (max_threads - 1) * pw


def y(s):
    return top + ph - (s - 1) / (max_speedup - 1) * ph


colors = ["#2a6fdb", "#e0782b", "#2a9d5c", "#c43c5a", "#7a52c7"]
out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" '
       f'font-family="sans-serif" font-size="12">',
       f'<rect width="{W}" height="{H}" fill="white"/>']

# grid + axis labels
for n in range(1, max_threads + 1):
    out.append(f'<line x1="{x(n)}" y1="{top}" x2="{x(n)}" y2="{top + ph}" stroke="#eee"/>')
    out.append(f'<text x="{x(n)}" y="{top + ph + 18}" text-anchor="middle">{n}</text>')
for s in range(1, max_speedup + 1):
    out.append(f'<line x1="{left}" y1="{y(s)}" x2="{left + pw}" y2="{y(s)}" stroke="#eee"/>')
    out.append(f'<text x="{left - 8}" y="{y(s) + 4}" text-anchor="end">{s}x</text>')
out.append(f'<text x="{left + pw / 2}" y="{H - 10}" text-anchor="middle">threads</text>')
out.append(f'<text x="16" y="{top + ph / 2}" text-anchor="middle" '
           f'transform="rotate(-90 16 {top + ph / 2})">speedup vs 1 thread</text>')

# ideal: n threads = n times faster
out.append(f'<line x1="{x(1)}" y1="{y(1)}" x2="{x(max_threads)}" y2="{y(max_threads)}" '
           f'stroke="#999" stroke-dasharray="5,4"/>')
out.append(f'<text x="{left + pw + 10}" y="{top + 12}" fill="#777">ideal</text>')

for k, (name, points) in enumerate(data.items()):
    points.sort()
    base = dict(points)[1]
    color = colors[k % len(colors)]
    coords = " ".join(f"{x(n):.1f},{y(base / t):.1f}" for n, t in points)
    out.append(f'<polyline points="{coords}" fill="none" stroke="{color}" stroke-width="2"/>')
    for n, t in points:
        out.append(f'<circle cx="{x(n):.1f}" cy="{y(base / t):.1f}" r="3" fill="{color}"/>')
    ly = top + 32 + 18 * k
    out.append(f'<line x1="{left + pw + 10}" y1="{ly - 4}" x2="{left + pw + 30}" y2="{ly - 4}" '
               f'stroke="{color}" stroke-width="2"/>')
    out.append(f'<text x="{left + pw + 36}" y="{ly}">{name}</text>')

out.append("</svg>")
with open(dst, "w") as f:
    f.write("\n".join(out) + "\n")
print("wrote", dst)
