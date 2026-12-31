// Looks for the best plan until the time is up.   mpirun -np P search MATCH SECONDS
//
// Every process climbs alone: change one or two overs of a plan, keep the change if it wins more,
// and jump away when no change helps. In the last seconds all processes judge the finalists together.
#include <mpi.h>
#include <algorithm>
#include <random>
#include "engine.h"

const int QUICK = 2000, SURE = 20000;           // matches for a first look, and for a decision

int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);
    const double start = MPI_Wtime();
    if (argc != 3) stop("usage", "search MATCH SECONDS");
    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    Match m = load(argv[1]);
    std::mt19937 rng(rank);
    const double end = atof(argv[2]) - 1, climbing = end * 0.85;
    auto clock = [&] { return MPI_Wtime() - start; };

    // All plans play the same matches, so the better plan wins and not the luckier one.
    auto score = [&](const Plan& p, int n) { return (double)wins(m, p, 1, 0, n) / n; };
    auto change = [&](Plan p) {
        Plan q;
        do {
            q = p;
            int i = rng() % m.overs;
            if (rng() % 2) q[i] = rng() % m.bowlers;
            else std::swap(q[i], q[rng() % m.overs]);
        } while (q == p || !legal(m, q));
        return q;
    };

    Plan plan(m.overs), best;
    do for (int& b : plan) b = rng() % m.bowlers; while (!legal(m, plan));
    double quick = score(plan, QUICK), sure = score(plan, SURE), top = 0;
    for (int failed = 0; clock() < climbing;) {
        Plan next = change(plan);
        double q = score(next, QUICK), s = q > quick - 0.01 ? score(next, SURE) : 0;
        if (s > sure) plan = next, quick = q, sure = s, failed = 0;
        else failed++;
        if (sure > top) top = sure, best = plan;
        if (failed > 300) {                     // stuck: start again near the best plan
            plan = change(change(change(best)));
            quick = score(plan, QUICK), sure = score(plan, SURE), failed = 0;
        }
    }

    // The final: every process plays its share of every finalist, with new luck.
    std::vector<int> finalists(size * m.overs);
    MPI_Allgather(best.data(), m.overs, MPI_INT, finalists.data(), m.overs, MPI_INT, MPI_COMM_WORLD);
    std::vector<long long> mine(size), all(size);
    for (long long from = rank * 1000; ; from += size * 1000) {
        int more = clock() < end;
        MPI_Bcast(&more, 1, MPI_INT, 0, MPI_COMM_WORLD);
        if (!more) break;
        for (int i = 0; i < size; i++)
            mine[i] += wins(m, Plan(&finalists[i * m.overs], &finalists[i * m.overs] + m.overs), 2, from, from + 1000);
    }
    MPI_Reduce(mine.data(), all.data(), size, MPI_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);

    if (rank == 0) {
        int winner = std::max_element(all.begin(), all.end()) - all.begin();
        printf("PLAN");
        for (int i = 0; i < m.overs; i++) printf(" %d", finalists[winner * m.overs + i]);
        puts("");
    }
    MPI_Finalize();
}
