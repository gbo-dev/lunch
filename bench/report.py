"""Summarize complete randomized blocks using nearest-rank percentiles."""
import csv
from math import ceil
from pathlib import Path
from statistics import median
import sys

path = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).parent / "out/samples.csv"
with path.open() as f:
    rows = list(csv.DictReader(f))


pickers = ("lunch",) if any(r["name"] == "lunch" for r in rows) else ("go", "go-small", "zig")


def p95(values):
    return sorted(values)[ceil(len(values) * .95) - 1]


print("Rows   Picker      Runs   Start p50/p95    Commit p95  Key p50/p95     Draw p95  PSS rest/typed  Peak RSS")
print("                             ms               ms           ms             ms          MiB          MiB")
for size in ("100", "1000", "10000"):
    for name in ("fuzzel", *pickers):
        group = [r for r in rows if r["name"] == name and r["rows"] == size]
        timing = [r for r in group if r["mode"] == "time"]
        memory = [r for r in group if r["mode"] == "memory"]
        if not timing or not memory:
            continue
        starts = [float(r["start"]) for r in timing]
        commits = [float(r["commit"]) for r in timing]
        keys = [float(r[f"key{i}"]) for r in timing for i in range(4)]
        draws = [float(r[f"draw{i}"]) for r in timing for i in range(4)]
        rest, typed, peak = [median(int(r[field]) for r in memory) / 1024
                             for field in ("pss", "filtered", "peak")]
        print(f"{size:6} {name:10} {len(timing):4}   {median(starts):6.2f}/{p95(starts):5.2f}"
              f"       {p95(commits):6.2f}     {median(keys):5.2f}/{p95(keys):5.2f}"
              f"       {p95(draws):5.2f}     {rest:5.2f}/{typed:5.2f}     {peak:6.2f}")

for row in rows:
    if row["mode"] == "idle":
        print(f"{row['name']} idle 10s: {row['ticks']} CPU ticks, redraw={row['redraw']}")

print("\nHeadless budget checks (60 Hz)")
for size in ("100", "1000", "10000"):
    def metrics(picker):
        group = [r for r in rows if r["rows"] == size and r["name"] == picker]
        times = [r for r in group if r["mode"] == "time"]
        memory = [int(r["pss"]) for r in group if r["mode"] == "memory"]
        if len(times) < 100 or len(memory) < 10:
            return None
        return (p95([float(r["start"]) for r in times]), median(memory),
                p95([float(r[f"key{i}"]) for r in times for i in range(4)]),
                p95([float(r["commit"]) for r in times]),
                p95([float(r[f"draw{i}"]) for r in times for i in range(4)]))

    baseline = metrics("fuzzel")
    for name in pickers:
        values = metrics(name)
        if not values or not baseline:
            print(size, name, "incomplete")
            continue
        startup, rest, key, commit, draw = values
        checks = {"startup": startup <= baseline[0] + 1000 / 60,
                  "memory": rest <= baseline[1] + 2048}
        if name == "lunch":
            checks["startup commit"] = commit <= 20
            if size == "1000":
                checks["input commit"] = draw <= 4
        if size == "1000":
            checks["filtering"] = key <= 2000 / 60
            checks["idle"] = any(r["name"] == name and r["mode"] == "idle"
                                 and r["redraw"] == "0" for r in rows)
        failed = [label for label, passed in checks.items() if not passed]
        print(size, name, "missed " + ", ".join(failed) if failed else "pass")
