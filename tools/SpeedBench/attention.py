"""What a speed run found that someone should look at: attention.md on the results branch.

A design's problem is listed from the first run that shows it until a run shows it no longer. Timings vary from night
to night, so a slowdown is judged against the earlier nights and how much they differ among themselves. A design that
wasn't run tonight keeps what its last run showed.
"""
import math
import statistics

LEAST = math.log(1.08)  # A smaller slowdown is never listed.
UNKNOWN = math.log(1.25)  # The same while fewer than ENOUGH nights tell how much a design varies.
ENOUGH, NIGHTS = 3, 7  # Good nights needed to know that, and good nights looked at.
ACCEPTED = 5  # Slow runs in a row after which their speed counts as the design's normal one.
BEHIND, LEVEL = 0.95, 1.0  # Below the first a design is behind Verilator, until it reaches the second.
NO_TIME = "no time left tonight"
MOST_MERGES = 25
OLD_BUILD = "Tonight's VeloSim could not be built"  # Starts a note in speed.py


def against_verilator(run: dict) -> tuple:
    """VeloSim's speed as a share of Verilator's: of the median runs, and of the fastest, which disturbances change least."""
    ours, theirs = run["speed"]["velosim"], run["speed"]["verilator"]
    return tuple(math.log(ours[key] / theirs[key]) for key in ("rate", "fastest"))


def allowed(good: list) -> float:
    """The slowdown that a design's normal variation explains, from the steps between its good nights.

    Steps, because a design that became faster for good doesn't vary more because of that.
    """
    if len(good) < ENOUGH:
        return UNKNOWN
    recent = good[-NIGHTS:]
    steps = [abs(b[0] - a[0]) for a, b in zip(recent, recent[1:])]
    return max(LEAST, 3 * 1.48 / math.sqrt(2) * statistics.median(steps))


def slowdowns(runs: list) -> list:
    """For each run its text if it is slower than the good nights before it, "" if not, None if it wasn't timed."""
    good, slow, found = [], [], []
    for run in runs:
        if not run.get("speed"):
            found.append(None)
            continue
        now = against_verilator(run)
        limit = allowed(good)
        normal = [statistics.median(night[i] for night in good[-ENOUGH:]) for i in (0, 1)] if good else now
        if all(old - new > limit for old, new in zip(normal, now)):
            slow.append(now)
            found.append(f"{math.exp(now[0]):.2f} of Verilator's speed, normally {math.exp(normal[0]):.2f} "
                         f"(up to {(1 - math.exp(-limit)) * 100:.0f}% less counts as noise)")
            if len(slow) == ACCEPTED:
                good, slow = slow, []
        else:
            good.append(now)
            slow = []
            found.append("")
    return found


def behind(runs: list) -> list:
    found, was = [], False
    for run in runs:
        if not run.get("speed"):
            found.append(None)
            continue
        median, fastest = map(math.exp, against_verilator(run))
        was = max(median, fastest) < (LEVEL if was else BEHIND)
        found.append(f"{median:.2f} of Verilator's speed" if was else "")
    return found


def failed(run: dict) -> str | None:
    text = run.get("failure", "")
    return None if NO_TIME in text else "" if text.startswith("check:") else text


def wrong(run: dict) -> str | None:
    text = run.get("failure", "")
    return text if text.startswith("check:") else "" if "check" in run else None


def waveforms(run: dict) -> str | None:
    waves = run.get("waves")
    if waves is None or "signals" not in waves and NO_TIME in waves.get("first", ""):  # Nothing was compared
        return None
    return "" if waves["equal"] else waves.get("first") or "the two wavediffs disagree"


def each(judge):
    return lambda runs: [judge(run) for run in runs]


KINDS = {  # Worst first. Each gives a text per run: the problem, "" for none, None if the run doesn't tell.
    "wrong result": each(wrong), "waveforms differ": each(waveforms), "failed": each(failed), "slower": slowdowns,
    "behind Verilator": behind, "settle loops": each(lambda run: run.get("loop_problem", "") if "loops" in run else None),
}


def problems(nights: list) -> list:
    """The open problems after the last of these nights, oldest night first."""
    found = []
    names = dict.fromkeys(name for night in nights for name in night["designs"])
    for kind, judge in KINDS.items():
        for name in names:
            dated = [(night, night["designs"][name]) for night in nights if name in night["designs"]]
            told = [(night, run, text) for (night, run), text in zip(dated, judge([run for _, run in dated])) if text is not None]
            if not told or not told[-1][2]:
                continue
            first = len(told) - 1
            while first and told[first - 1][2]:
                first -= 1
            night, run, text = told[-1]
            found.append({"design": name, "kind": kind, "since": told[first][0]["date"], "last": night["date"],
                          "text": " ".join(text.split())[:240], "hot": run.get("hot"),
                          "good": told[first - 1][0] if first else None, "bad": told[first][0]})
    last = nights[-1]
    for note in last["notes"]:
        if OLD_BUILD in note:
            found.insert(0, {"design": "VeloSim", "kind": "not built", "since": last["date"], "last": last["date"],
                             "text": note.replace("*", "")[:400], "hot": None, "good": None, "bad": last})
    if len(nights) > 1 and not nights[-2]["finished"]:
        found.insert(0, {"design": "The run", "kind": "cut off", "since": nights[-2]["date"], "last": nights[-2]["date"],
                         "text": "it stopped before its end", "hot": None, "good": None, "bad": nights[-2]})
    return found


def write(nights: list, merges) -> str:
    """attention.md. `merges(repository, old, new)` gives the merges between two commits, one line each, newest first."""
    last = nights[-1]
    found = problems(nights)
    text = [f"# To look at after the speed run {last['date']}", "",
            f"{len(found)} open. {'The run is finished.' if last['finished'] else 'The run is still going.'}", ""]
    ranges = {}
    for p in found:
        text.append(f"- **{p['design']}** {p['kind']} since {p['since']}, last run {p['last']}: {p['text']}")
        if p["hot"] and p["kind"] in ("slower", "behind Verilator"):
            text.append("  - Functions: " + ", ".join(f"`{f[:80]}` {share:.0f}%" for f, share in list(p["hot"]["functions"].items())[:3]))
            text += [f"  - {share:.1f}%, line `{line[:110]}`" for line, share in list(p["hot"]["lines"].items())[:2]]
        if p["good"]:
            ranges.setdefault((p["good"]["date"], p["bad"]["date"]), (p["good"], p["bad"], []))[2].append(p["design"])
    for (old, new), (good, bad, designs) in sorted(ranges.items(), reverse=True):
        text += ["", f"## Merges between the good run of {old} and that of {new}: {', '.join(dict.fromkeys(designs))}", ""]
        for repository in ("VeloSim", "velosim-frontend"):
            lines = merges(repository, good["commits"][repository], bad["commits"][repository])
            text += [f"- {repository} {line}" for line in lines[:MOST_MERGES]]
            if len(lines) > MOST_MERGES:
                text.append(f"- {repository}: {len(lines) - MOST_MERGES} earlier ones")
    return "\n".join(text) + "\n"
