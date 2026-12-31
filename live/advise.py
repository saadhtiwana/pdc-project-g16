"""Runs in the launcher of the MPIJob. Both machines search, count the wins of the plan and find the danger over.
The last line it prints is the advice for the page."""
import json, os, subprocess

MATCH, SECONDS, MATCHES = "live/now.txt", os.getenv("SECONDS_TO_SEARCH", "180"), 1000000

def everywhere(command, plan=""):
    """Run on both machines. The plan travels as a variable, because the machines share no files."""
    return subprocess.run(["mpirun", "--bind-to", "none", "-x", "OMP_NUM_THREADS", "-x", "PLAN", "bash", "-c", command],
                          env={**os.environ, "PLAN": plan}, stdout=subprocess.PIPE, text=True, check=True).stdout

plan = everywhere(f"engine/search {MATCH} {SECONDS}").split("PLAN ")[1].strip()
wins = int(everywhere(f"engine/mpi {MATCH} <(echo $PLAN) 2027 {MATCHES}", plan))
rows = [[int(x) for x in line.split(",")] for line in everywhere(f"engine/where {MATCH} <(echo $PLAN) 2027 {MATCHES}", plan).split()]

match_id, need, overs, first, batters = open(MATCH).readline().split()[:5]
print(json.dumps({
    "group": json.load(open("group/group.json"))["group"],
    "match_id": match_id,
    "plan": [int(b) for b in plan.split()],
    "win_percent": round(100 * wins / MATCHES, 2),
    "danger_over": max(rows, key=lambda row: row[5])[0],
    "build": os.environ["BUILD"],
    # the rest is only for the people who look at the page
    "need": int(need), "balls": 6 * int(overs), "wickets": 11 - int(batters),
    "lost": [row[5] / MATCHES for row in rows], "first_over": int(first),
}))
