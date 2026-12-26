#!/usr/bin/env python3
"""Finds the merge that brought a failure of Hunter's, by building older versions of VeloSim and the front end.

    blame.py FOLDER --root ~/velosim-random --partner PARTNER [--back 120] [--jobs 3]

FOLDER has small.sv or t.sv, and gets since.txt with the answer. A version is what the main branches of both repositories were at one
time, because some changes only work as a pair. The oldest version is tried first: most failures of random designs were always there.
Builds are kept in ROOT/versions, by what they were built from, so the next failure needs few new ones.
"""
import argparse, os, shutil, subprocess, sys
from pathlib import Path

REPOSITORIES = ("VeloSim", "velosim-frontend")
KEEP = 12   # programs of each kind


def out(*command, **more): return subprocess.run([str(x) for x in command], capture_output=True, text=True, **more).stdout.strip()


class Versions:
    def __init__(v, root, jobs):
        v.root, v.dir, v.jobs = root, root / "versions", jobs
        v.dir.mkdir(parents=True, exist_ok=True)
        for f in v.dir.glob("*/failed"): shutil.rmtree(f.parent)   # a build may have failed for a reason that is gone
        for r in ("RailwayForge", "LogForge", *REPOSITORIES):   # clones of their own, because Hunter runs from the others
            if not (v.dir / r / ".git").exists(): subprocess.run(["git", "clone", "-q", "--shared", root / "src" / r, v.dir / r], check=True)

    def list(v, back):
        """Pairs of commits, the oldest first. The last one is what Hunter runs."""
        now = (v.root / "built").read_text().split(); merges = []
        for i, head in enumerate(now):
            log = out("git", "-C", v.root / "src" / REPOSITORIES[i], "log", "--first-parent", "--format=%ct %H", "-300", head).split("\n")
            merges += [(int(l.split()[0]), -k, i, l.split()[1]) for k, l in enumerate(log)]
        pair, pairs = [None, None], []
        for _, _, i, commit in sorted(merges):
            pair[i] = commit
            if all(pair): pairs.append(tuple(pair))
        return pairs[-back - 1:]

    def tree(v, i, commit, *paths):
        ids = [out("git", "-C", v.root / "src" / REPOSITORIES[i], "rev-parse", "-q", "--verify", f"{commit}:{p}") for p in paths]
        return "-".join(x[:10] for x in ids if x)

    def made(v, name, make):
        """The folder of a build, made now if it isn't there. None if it can't be made."""
        folder = v.dir / name
        if (folder / "failed").exists(): return None
        if not folder.exists():
            part = v.dir / (name + ".part"); shutil.rmtree(part, ignore_errors=True); part.mkdir()
            if not make(part): (part / "failed").write_text("")
            part.rename(folder)
            kind = sorted(v.dir.glob(name[:2] + "*"), key=lambda f: f.stat().st_mtime)
            for old in kind[:-KEEP]: shutil.rmtree(old, ignore_errors=True)
            if (folder / "failed").exists(): return None
        os.utime(folder)
        return folder

    def checkout(v, pair):
        for r, c in zip(REPOSITORIES, pair): subprocess.run(["git", "-C", v.dir / r, "checkout", "-q", "-f", "--detach", c], check=True)

    def build(v, what, pair):
        v.checkout(pair)
        with open(v.dir / f"build-{what}.log", "w") as log:
            return not subprocess.run(["bash", Path(__file__).with_name("build.sh"), what, v.dir, v.dir / "build", str(v.jobs)], stdout=log, stderr=log).returncode

    def environment(v, pair):
        """What sim.py needs to run this version, or None if it doesn't build."""
        if list(pair) == (v.root / "built").read_text().split():   # the one that Hunter runs
            return dict(os.environ, VFE=str(v.root / "src/velosim-frontend/csharp/src/Vfe.Cli/bin/Release/net11.0/vfe-cs.dll"), VELOSIM_SOURCE=str(v.root / "src/VeloSim"),
                        READER=str(next(p for p in (v.root / "build").rglob("velosim_csharp_uhdm") if p.is_file())), WORK=str(v.dir / "work"))
        def front(part):
            if not v.build("front", pair): return False
            shutil.copytree(v.dir / "velosim-frontend/csharp/src/Vfe.Cli/bin/Release/net11.0", part, dirs_exist_ok=True); return True
        def reader(part):
            if not v.build("reader", pair): return False
            shutil.copy(next(p for p in (v.dir / "build").rglob("velosim_csharp_uhdm") if p.is_file()), part); return True
        def source(part):
            tar = subprocess.Popen(["git", "-C", v.root / "src/VeloSim", "archive", pair[0], "native/compiler", "tools/M10Qualification"], stdout=subprocess.PIPE)
            return not subprocess.run(["tar", "-x", "-C", part], stdin=tar.stdout).returncode
        f = v.made("f-" + v.tree(1, pair[1], "csharp"), front)
        s = f and v.made("s-" + v.tree(0, pair[0], "native/compiler", "tools/M10Qualification"), source)
        r = s and v.made("r-" + v.tree(0, pair[0], "native", "cmake", "external", "CMakeLists.txt") + "-" + v.tree(1, pair[1], "cpp"), reader)
        return r and dict(os.environ, VFE=str(f / "vfe-cs.dll"), VELOSIM_SOURCE=str(s), READER=str(r / "velosim_csharp_uhdm"), WORK=str(v.dir / "work"))


