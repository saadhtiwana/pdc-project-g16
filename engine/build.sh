g++ -O3 -fopenmp omp.cpp -o omp
mpicxx -O3 -fopenmp mpi.cpp -o mpi
mpicxx -O3 where.cpp -o where
