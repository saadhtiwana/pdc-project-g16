"""Runs the grader's tests on your own work, as often as you like. Run it in the main folder of your repository, on Linux.
   python3 selfcheck.py engine                          builds everything; tests answers, speed, table and search (about 3 minutes)
   python3 selfcheck.py gpu                             tests the CUDA program (run it on Kaggle)
   python3 selfcheck.py live http://<elastic-ip>:8000   looks at your running system
Needs the files of your group (group.json, match.txt, practice.txt, captain.txt, cricket.py) in the folder group/."""
import csv, json, re, subprocess, sys, time, urllib.request
from pathlib import Path

class Box:                                                    # runs a command here; the grader uses a closed Docker box instead
    def run(self, cmd, seconds=120):
        t = time.time()
        try: r = subprocess.run(["bash", "-c", cmd], capture_output=True, text=True, timeout=seconds); return r.returncode, r.stdout, r.stderr, time.time() - t
        except subprocess.TimeoutExpired: return 124, "", f"stopped after {seconds} s", time.time() - t

MPIRUN = "OMP_NUM_THREADS=1 mpirun --oversubscribe --bind-to none -np"
PROGRAMS = "omp mpi where search question gpu"
# Runs engine/build.sh inside the folder engine, if there is one. Old compiled programs are deleted first. Files that were written on Windows work too.
# Every line of build.sh is tried, also after an error. Programs without compiling (Python, ...) only become runnable.
BUILD = r"""cd engine || exit 1
if [ -f build.sh ]; then
  for p in PROGRAMS; do [ "$(head -c 4 $p 2>/dev/null | tail -c 3)" = ELF ] && rm -f $p; done
  sed 's/\r$//; s/^ *set -.*//' build.sh > .build.tmp; bash .build.tmp; rm -f .build.tmp
elif [ -f Makefile ]; then make -k; [ -f search ] || make search; [ -f question ] || make question; command -v nvcc && make gpu
fi
for p in PROGRAMS; do if [ "$(head -c 2 $p 2>/dev/null)" = '#!' ]; then grep -q $'\r' $p && sed -i 's/\r$//' $p; fi; done
chmod +x PROGRAMS 2>/dev/null; cd ..""".replace("PROGRAMS", PROGRAMS)
numbers = lambda text: [int(x) for x in re.findall(r"^\s*(\d+)\s*$", text, re.M)]

