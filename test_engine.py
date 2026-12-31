"""Are the answers in group.json right, and do the fast programs agree with cricket.py?
   bash engine/build.sh first, then: python3 test_engine.py"""
import json, os, random, subprocess, sys, tempfile
sys.path.insert(0, "group")
import cricket

os.environ["OMP_NUM_THREADS"] = "2"
MPIRUN = "mpirun --oversubscribe -np"
MATCHES = 1501          # not divisible by 2 or 3, so uneven slices are tested too

def run(program, *args):
    return subprocess.run([*program.split(), *map(str, args)], capture_output=True, text=True).stdout.split("\n")[:-1]

def random_plan(m):
    while True:
        plan = [random.randrange(m["bowlers"]) for _ in range(m["overs"])]
        if cricket.legal(m, plan): return plan

def table(m, plan, seed):
    """What engine/where must print, counted by cricket.py."""
    rows = {}
    def tell(over, ball, bowler, striker, what, runs):
        row = rows.setdefault((over, bowler), [0, 0, 0, 0])
        row[0] += what != cricket.EXTRA
        row[1] += cricket.RUNS[what]
        row[2] += what == cricket.WICKET
        row[3] += runs >= m["need"]
    for k in range(MATCHES): cricket.play(m, plan, seed, k, tell)
    return [",".join(map(str, (*key, *row))) for key, row in sorted(rows.items())]

for case, wins in json.load(open("group/group.json"))["wins_of_the_captains_plan"].items():
    _, seed, matches, _ = case.replace(",", "").split()
    assert run("engine/omp", "group/match.txt", "group/captain.txt", seed, matches) == [str(wins)], case

for file in "group/match.txt", "group/practice.txt":
    m, seed = cricket.load(file), random.getrandbits(40)
    plans = [random_plan(m) for _ in range(4)]
    with tempfile.NamedTemporaryFile("w", suffix=".txt") as f:
        f.write("\n".join(" ".join(map(str, p)) for p in plans) + "\n")
        f.flush()
        wins = [str(sum(cricket.play(m, p, seed, k) for k in range(MATCHES))) for p in plans]
        for program in "engine/omp", f"{MPIRUN} 1 engine/mpi", f"{MPIRUN} 3 engine/mpi":
            got = run(program, file, f.name, seed, MATCHES)
            assert got == wins, f"{program} {file} seed {seed}: {got}, not {wins}"
        got = run(f"{MPIRUN} 3 engine/where", file, f.name, seed, MATCHES)
        assert got == table(m, plans[0], seed), f"where {file} seed {seed}: {got}"
        # The exact chance must be what a lot of played matches come close to: 0.5 points is 5 times the usual luck.
        for exact, won in zip(run("engine/chance", file, f.name), run("engine/omp", file, f.name, seed, 200000)):
            assert abs(float(exact) - int(won) / 2000) < 0.5, f"chance {file} seed {seed}: {exact}, played {int(won) / 2000}"
print("all answers are right")
