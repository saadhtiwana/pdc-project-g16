// The rules of our match, copied step by step from play() in group/cricket.py.
// Every program includes this file, so a rule changes in one place only.
#pragma once
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <vector>
#include "luck.h"

enum { DOT, ONE, TWO, THREE, FOUR, SIX, WICKET, EXTRA };
typedef std::vector<int> Plan;                  // a bowler for every over

struct Match {
    char id[64];
    int need, overs, first, batters, bowlers, last, faced[2];
    int left[11];                               // overs each bowler may still bowl
    short dice[11][11][2][3][5][8];             // batter, bowler, final overs?, settled, pressure
};

struct Quiet { BOTH void operator()(int, int, int, int) const {} };

// Returns 1 if the bowling side wins. tell() hears about every ball.
template <class Tell>
BOTH inline int play(const Match& m, const int* plan, u64 seed, u64 number, Tell&& tell) {
    const int RUNS[8] = {0, 1, 2, 3, 4, 6, 0, 1};
    const u64 luck = match_luck(seed, number);
    int faced[11] = {m.faced[0], m.faced[1]};
    int striker = 0, other = 1, next = 2, before = -1;
    int runs = 0, t = 0, left = 6 * m.overs;

    for (int i = 0; i < m.overs; i++) {
        const int over = m.first + i;
        for (int ball = 0; ball < 6;) {
            const int x = ball_luck(luck, t++), last = x % 10;

            // Which row of the dice?
            const int settled = (faced[striker] >= 6) + (faced[striker] >= 18);
            const int needed = (m.need - runs) * 6;
            const int pressure = (needed >= 6 * left) + (needed >= 9 * left)
                               + (needed >= 12 * left) + (needed >= 16 * left);
            const short* row = m.dice[striker][plan[i]][over >= 16][settled][pressure];
            int what = 0;                       // counting has no branch to guess wrong
            for (int k = 0; k < 7; k++) what += x >= row[k];

            // Our three ground rules. The order matters.
            if (before == DOT && what == DOT && last < 3) what = ONE;       // stolen single
            if (what == FOUR && last < 3) what = THREE;                     // slow outfield
            if (over <= 13 && what == FOUR && last < 3) what = ONE;         // tight field

            before = what;
            runs += RUNS[what];
            tell(i, what, RUNS[what], runs);
            if (runs >= m.need) return 0;
            if (what == EXTRA) continue;        // wide or no-ball: bowl it again

            ball++, left--, faced[striker]++;
            if (what == WICKET) {
                if (next >= m.batters) return 1;
                striker = next++;
            } else if (RUNS[what] % 2) {
                int s = striker; striker = other; other = s;
            }
        }
        int s = striker; striker = other; other = s;
    }
    return 1;
}

// Wins of a plan in matches from..to-1, on all threads.
inline long long wins(const Match& m, const Plan& plan, u64 seed, long long from, long long to) {
    long long won = 0;
    #pragma omp parallel for reduction(+ : won)
    for (long long k = from; k < to; k++) won += play(m, plan.data(), seed, k, Quiet());
    return won;
}

inline bool legal(const Match& m, const Plan& plan) {
    Plan left(m.left, m.left + m.bowlers);
    int before = m.last;
    for (int b : plan) {
        if (b < 0 || b >= m.bowlers || b == before || left[b]-- == 0) return false;
        before = b;
    }
    return (int)plan.size() == m.overs;
}

inline void stop(const char* why, const char* what) {
    fprintf(stderr, "%s: %s\n", why, what);
    exit(1);
}

inline Match load(const char* file) {
    static Match m;                             // static: starts as zeros
    std::ifstream in(file);
    in.width(sizeof m.id);
    in >> m.id >> m.need >> m.overs >> m.first >> m.batters >> m.bowlers >> m.last >> m.faced[0] >> m.faced[1];
    if (!in || m.batters > 11 || m.bowlers > 11) stop("not a match file", file);
    for (int b = 0; b < m.bowlers; b++) in >> m.left[b];
    for (int s = 0; s < m.batters; s++)
        for (int b = 0; b < m.bowlers; b++)
            for (int k = 0; k < 2 * 3 * 5 * 8; k++) in >> (&m.dice[s][b][0][0][0][0])[k];
    if (!in) stop("match file is too short", file);
    return m;
}

inline std::vector<Plan> load_plans(const char* file) {
    std::ifstream in(file);
    if (!in) stop("cannot read", file);
    std::vector<Plan> plans;
    for (std::string line; std::getline(in, line);) {
        std::istringstream words(line);
        Plan p;
        for (int b; words >> b;) p.push_back(b);
        if (!p.empty()) plans.push_back(p);
    }
    return plans;
}