class Tests:
    """cases: list of (match file, plans file, seed, matches, right answers)"""
    def __init__(s, box, say=print): s.box, s.say, s.marks, s.notes, s.facts = box, say, {}, [], {}
    def give(s, name, got, of, why=""):
        s.marks[name] = got; s.say(f"  [{got:g}/{of}] {name}" + (f": {why}" if why else ""))
        if got < of: s.notes.append(f"{name}: {why}")
    def build(s, *need):                                      # need: the programs that must exist afterwards
        _, out, err, _ = s.box.run(BUILD, 300); here = s.box.run("cd engine && ls")[1].split(); gone = [p for p in need if p not in here]
        if gone: s.notes.append(f"missing after engine/build.sh: {', '.join(gone)}: " + (err or out).strip()[-300:]); s.say(f"  MISSING in engine/: {', '.join(gone)}. Is the compile command in engine/build.sh?\n" + (err or out)[-1500:])
        return not gone
    def exact(s, name, of, start, cases):                     # start: the ways to start the program
        good, why = 0, ""
        for c, (m, p, seed, n, want) in enumerate(cases):
            for how in start:
                rc, out, err, _ = s.box.run(f"{how} {m} {p} {seed} {n}", 180)
                if numbers(out) == list(want): good += 1
                else: why = why or f"test {c + 1} with '{how}': expected {list(want)[:3]}, got {numbers(out)[:3] or (err or out).strip()[-150:] or 'nothing'}"
        s.give(name, of * good // (len(cases) * len(start)), of, why); return good == len(cases) * len(start)
    def speed(s, name, one, four, case, of=1, floor=0):             # floor: matches per second that one thread must reach
        m, p, seed, n, want = case; k = 1
        _, out, _, t = s.box.run(f"{one} {m} {p} {seed} {n}", 180)
        if numbers(out) != list(want): return s.give(name, 0, of, "the answer is not right")
        clock = lambda how, k: min(s.box.run(f"{how} {m} {p} {seed} {k}", 240)[3] for _ in range(2))
        start = [min(3, clock(how, 100)) for how in (one, four)]   # the time to start does not count (Python and Java start slowly)
        big = max(n, int(n * 6 / max(t - start[0], .05)))      # about 6 seconds for one thread
        best = [max(.05, clock(how, big) - b) for how, b in zip((one, four), start)]
        up, rate = best[0] / best[1], big / best[0]; s.facts[name] = round(up, 2); s.facts[name + ", matches per second with one"] = int(rate)
        if rate < floor: return s.give(name, 0, of, f"one thread plays only {rate:,.0f} matches per second; at least {floor:,.0f} are needed")
        s.give(name, of if up >= 1.8 else of / 2 if up >= 1.4 else 0, of, f"{up:.2f} times faster with 4 than with 1 (1.8 needed)")
    def search(s, match, seconds=60):                         # returns the plan
        rc, out, err, t = s.box.run(f"{MPIRUN} 4 engine/search {match} {seconds}", seconds + 15)
        p = re.findall(r"^PLAN((?: +\d+)+)\s*$", out, re.M); s.facts["search seconds"] = round(t, 1)
        if rc == 124: return None, f"not finished after {seconds + 15} s"
        return ([int(x) for x in p[-1].split()], "") if p else (None, "no line 'PLAN ...': " + (err or out).strip()[-200:])
    def where(s, match, plan, seed, n, want):                 # the table: over,bowler,balls,runs,wickets,lost
        good, why = 0, ""
        for p in (1, 3):
            rc, out, err, _ = s.box.run(f"{MPIRUN} {p} engine/where {match} {plan} {seed} {n}", 120); got = [tuple(int(x) for x in l.split(",")) for l in out.split() if re.fullmatch(r"\d+(,\d+){5}", l)]
            if sorted(got) == sorted(tuple(w) for w in want): good += 1
            else: why = why or f"with {p} processes: " + (err.strip()[-150:] or "no table" if not got else "wrong columns: " + (", ".join(n for k, n in enumerate("over bowler balls runs wickets lost".split()) if sorted(g[k] for g in got) != sorted(w[k] for w in want)) or "the rows do not belong together"))
        s.give("where table", good, 2, why)

def get_json(url, seconds=10):
    with urllib.request.urlopen(url, timeout=seconds) as r: return json.loads(r.read(1_000_000))

def advice_problem(a, group):
    need = dict(group=str, match_id=str, plan=list, win_percent=(int, float), danger_over=int, build=(str, int))
    if not isinstance(a, dict): return "the answer is not a JSON object"
    bad = [k for k, t in need.items() if not isinstance(a.get(k), t)]
    return f"missing or wrong type: {', '.join(bad)}" if bad else "" if a["group"] == group else f"group is '{a['group']}', expected '{group}'"

if __name__ == "__main__":
    if len(sys.argv) < 2 or sys.argv[1] not in ("engine", "gpu", "live"): sys.exit(__doc__)
    sys.path.insert(0, "group"); import cricket
    card = json.load(open("group/group.json", encoding="utf-8")); ex = [(int(k.split()[1][:-1]), int(k.split()[2]), v) for k, v in card["wins_of_the_captains_plan"].items()]
    cases = [("group/match.txt", "group/captain.txt", a, b, [w]) for a, b, w in ex]; t = Tests(Box())
    if sys.argv[1] == "engine":
        t.build("omp", "mpi", "where", "search"); t.exact("OpenMP answers", 2, ["OMP_NUM_THREADS=1 engine/omp", "OMP_NUM_THREADS=4 engine/omp"], cases); t.exact("MPI answers", 3, [f"{MPIRUN} 1 engine/mpi", f"{MPIRUN} 3 engine/mpi"], cases)
        t.speed("OpenMP speedup", "OMP_NUM_THREADS=1 engine/omp", "OMP_NUM_THREADS=4 engine/omp", cases[-1]); t.speed("MPI speedup", f"{MPIRUN} 1 engine/mpi", f"{MPIRUN} 4 engine/mpi", cases[-1])
        m = cricket.load("group/match.txt"); cap = [int(x) for x in open("group/captain.txt").read().split()]; T = {}
        def tell(over, ball, bowler, s, what, runs):
            x = T.setdefault((over, bowler), [0, 0, 0, 0]); x[0] += what != cricket.EXTRA; x[1] += cricket.RUNS[what]; x[2] += what == cricket.WICKET; x[3] += runs >= m["need"]
        for k in range(1000): cricket.play(m, cap, 5, k, tell)
        t.where("group/match.txt", "group/captain.txt", 5, 1000, [(*k, *v) for k, v in T.items()])
        def pct(match, plan):
            Path("/tmp/p.txt").write_text(" ".join(map(str, plan)) + "\n"); r = numbers(t.box.run(f"engine/omp {match} /tmp/p.txt 99 200000")[1]); return r[0] / 2000 if r else 0
        print(f"  the captain's real plan wins {pct('group/match.txt', cap):.1f}%")
        if Path("plan.txt").exists():
            p = [int(x) for x in open("plan.txt").read().split()]; print(f"  your plan.txt wins {pct('group/match.txt', p):.1f}%" if cricket.legal(m, p) else "  plan.txt is NOT a legal plan")
        p, why = t.search("group/practice.txt"); q = cricket.load("group/practice.txt")
        print(f"  search on practice.txt, {t.facts.get('search seconds')} s: " + (why or (f"wins {pct('group/practice.txt', p):.1f}%; the captain's plan wins {pct('group/practice.txt', cap[2:]):.1f}%" if cricket.legal(q, p) else "NOT a legal plan")))
        try: rows = [r for r in csv.DictReader(open("experiments.csv", encoding="utf-8-sig"))]; print(f"  experiments.csv: {len({r['commit'].strip()[:7] for r in rows})} different commits (10 needed)")
        except (OSError, KeyError, TypeError) as e: print(f"  experiments.csv cannot be read: {type(e).__name__} {e}")
    elif sys.argv[1] == "gpu":
        if t.build("gpu"): t.exact("CUDA answers", 2, ["engine/gpu"], cases); n = 50_000_000; r = t.box.run(f"engine/gpu group/match.txt group/captain.txt 3 {n}", 300); print(f"  {n / r[3] / 1e6:.1f} million matches per second on the GPU")
    else:
        url = sys.argv[2].rstrip("/") + "/advice"
        try: a = get_json(url); print(json.dumps(a, indent=1)); why = advice_problem(a, card["group"]); print("  OK, the grader can read this" if not why else "  PROBLEM: " + why)
        except Exception as e: sys.exit(f"  {url} cannot be read: {e}")
