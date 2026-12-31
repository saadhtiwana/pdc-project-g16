// The exact chance to win with a plan. No match is played, so there is no luck in it.
// We carry the chance of every possible situation from ball to ball. A situation is: who bats and for how long,
// how many runs they have, and if the ball before was a dot. The rules are the same as in play() in engine.h.
#pragma once
#include <algorithm>
#include "engine.h"

typedef std::vector<float> Table;               // [pair][dot before?][runs] -> chance

struct Exact {
    struct Pair { int striker, other, next, faced, other_faced; };      // 18 balls or more is all the same
    struct Step { int stay, turn, out; };                               // the pair after a ball. out -1: all out
    struct Odds { float dot[256], steal[256], one[256], two[256], three[256], four[256], six[256], wicket[256], extra[256]; };

    const Match& m;
    const int width;                            // one row: 0 to need-1 runs, then zeros, because there the match is lost
    std::vector<Pair> pairs;
    std::vector<int> stay, turn, out, ends;     // number of the pair after a dot, a single, a wicket, a change of ends
    std::vector<std::vector<int>> possible;     // the pairs that can bat in over i
    std::vector<int> known;                     // all pairs at the start of over i have a smaller number than this
    std::vector<int> number;                    // Pair -> its place in pairs, or -1

    explicit Exact(const Match& match) : m(match), width(m.need + 8), number(11 * 11 * 12 * 19 * 19, -1) {
        if (width > 256) stop("too many runs", m.id);
        find({0, 1, 2, std::min(18, m.faced[0]), std::min(18, m.faced[1])});
        for (size_t n = 0; n < pairs.size(); n++) {                     // pairs grows while we walk through it
            Pair p = pairs[n];
            ends.push_back(find(swapped(p)));
            p.faced = std::min(18, p.faced + 1);
            stay.push_back(find(p));
            turn.push_back(find(swapped(p)));
            out.push_back(p.next < m.batters ? find({p.next, p.other, p.next + 1, 0, p.other_faced}) : -1);
        }
        std::vector<char> now(pairs.size());
        now[0] = 1;
        for (int i = 0; i < m.overs; i++) {
            known.push_back(now.rend() - std::find(now.rbegin(), now.rend(), 1));
            std::vector<char> ever(pairs.size());
            for (int ball = 0; ball < 6; ball++) {
                std::vector<char> then(pairs.size());
                for (size_t n = 0; n < pairs.size(); n++) if (now[n]) {
                    ever[n] = 1;
                    Step s = step(n, ball);
                    then[s.stay] = then[s.turn] = 1;
                    if (s.out >= 0) then[s.out] = 1;
                }
                now = then;
            }
            possible.push_back({});
            for (size_t n = 0; n < pairs.size(); n++) if (ever[n]) possible[i].push_back(n);
        }
        known.push_back(pairs.size());
    }

    // Backwards: from the chances after over i to the chances before it, if this bowler bowls it.
    void back(Table& before, const Table& after, int i, int bowler) const {
        static thread_local Table scratch[2];
        std::vector<float> won(width, 1);
        const Table* next = &after;
        for (int ball = 5; ball >= 0; ball--) {
            Table& now = ball ? scratch[ball % 2] : before;
            now.resize(pairs.size() * 2 * width);
            const std::vector<Odds> all = odds(i, ball, bowler);
            #pragma omp parallel for
            for (size_t k = 0; k < possible[i].size(); k++) {
                const int n = possible[i][k];
                const Step s = step(n, ball);
                const Odds& o = all[kind(n)];
                const float *stays = row(*next, s.stay, 0), *dots = row(*next, s.stay, 1), *turns = row(*next, s.turn, 0);
                const float *outs = s.out < 0 ? won.data() : row(*next, s.out, 0);
                float *any = row(now, n, 0), *dot = row(now, n, 1);
                for (int r = 0; r < m.need; r++)
                    any[r] = o.dot[r] * dots[r] + o.one[r] * turns[r + 1] + o.two[r] * stays[r + 2] + o.three[r] * turns[r + 3]
                           + o.four[r] * stays[r + 4] + o.six[r] * stays[r + 6] + o.wicket[r] * outs[r];
                for (int r = m.need - 1; r >= 0; r--) any[r] += o.extra[r] * any[r + 1];            // bowl it again
                for (int r = 0; r < m.need; r++) dot[r] = any[r] + o.steal[r] * (turns[r + 1] - dots[r]);
            }
            next = &now;
        }
    }

