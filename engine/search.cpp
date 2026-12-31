// Looks for the best plan until the time is up.   mpirun -np P search MATCH SECONDS
//
// 1. Work out exactly what every single change of the plan would gain: this bowler in that over.
// 2. Add up these gains to guess all other plans, and go through the legal ones from the best guess down.
// 3. Work out their exact chance. A better plan? Back to 1 with that one.
// The processes share the changes in 1 and the plans in 3. The threads share the situations inside exact.h.
#include <mpi.h>
#include <queue>
#include <set>
#include <unordered_map>
#include "exact.h"

// All legal plans, the best guess first.
class Ranking {
    struct Start { double hope, gain; Plan plan; int left; bool operator<(const Start& o) const { return hope < o.hope; } };
    const Match& m;
    const std::vector<double> gain;             // [over * bowlers + bowler]
    std::vector<int> unit;                      // left / unit[b] % (m.left[b] + 1): the overs that b still has
    std::unordered_map<int, double> known;
    std::priority_queue<Start> queue;

    bool can(int left, int before, int b) const { return b != before && left / unit[b] % (m.left[b] + 1); }

    // The most that the overs from i on can gain. So a start of a plan is never hoped to be worse than it is.
    double rest(int i, int left, int before) {
        if (i == m.overs) return 0;
        auto [place, fresh] = known.try_emplace(left * 12 + before + 1, -1e9);
        if (!fresh) return place->second;
        double most = -1e9;
        for (int b = 0; b < m.bowlers; b++)
            if (can(left, before, b)) most = std::max(most, gain[i * m.bowlers + b] + rest(i + 1, left - unit[b], b));
        return known[left * 12 + before + 1] = most;
    }

public:
    Ranking(const Match& match, const std::vector<double>& gains) : m(match), gain(gains) {
        int all = 1;
        for (int b = 0; b < m.bowlers; b++) unit.push_back(all), all *= m.left[b] + 1;
        queue.push({0, 0, {}, all - 1});
    }

    Plan next() {                               // empty when there are no more plans
        while (!queue.empty()) {
            const Start s = queue.top();
            queue.pop();
            const int i = s.plan.size(), before = i ? s.plan.back() : m.last;
            if (i == m.overs) return s.plan;
            for (int b = 0; b < m.bowlers; b++) if (can(s.left, before, b)) {
                Start longer = {0, s.gain + gain[i * m.bowlers + b], s.plan, s.left - unit[b]};
                longer.hope = longer.gain + rest(i + 1, longer.left, b);
                longer.plan.push_back(b);
                if (longer.hope > -1e8) queue.push(longer);
            }
        }
        return {};
    }
};

int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);
    const double start = MPI_Wtime();
    if (argc != 3) stop("usage", "search MATCH SECONDS");
    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    const Match m = load(argv[1]);
    const Exact exact(m);
    const double seconds = atof(argv[2]) - 1.5;

    // Is there time for one more round? Process 0 decides, so nobody waits for one that has stopped.
    double last = 0, longest = 0;
    auto time_left = [&] {
        const double now = MPI_Wtime() - start;
        longest = std::max(longest, now - last), last = now;
        int yes = now + longest < seconds;
        MPI_Bcast(&yes, 1, MPI_INT, 0, MPI_COMM_WORLD);
        return yes;
    };

    std::vector<double> gain(m.overs * m.bowlers);
    Plan best = Ranking(m, gain).next();        // any legal plan
    double chance = exact.chance(best);
    std::set<Plan> seen = {best};

    for (bool better = true; better && time_left();) {
        std::vector<Table> likely = {exact.begin()};
        for (int i = 0; i + 1 < m.overs; i++) likely.push_back({}), exact.forward(likely[i + 1], likely[i], i, best[i]);
        Table after = exact.end(), before;
        std::fill(gain.begin(), gain.end(), 0);
        for (int i = m.overs - 1; i >= 0; i--) {
            for (int b = 0; b < m.bowlers; b++) if (b != best[i] && (i * m.bowlers + b) % size == rank) {
                exact.back(before, after, i, b);
                gain[i * m.bowlers + b] = exact.meet(likely[i], before);
            }
            exact.back(before, after, i, best[i]);
            const double same = exact.meet(likely[i], before);
            for (int b = 0; b < m.bowlers; b++) if (b != best[i] && (i * m.bowlers + b) % size == rank) gain[i * m.bowlers + b] -= same;
            before.swap(after);
        }
        MPI_Allreduce(MPI_IN_PLACE, gain.data(), gain.size(), MPI_DOUBLE, MPI_SUM, MPI_COMM_WORLD);

        Ranking ranking(m, gain);
        for (better = false; !better && time_left();) {
            std::vector<Plan> plans;            // one for every process
            for (Plan p; (int)plans.size() < size && !(p = ranking.next()).empty();) if (seen.insert(p).second) plans.push_back(p);
            if (plans.empty()) break;           // every legal plan has been checked
            struct { double chance; int rank; } mine = {0, rank}, top;
            if (rank < (int)plans.size()) mine.chance = exact.chance(plans[rank]);
            MPI_Allreduce(&mine, &top, 1, MPI_DOUBLE_INT, MPI_MAXLOC, MPI_COMM_WORLD);
            if (top.chance > chance) chance = top.chance, best = plans[top.rank], better = true;
        }
    }

    if (rank == 0) {
        printf("%d plans checked, %.4f%% wins\nPLAN", (int)seen.size(), 100 * chance);
        for (int b : best) printf(" %d", b);
        puts("");
    }
    MPI_Finalize();
}
