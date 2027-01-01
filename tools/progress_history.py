#!/usr/bin/env python3
"""Build the progress history from git: one point per UTC day.

For every day on the first-parent history of REF (default HEAD) the last
commit of that day is measured with tools/progress.py (files are read with
`git show`, nothing is checked out).

The matcher and the function list improve over time, so the numbers committed on
a past day cannot be compared with today's. Every past commit is therefore built
again from its own sources and measured with the current tools/match_c.py and
decomp/ files. Results are cached in out/history_cache.json.

Writes to --out (default docs/progress): history.json, history.svg,
history.md and badge-week.svg.
usage: progress_history.py [--ref HEAD] [--out DIR] [--cache FILE] [--worktree]
"""
import argparse, datetime as dt, hashlib, json, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import progress as P

STYLE = P.STYLE

def git(*a):
    return subprocess.run(["git", "-C", str(P.ROOT), *a], capture_output=True, text=True, check=True).stdout

def daily_commits(ref):
    days = {}
    r = subprocess.run(
        ["git", "-C", str(P.ROOT), "log", "--first-parent", "--format=%H %ct", "--end-of-options", ref, "--"],
        capture_output=True, text=True,
    )
    if r.returncode != 0:
        return []
    for l in r.stdout.splitlines():
        sha, ts = l.split()
        day = dt.datetime.fromtimestamp(int(ts), dt.timezone.utc).date().isoformat()
        days.setdefault(day, sha)
    return sorted(days.items())

def load_cache(path):
    try: return json.loads(Path(path).read_text())
    except (OSError, ValueError): return {}

def ruler():
    """Hash of everything that decides what counts as a match."""
    h = hashlib.sha256()
    for p in [P.ROOT / "tools/match_c.py", P.ROOT / "tools/build.py", P.ROOT / "tools/progress.py", *sorted((P.ROOT / "decomp").iterdir())]:
        if p.is_file(): h.update(p.read_bytes())
    return h.hexdigest()[:16]

class Remeasured(P.GitRef):
    """The sources of a past commit, with the match results and function list of today's tools."""
    def __init__(self, sha):
        super().__init__(sha)
        self.match = self._match()

    def text(self, path):
        if path == "docs/progress/match.json": return self.match
        if path.startswith("decomp/"): return P.WorkTree(P.ROOT).text(path)
        return super().text(path)

    def _match(self):
        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            tar = subprocess.run(["git", "-C", str(P.ROOT), "archive", self.ref, "src", "target.json"], capture_output=True, check=True).stdout
            subprocess.run(["tar", "-x", "-C", str(td)], input=tar, check=True)
            shutil.copytree(P.ROOT / "tools", td / "tools", ignore=shutil.ignore_patterns("__pycache__"))
            shutil.copytree(P.ROOT / "decomp", td / "decomp")
            for d in ("toolchain", "esp32-roms", "esp-idf"): (td / d).symlink_to(P.ROOT / d)
            r = subprocess.run([sys.executable, "-B", "tools/match_c.py", "--write"], cwd=td, capture_output=True, text=True)
            out = td / "docs/progress/match.json"
            if r.returncode or not out.is_file():
                sys.exit("cannot measure %s again (needs the toolchain and the ROM):\n%s" % (self.ref[:10], r.stderr[-1500:]))
            return out.read_text()

def collect(ref, cache_path=None, worktree=False):
    cache = load_cache(cache_path) if cache_path else {}
    today = dt.datetime.now(dt.timezone.utc).date().isoformat()
    # with --worktree, today's point is the working tree
    commits = [(day, sha) for day, sha in daily_commits(ref) if not (worktree and day == today)]
    rule = ruler()
    todo = [sha for _, sha in commits if sha + rule not in cache]
    with ThreadPoolExecutor(4) as ex:
        for sha, counts in zip(todo, ex.map(lambda s: P.measure(Remeasured(s))["counts"], todo)): cache[sha + rule] = counts
    points = [{"day": day, "sha": sha[:10], **cache[sha + rule]} for day, sha in commits]
    if cache_path:
        Path(cache_path).parent.mkdir(parents=True, exist_ok=True)
        Path(cache_path).write_text(json.dumps({k: v for k, v in cache.items() if k.endswith(rule)}))
    if worktree:
        wt = {"day": today, "sha": "worktree", **P.measure(P.WorkTree(P.ROOT))["counts"]}
        if points and points[-1]["day"] == today: points[-1] = wt
        else: points.append(wt)
    return points

def done(p): return p["tested"] + p["reconstructed"]
def known(p): return done(p) + p["named"]

def week_gain(points):
    if not points: return 0, 7
    last = dt.date.fromisoformat(points[-1]["day"]); base = None
    for p in points:
        if dt.date.fromisoformat(p["day"]) <= last - dt.timedelta(days=7): base = p
    if base is None: base = points[0]
    days = max((last - dt.date.fromisoformat(base["day"])).days, 1) if base is not points[-1] else 7
    return done(points[-1]) - done(base), days

