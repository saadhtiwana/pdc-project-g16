// Looks for the best plan until the time is up.   mpirun -np P search MATCH SECONDS
#include <mpi.h>
#include <random>
#include "engine.h"

int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);
    const double start = MPI_Wtime();
    if (argc != 3) stop("usage", "search MATCH SECONDS");
    int rank;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    Match m = load(argv[1]);
    std::mt19937 rng(rank);                     // every process tries other plans

    struct { double wins; int rank; } mine = {-1, rank}, top;
    Plan best(m.overs), plan(m.overs);
    while (MPI_Wtime() - start < atof(argv[2]) - 1) {
        do for (int& b : plan) b = rng() % m.bowlers; while (!legal(m, plan));
        double w = wins(m, plan, 1, 0, 2000);
        if (w > mine.wins) mine.wins = w, best = plan;
    }

    // Who has the best plan? He sends it to everybody.
    MPI_Allreduce(&mine, &top, 1, MPI_DOUBLE_INT, MPI_MAXLOC, MPI_COMM_WORLD);
    MPI_Bcast(best.data(), m.overs, MPI_INT, top.rank, MPI_COMM_WORLD);
    if (rank == 0) {
        printf("PLAN");
        for (int b : best) printf(" %d", b);
        puts("");
    }
    MPI_Finalize();
}
