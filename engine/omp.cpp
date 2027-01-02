// Counts the wins of each plan, splitting the matches across CPU threads.   omp MATCH PLANS SEED N
#include "engine.h"

int main(int argc, char** argv) {
    if (argc != 5) stop("usage", "omp MATCH PLANS SEED N");
    Match m = load(argv[1]);
    u64 seed = strtoull(argv[3], 0, 10);
    for (Plan& p : load_plans(argv[2]))
        if (legal(m, p)) printf("%lld\n", wins(m, p, seed, 0, atoll(argv[4])));
        else puts("illegal plan");
}