    // Forwards: how likely is every situation after over i? Finished matches disappear.
    void forward(Table& after, const Table& before, int i, int bowler) const {
        Table now = before, then;
        now.resize(pairs.size() * 2 * width);
        for (int ball = 0; ball < 6; ball++) {
            then.assign(now.size(), 0);
            const std::vector<Odds> all = odds(i, ball, bowler);
            for (int n : possible[i]) {
                const Step s = step(n, ball);
                const Odds& o = all[kind(n)];
                float *any = row(now, n, 0), *dot = row(now, n, 1);
                float *stays = row(then, s.stay, 0), *dots = row(then, s.stay, 1), *turns = row(then, s.turn, 0);
                float nobody[256], *outs = s.out < 0 ? nobody : row(then, s.out, 0);
                for (int r = 0; r + 1 < m.need; r++) any[r + 1] += o.extra[r] * (any[r] + dot[r]);
                for (int r = 0; r < m.need; r++) {
                    const float all = any[r] + dot[r], stolen = o.steal[r] * dot[r];
                    dots[r] += o.dot[r] * all - stolen;
                    turns[r + 1] += o.one[r] * all + stolen;
                    stays[r + 2] += o.two[r] * all;
                    turns[r + 3] += o.three[r] * all;
                    stays[r + 4] += o.four[r] * all;
                    stays[r + 6] += o.six[r] * all;
                    outs[r] += o.wicket[r] * all;
                }
            }
            now.swap(then);
        }
        now.resize(known[i + 1] * 2 * width);   // early overs know few pairs: this saves half of the memory
        after.swap(now);
    }

    // The chance to win, when `likely` leads up to an over and `chance` goes on from there.
    double meet(const Table& likely, const Table& chance) const {
        double sum = 0;
        for (size_t start = 0; start < likely.size(); start += width) {
            float part = 0;
            #pragma omp simd reduction(+ : part)
            for (int r = 0; r < m.need; r++) part += likely[start + r] * chance[start + r];
            sum += part;
        }
        return sum;
    }

    Table begin() const { Table t(2 * width); t[0] = 1; return t; }

    Table end() const {                         // the overs are gone and they are not there: won
        Table t(pairs.size() * 2 * width);
        for (size_t start = 0; start < t.size(); start += width) std::fill_n(&t[start], m.need, 1.f);
        return t;
    }

    double chance(const Plan& plan) const {
        Table after = end(), before;
        for (int i = m.overs - 1; i >= 0; i--) back(before, after, i, plan[i]), before.swap(after);
        return after[0];
    }

private:
    static Pair swapped(const Pair& p) { return {p.other, p.striker, p.next, p.other_faced, p.faced}; }

    int find(const Pair& p) {
        int& n = number[(((p.striker * 11 + p.other) * 12 + p.next) * 19 + p.faced) * 19 + p.other_faced];
        if (n < 0) n = pairs.size(), pairs.push_back(p);
        return n;
    }

    Step step(int n, int ball) const {          // after the last ball of the over they also change ends
        if (ball < 5) return {stay[n], turn[n], out[n]};
        return {turn[n], stay[n], out[n] < 0 ? -1 : ends[out[n]]};
    }

    float* row(Table& t, int pair, int dot) const { return &t[(pair * 2 + dot) * width]; }
    const float* row(const Table& t, int pair, int dot) const { return &t[(pair * 2 + dot) * width]; }

    int kind(int n) const { return pairs[n].striker * 3 + (pairs[n].faced >= 6) + (pairs[n].faced >= 18); }

    // How often does everything happen on this ball? For every batter, how settled he is, and all runs.
    std::vector<Odds> odds(int i, int ball, int bowler) const {
        std::vector<Odds> all(m.batters * 3);
        const int left = 6 * (m.overs - i) - ball;
        for (size_t k = 0; k < all.size(); k++) {
            Odds& o = all[k];
            float every[8], low[8];             // low: the last digit is 0, 1 or 2, as in our ground rules
            for (int r = 0, before = -1; r < m.need; r++) {
                const int needed = (m.need - r) * 6;
                const int pressure = (needed >= 6 * left) + (needed >= 9 * left) + (needed >= 12 * left) + (needed >= 16 * left);
                if (pressure != before) count(m.dice[k / 3][bowler][m.first + i >= 16][k % 3][pressure], every, low);
                before = pressure;
                o.dot[r] = every[DOT], o.steal[r] = low[DOT];           // stolen single, only after another dot
                o.one[r] = every[ONE], o.two[r] = every[TWO];
                o.three[r] = every[THREE] + low[FOUR];                  // slow outfield
                o.four[r] = every[FOUR] - low[FOUR];                    // tight field never finds a low four after that
                o.six[r] = every[SIX], o.wicket[r] = every[WICKET], o.extra[r] = every[EXTRA];
            }
        }
        return all;
    }

    static void count(const short* dice, float* every, float* low) {
        for (int what = 0, x = 0; what < 8; what++) {
            int n = 0, l = 0;
            for (; x < dice[what]; x++) n++, l += x % 10 < 3;
            every[what] = n / 10000.f, low[what] = l / 10000.f;
        }
    }
};
