# Doosra

![One simulated match with two bowling plans. The captain's plan loses off an extra in the last over, ours wins by 8 runs.](docs/doosra.webp)

A doosra is the ball that turns the other way. This is the other plan.

Lahore Qalandars v Islamabad United, PSL 2020. Six overs of the chase are gone, Islamabad need 132 from 84 balls, and in real life they got them. There were 25,156,920,432 legal ways for Lahore to bowl those last 14 overs. Doosra looks for the best one in a minute.

| Plan | Overs 7 to 20 | Lahore win |
| --- | --- | --- |
| The captain's | `1 4 5 4 3 5 4 2 0 4 3 0 3 2` | 66.1% |
| Doosra's | `1 6 4 1 6 1 6 2 6 4 2 0 4 0` | **75.4%** |

The replay above is one simulated match, with the same luck for both plans. Watch it ball by ball, or [with sound](docs/doosra.mp4):

```bash
cd group
python3 cricket.py watch match.txt captain.txt 5 3
python3 cricket.py watch match.txt ../plan.txt 5 3
```

## How it searches

1. Four processes start from four random plans. Each one changes an over or two and keeps the change if Lahore win more.
2. Every plan plays the **same** matches. The better plan wins the comparison, not the luckier one.
3. A new plan gets a quick look of 2,000 matches. Only a promising one gets 20,000.
4. After 300 changes that do not help, a process jumps a few steps away from its best plan and climbs again.
5. In the last seconds all processes play the finalists together, with new luck, and the winner is printed.

Trying random plans for the same minute reaches 73.5%. Climbing reaches 75.2%. Every version and its result is in [experiments.csv](experiments.csv).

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
mpirun -np 4 engine/search group/match.txt 60              # find a plan
engine/omp group/match.txt plan.txt 1 200000               # count its wins
mpirun -np 4 engine/where group/match.txt plan.txt 1 200000   # where is the match lost?
```

Or in Docker, with nothing to install:

```bash
docker build -t doosra . && docker run --rm doosra mpirun --oversubscribe -np 4 engine/search group/match.txt 60
```

On a laptop, one core plays 1.28 million matches a second. Four threads are 3.8 times faster, four processes 3.6 times.

## What is where

| | |
| --- | --- |
| [engine/engine.h](engine/engine.h) | One match, ball by ball, with our three ground rules. Every program uses it |
| [engine/search.cpp](engine/search.cpp) | The search |
| `engine/omp.cpp` `mpi.cpp` `gpu.cu` | The same matches on threads, processes and a GPU |
| [engine/where.cpp](engine/where.cpp) | In which over is the match lost? |
| [live/](live) [Jenkinsfile](Jenkinsfile) [jenkins/](jenkins) | The page and everything that updates it |
| [cloud.sh](cloud.sh) | Sets up the two AWS machines |

## What it does not know

The pitch, the dew, an injury, a captain's nerve. It has 11 seasons of PSL averages and a lot of dice. It proves no captain wrong, and it is not for betting.

Malik Saad Hayat and Areej Jawad Khan, group G16, COMSATS University Islamabad. Ball data from [Cricsheet](https://cricsheet.org) (Open Data Commons Attribution Licence). Stadium footage made with ImagineArt.
