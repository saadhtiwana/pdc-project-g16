g++ -O3 -fopenmp omp.cpp -o omp
mpicxx -O3 -fopenmp mpi.cpp -o mpi
mpicxx -O3 where.cpp -o where
mpicxx -O3 -fopenmp -std=c++17 search.cpp -o search
g++ -O3 -fopenmp chance.cpp -o chance
nvcc -O3 gpu.cu -o gpu
