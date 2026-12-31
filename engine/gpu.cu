// Wins of every plan, on the GPU.   gpu MATCH PLANS SEED N
#include "engine.h"

const int BLOCKS = 4096, THREADS = 256;

// One GPU thread plays every match number that belongs to it, and reports once at the end.
__global__ void innings(const Match* m, const int* plan, u64 seed, u64 n, u64* won) {
    u64 mine = 0;
    for (u64 k = blockIdx.x * (u64)THREADS + threadIdx.x; k < n; k += (u64)BLOCKS * THREADS)
        mine += play(*m, plan, seed, k, Quiet());
    if (mine) atomicAdd(won, mine);
}

void check(cudaError_t e) { if (e != cudaSuccess) stop("GPU", cudaGetErrorString(e)); }

int main(int argc, char** argv) {
    if (argc != 5) stop("usage", "gpu MATCH PLANS SEED N");
    Match m = load(argv[1]), *match;
    u64 seed = strtoull(argv[3], 0, 10), n = strtoull(argv[4], 0, 10), *won;
    int* plan;
    check(cudaMalloc(&match, sizeof m));
    check(cudaMalloc(&plan, sizeof(int) * m.overs));
    check(cudaMalloc(&won, sizeof *won));
    check(cudaMemcpy(match, &m, sizeof m, cudaMemcpyHostToDevice));

    for (Plan& p : load_plans(argv[2])) {
        if (!legal(m, p)) { puts("illegal plan"); continue; }
        u64 total = 0;
        check(cudaMemcpy(plan, p.data(), sizeof(int) * m.overs, cudaMemcpyHostToDevice));
        check(cudaMemset(won, 0, sizeof *won));
        innings<<<BLOCKS, THREADS>>>(match, plan, seed, n, won);
        check(cudaMemcpy(&total, won, sizeof total, cudaMemcpyDeviceToHost));   // also waits for the GPU
        printf("%llu\n", total);
    }
}
