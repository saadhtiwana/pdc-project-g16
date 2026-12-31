# Doosra

![One simulated match with two bowling plans. The captain's plan loses off an extra in the last over, ours wins by 10 runs.](docs/doosra.webp)

A doosra is the ball that turns the other way. This is the other plan.

Lahore Qalandars v Islamabad United, PSL 2020. Six overs of the chase are gone, Islamabad need 132 from 84 balls, and in real life they got them. There were 25,156,920,432 legal ways for Lahore to bowl those last 14 overs. Doosra finds its best one in seconds, and leaves nothing to luck.

| Plan | Overs 7 to 20 | Lahore win |
| --- | --- | --- |
| The captain's | `1 4 5 4 3 5 4 2 0 4 3 0 3 2` | 65.9% |
| Doosra's | `1 4 6 1 6 1 6 2 6 2 4 0 4 0` | **75.3%** |

The replay above is one simulated match, with the same luck for both plans. Watch it ball by ball, or [with sound](docs/doosra.mp4):

```bash
cd group
python3 cricket.py watch match.txt captain.txt 5 3
python3 cricket.py watch match.txt ../plan.txt 5 3
```

## How it searches

The usual way is to play each plan thousands of times and count. But the best plans are only 0.02 points apart, and to see that through the luck you need millions of matches for every plan.

So Doosra does not play. The dice are known, so it carries the chance of every possible situation from ball to ball: who bats, how settled they are, the runs, the ball before. After the last ball it has the exact chance to win, in about 0.2 seconds.

| Plan | 40 million matches | Exact |
| --- | --- | --- |
| The captain's | 65.911% ± 0.008 | 65.913% |
| Our best from a long search by playing | 75.326% ± 0.007 | 75.320% |

The search builds on that:

1. Take any legal plan. Work out exactly what every single change would gain: this bowler in that over.
2. Add up those gains to guess every other plan, and walk through the legal ones from the best guess down.
3. Work out their exact chance. If one is better, start again from there.

Most starts need one round. All five random starts we tried ended at the same plan, 75.336%, and it beats the best one from our long search by playing. With four overs left it checks every legal plan in under a second and stops, so there the answer is certain.

Random plans for the same minute reach 73.5%, climbing with played matches 75.2%. Every version is in [experiments.csv](experiments.csv).

## From a new score to the captain's page

```
live/now.txt ─ push ─▶ webhook ─▶ Jenkins ─▶ build, then test against known answers
                                                          │
          two copies of the page ◀─ danger over ◀─ search on both machines (MPIJob)
```

A wrong answer in the test stops everything, and the page keeps its old advice. The page is at port 8000: `/` for people, `/advice` for programs.

## Run it

Ubuntu 24.04 with g++ and OpenMPI:

```bash
bash engine/build.sh
python3 test_engine.py                                     # are all answers right?
mpirun -np 4 engine/search group/match.txt 20              # find a plan
engine/omp group/match.txt plan.txt 1 200000               # count its wins
engine/chance group/match.txt plan.txt                     # its exact chance
mpirun -np 4 engine/where group/match.txt plan.txt 1 200000   # where is the match lost?
```

Or in Docker, with nothing to install:

```bash
docker build -t doosra . && docker run --rm doosra mpirun --oversubscribe -np 4 engine/search group/match.txt 20
```

On a laptop, one core plays 1.28 million matches a second. Four threads are 3.8 times faster, four processes 3.6 times.

## What is where

| | |
| --- | --- |
| [engine/engine.h](engine/engine.h) | One match, ball by ball, with our three ground rules. Every program uses it |
| [engine/exact.h](engine/exact.h) | The exact chance of a plan, without playing |
| [engine/search.cpp](engine/search.cpp) | The search |
| `engine/omp.cpp` `mpi.cpp` `gpu.cu` | The same matches on threads, processes and a GPU |
| [engine/where.cpp](engine/where.cpp) | In which over is the match lost? |
| [live/](live) [Jenkinsfile](Jenkinsfile) [jenkins/](jenkins) | The page and everything that updates it |
| [cloud.sh](cloud.sh) | Sets up the two AWS machines |

## What it does not know

The pitch, the dew, an injury, a captain's nerve. It has 11 seasons of PSL averages and a lot of dice. It proves no captain wrong, and it is not for betting.

Malik Saad Hayat and Areej Jawad Khan, group G16, COMSATS University Islamabad. Ball data from [Cricsheet](https://cricsheet.org) (Open Data Commons Attribution Licence). Stadium footage made with ImagineArt.
