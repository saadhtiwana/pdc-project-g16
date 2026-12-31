// The exact win percentage of every plan, without playing.   chance MATCH PLANS
#include "exact.h"

int main(int argc, char** argv) {
    if (argc != 3) stop("usage", "chance MATCH PLANS");
    Match m = load(argv[1]);
    Exact exact(m);
    for (const Plan& plan : load_plans(argv[2]))
        if (legal(m, plan)) printf("%.4f\n", 100 * exact.chance(plan));
        else puts("illegal plan");
}