def chart(points):
    W, H, L, R, T, B = 640, 300, 52, 170, 40, 44
    top = max([p["total"] for p in points] + [1])
    days = [dt.date.fromisoformat(p["day"]) for p in points]
    d0, d1 = days[0], days[-1]; span = max((d1 - d0).days, 1)
    X = lambda d: L + (W - L - R) * ((d - d0).days / span if len(points) > 1 else 0.5)
    Y = lambda v: T + (H - T - B) * (1 - v / top)
    out = ['<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" role="img" aria-label="Progress history">' % (W, H),
           STYLE, '<rect class="bg" width="%d" height="%d" rx="8"/>' % (W, H),
           '<text x="20" y="26" font-size="15" font-weight="600">Functions over time</text>']
    for i in range(5):
        v = top * i / 4
        out.append('<line class="g" x1="%d" x2="%d" y1="%.1f" y2="%.1f"/>' % (L, W - R, Y(v), Y(v)))
        out.append('<text class="m" font-size="11" x="%d" y="%.1f" text-anchor="end">%d%%</text>' % (L - 6, Y(v) + 4, 25 * i))
    ticks = range(len(points)) if len(points) <= 8 else sorted({0, len(points) // 2, len(points) - 1})
    for i in ticks:
        out.append('<text class="m" font-size="11" x="%.1f" y="%d" text-anchor="middle">%s</text>' % (X(days[i]), H - 22, points[i]["day"]))
    series = [("identified", known, "3"), ("written", done, "2"), ("tested", lambda p: p["tested"], "1"),
              ("byte-matched", lambda p: p.get("matched", 0), "0")]
    series = [s for s in series if any(s[1](p) for p in points)]
    merged = []
    for s in series:
        if merged and all(s[1](p) == merged[-1][1](p) for p in points):
            merged[-1] = (merged[-1][0] + " = " + s[0], merged[-1][1], merged[-1][2])
        else:
            merged.append(s)
    series = merged
    for name, f, col in series:
        pts = " ".join("%.1f,%.1f" % (X(d), Y(f(p))) for d, p in zip(days, points))
        if len(points) > 1: out.append('<polyline class="l s%s" points="%s"/>' % (col, pts))
        for d, p in zip(days, points):
            out.append('<circle class="f%s sep" cx="%.1f" cy="%.1f" r="4.5"><title>%s %s: %d</title></circle>'
                       % (col, X(d), Y(f(p)), p["day"], name, f(p)))
    ends = sorted(((Y(f(points[-1])), n, f(points[-1])) for n, f, _ in series))
    last_y = -99
    for y, n, v in ends:
        y = max(y, last_y + 14); last_y = y
        out.append('<text font-size="12" x="%.1f" y="%.1f">%s <tspan class="m">%d</tspan></text>' % (W - R + 10, y + 4, n, v))
    out.append("</svg>"); return "\n".join(out)

def table_md(points):
    rows = ["# Progress history", "", "One point per UTC day (last commit of the day), each measured again with the current matcher and function list. Generated by `tools/progress_history.py`.", "",
            "| Date | Commit | Byte-matched | Byte-matched % | Tested | Written, untested | Named | Unidentified |", "|---|---|---|---|---|---|---|---|"]
    for p in reversed(points):
        rows.append("| %s | `%s` | %d | %.1f%% | %d | %d | %d | %d |" % (p["day"], p["sha"], p["matched"], P.match_percent(p), p["tested"], p["reconstructed"], p["named"], p["unidentified"]))
    return "\n".join(rows) + "\n"

def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--ref", default="HEAD"); ap.add_argument("--out", type=Path, default=P.ROOT / "docs" / "progress")
    ap.add_argument("--cache", type=Path, default=P.ROOT / "out" / "history_cache.json"); ap.add_argument("--worktree", action="store_true", help="append today's uncommitted state")
    a = ap.parse_args(argv)
    points = collect(a.ref, a.cache, a.worktree)
    if not points: sys.exit("no history")
    a.out.mkdir(parents=True, exist_ok=True)
    (a.out / "history.json").write_text(json.dumps(points, indent=1) + "\n")
    (a.out / "history.svg").write_text(chart(points))
    (a.out / "history.md").write_text(table_md(points))
    gain, days = week_gain(points)
    (a.out / "badge-week.svg").write_text(P.badge_svg("last %d days" % days if days != 7 else "last 7 days", "%+d functions written" % gain))
    print("%d points, %s .. %s, gain %+d in %d days" % (len(points), points[0]["day"], points[-1]["day"], gain, days))

if __name__ == "__main__":
    main()