def search(pairs, state):
    """The last version without the fault and the first with it, as positions. state(i): "fault", another class, or None if it doesn't build."""
    first = next((i for i in range(len(pairs) - 1) if state(i) is not None), len(pairs) - 1)
    if state(first) == "fault": return None, first
    lo, hi = first, len(pairs) - 1
    while hi - lo > 1:
        middle = (lo + hi) // 2
        for i in sorted(range(lo + 1, hi), key=lambda i: abs(i - middle)):
            if state(i) is not None: break
        else: break   # nothing between them builds
        if state(i) == "fault": hi = i
        else: lo = i
    return lo, hi


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("folder", type=Path); p.add_argument("--root", type=Path, required=True); p.add_argument("--partner", default="verilator-O0")
    p.add_argument("--back", type=int, default=120); p.add_argument("--jobs", type=int, default=3)
    a = p.parse_args()
    design = next(f for f in (a.folder / "small.sv", a.folder / "t.sv") if f.exists()); shrink = Path(__file__).parents[1] / "RandomDesigns/shrink.py"
    v = Versions(a.root.expanduser(), a.jobs); pairs = v.list(a.back); known = {}
    def look(i):
        if i not in known:
            env = v.environment(pairs[i])
            known[i] = env and (out(sys.executable, "-B", shrink, design.resolve(), "--against", a.partner, "--class", env=env).split("\n")[-1] or "nothing")
            print(i - len(pairs) + 1, *(c[:8] for c in pairs[i]), known[i], flush=True)
        return known[i]
    fault = look(len(pairs) - 1)
    def name(i, k): return out("git", "-C", v.root / "src" / REPOSITORIES[k], "show", "-s", "--date=format:%Y-%m-%d %H:%M", "--format=%h of %cd, %s (%b)", pairs[i][k]).split("\n")[0].rstrip(")") + ")"
    if fault in (None, "same", "None", "nothing"): text = "It is not known since when: the newest version doesn't show it when tried again."
    else:
        lo, hi = search(pairs, lambda i: "fault" if look(i) == fault else look(i))
        if lo is None and hi == len(pairs) - 1: text = "It is not known since when: no older version could be built, see ROOT/versions/build-*.log."
        elif lo is None: text = f"It was there {len(pairs) - 1 - hi} merges ago already: VeloSim {name(hi, 0)}."
        else:
            changed = [f"{REPOSITORIES[k]} {name(j, k)}" for j in range(lo + 1, hi + 1) for k in (0, 1) if pairs[j][k] != pairs[j-1][k]]
            text = f"Since {'one of these merges, because those between do not build: ' if len(changed) > 1 else ''}{'; '.join(changed)}. Before it: {'right' if look(lo) == 'same' else look(lo)}."
    (a.folder / "since.txt").write_text(text + "\n"); print(text)


if __name__ == "__main__": main()
