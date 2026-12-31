// Wins of every plan, shared by P processes.   mpirun -np P mpi MATCH PLANS SEED N
#include <mpi.h>
#include "engine.h"

int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);
    if (argc != 5) stop("usage", "mpi MATCH PLANS SEED N");
    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    Match m = load(argv[1]);
    std::vector<Plan> plans = load_plans(argv[2]);
    u64 seed = strtoull(argv[3], 0, 10);
    long long n = atoll(argv[4]);

    // Every process plays its own slice of the matches, then the wins are added up.
    std::vector<long long> mine(plans.size()), all(plans.size());
    for (size_t i = 0; i < plans.size(); i++)
        if (legal(m, plans[i])) mine[i] = wins(m, plans[i], seed, n * rank / size, n * (rank + 1) / size);
    MPI_Reduce(mine.data(), all.data(), plans.size(), MPI_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);

    for (size_t i = 0; rank == 0 && i < plans.size(); i++)
        if (legal(m, plans[i])) printf("%lld\n", all[i]);
        else puts("illegal plan");
    MPI_Finalize();
}
