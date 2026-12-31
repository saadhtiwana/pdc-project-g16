g++ -O3 -fopenmp omp.cpp -o omp
mpicxx -O3 -fopenmp mpi.cpp -o mpi
mpicxx -O3 where.cpp -o where
mpicxx -O3 -fopenmp search.cpp -o search
nvcc -O3 gpu.cu -o gpu
