"""Group G16: the rules of your match, as a slow but always correct program.
   If your fast program and this file disagree, this file is right.

   python cricket.py wins  match.txt plans.txt SEED MATCHES     wins of every plan (slow: try 2000 matches)
   python cricket.py watch match.txt plans.txt SEED NUMBER      ball-by-ball commentary of one match"""
import json, sys
DOT, ONE, TWO, THREE, FOUR, SIX, WICKET, EXTRA = range(8)     # everything that can happen on a ball
RUNS = [0, 1, 2, 3, 4, 6, 0, 1]
BIG = 2**64 - 1

def mix(z):                                                   # the same as in luck.h
    z = (z + 0x9E3779B97F4A7C15) & BIG
    z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & BIG
    z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & BIG
    return z ^ (z >> 31)

def load(file):
    w = open(file).read().split()
    m = dict(zip(("need", "overs", "first", "batters", "bowlers", "last", "faced0", "faced1"), map(int, w[1:9])), id=w[0])
    n = [int(x) for x in w[9:]]
    m["left"], d = n[:m["bowlers"]], n[m["bowlers"]:]         # left: overs that every bowler may still bowl
    # dice[batter][bowler][final overs?][how settled][pressure] is a row of 8 growing numbers
    def rows(sizes, at=0):
        if not sizes: return d[at * 8:at * 8 + 8]
        return [rows(sizes[1:], at * sizes[0] + i) for i in range(sizes[0])]
    m["dice"] = rows([m["batters"], m["bowlers"], 2, 3, 5])
    return m

def play(m, plan, seed, number, tell=None):
    """Plays match `number`. Returns 1 if your team (the bowling side) wins, otherwise 0."""
    luck, t = mix(seed ^ mix(number)), 0
    runs, striker, other, next_in, before = 0, 0, 1, 2, None  # before: what happened on the previous ball
    faced = [m["faced0"], m["faced1"]] + [0] * 9
    balls_left = 6 * m["overs"]
    for i, bowler in enumerate(plan):
        over, ball = m["first"] + i, 0
        while ball < 6:
            x = mix((luck + t) & BIG) % 10000; t += 1         # the luck of this ball, 0 to 9999
            last = x % 10                                     # its last digit, used by your ground rules
            final = 1 if over >= 16 else 0
            settled = 0 if faced[striker] < 6 else 1 if faced[striker] < 18 else 2
            needed = (m["need"] - runs) * 6                   # needed / balls_left = required runs per over
            pressure = sum(needed >= r * balls_left for r in (6, 9, 12, 16))
            row = m["dice"][striker][bowler][final][settled][pressure]
            what = next(k for k in range(8) if x < row[k])
            # ---- your three ground rules, in this order ----
            if before == DOT and what == DOT and last < 3: what = ONE
            if what == FOUR and last < 3: what = THREE
            if over <= 13 and what == FOUR and last < 3: what = ONE
            # ------------------------------------------------
            before = what
            runs += RUNS[what]
            if tell: tell(over, ball, bowler, striker, what, runs)
            if runs >= m["need"]: return 0                    # they reached the target
            if what == EXTRA: continue                        # wide or no-ball: the ball is bowled again
            ball += 1; balls_left -= 1; faced[striker] += 1
            if what == WICKET:
                if next_in >= m["batters"]: return 1          # all out
                striker, next_in = next_in, next_in + 1
            elif RUNS[what] % 2: striker, other = other, striker
        striker, other = other, striker                       # end of the over
    return 1

def legal(m, plan):
    left, before = list(m["left"]), m["last"]
    for b in plan:
        if not 0 <= b < m["bowlers"] or b == before or left[b] == 0: return False
        left[b] -= 1; before = b
    return len(plan) == m["overs"]

if __name__ == "__main__":
    if len(sys.argv) != 6: sys.exit(__doc__)
    m, seed, n = load(sys.argv[2]), int(sys.argv[4]), int(sys.argv[5])
    plans = [[int(x) for x in l.split()] for l in open(sys.argv[3]) if l.strip()]
    if sys.argv[1] == "wins":
        for p in plans: print(sum(play(m, p, seed, k) for k in range(n)) if legal(m, p) else "illegal plan")
    else:
        g = json.load(open("group.json", encoding="utf-8")); says = "no run,1 run,2 runs,3 runs,FOUR!,SIX!,WICKET!,extra".split(",")
        who = g["batters"] if m["first"] == g["first_over"] else [f"batter {i}" for i in range(11)]
        show = lambda over, ball, b, s, what, runs: print(f"{over - 1}.{ball + 1}  {g['bowlers'][b]} to {who[s]}: {says[what]}   ({runs} of {m['need']})")
        print(g["your_team"] if play(m, plans[0], seed, n, show) else g["chasing_team"], "win!")
