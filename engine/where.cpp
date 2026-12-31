// Where is the match lost? One line per over: over,bowler,balls,runs,wickets,lost
//   mpirun -np P where MATCH PLAN SEED N
#include <mpi.h>
#include "engine.h"

enum { BALLS, RUNS, WICKETS, LOST };

int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);
    if (argc != 5) stop("usage", "where MATCH PLAN SEED N");
    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    Match m = load(argv[1]);
    std::vector<Plan> plans = load_plans(argv[2]);
    if (plans.empty() || !legal(m, plans[0])) stop("illegal plan", argv[2]);
    u64 seed = strtoull(argv[3], 0, 10);
    long long n = atoll(argv[4]);

    long long mine[20][4] = {}, all[20][4];
    auto note = [&](int i, int what, int scored, int runs) {
        mine[i][BALLS] += what != EXTRA;
        mine[i][RUNS] += scored;
        mine[i][WICKETS] += what == WICKET;
        mine[i][LOST] += runs >= m.need;
    };
    for (long long k = rank; k < n; k += size) play(m, plans[0].data(), seed, k, note);
    MPI_Reduce(mine, all, 20 * 4, MPI_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);

    for (int i = 0; rank == 0 && i < m.overs; i++)
        printf("%d,%d,%lld,%lld,%lld,%lld\n", m.first + i, plans[0][i],
               all[i][BALLS], all[i][RUNS], all[i][WICKETS], all[i][LOST]);
    MPI_Finalize();
}
