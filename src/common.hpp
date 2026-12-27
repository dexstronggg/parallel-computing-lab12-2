#pragma once
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif
#include <mpi.h>
#ifdef _OPENMP
#include <omp.h>
#else
inline int omp_get_max_threads() { return 1; }
inline int omp_get_thread_num() { return 0; }
inline int omp_get_num_threads() { return 1; }
inline void omp_set_dynamic(int) {}
#endif
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

using Vector = std::vector<double>;
const MPI_Comm world = MPI_COMM_WORLD;

struct Team {
    int rank, size, threads;
    Team() {
        MPI_Comm_rank(world, &rank);
        MPI_Comm_size(world, &size);
        omp_set_dynamic(0);
        threads = omp_get_max_threads();
    }

    void prepare(bool hello) const {
        std::vector<int> cpus;
#ifdef _WIN32
        if (std::getenv("LAB_PIN")) {
            DWORD bytes = 0;
            GetLogicalProcessorInformation(nullptr, &bytes);
            std::vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> list(
                bytes / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION));
            if (!GetLogicalProcessorInformation(list.data(), &bytes))
                throw std::runtime_error("CPU topology");
            std::vector<int> extra;
            for (auto item : list) {
                if (item.Relationship != RelationProcessorCore) continue;
                bool first = true;
                for (int bit = 0; bit < 64; ++bit) {
                    if (item.ProcessorMask & (DWORD_PTR(1) << bit)) {
                        (first ? cpus : extra).push_back(bit);
                        first = false;
                    }
                }
            }
            cpus.insert(cpus.end(), extra.begin(), extra.end());
            if (size * threads > int(cpus.size()))
                throw std::runtime_error("Too many workers for pinning");
        }
#endif
        std::vector<int> ids(threads, -1);
        int actual = 0;
        #pragma omp parallel
        {
            int id = omp_get_thread_num();
            #pragma omp single
            actual = omp_get_num_threads();
            bool ok = true;
#ifdef _WIN32
            if (!cpus.empty()) {
                int cpu = cpus[rank * threads + id];
                ok = SetThreadAffinityMask(GetCurrentThread(), DWORD_PTR(1) << cpu) != 0;
            }
#endif
            if (ok) ids[id] = id;
        }
        if (actual != threads || *std::min_element(ids.begin(), ids.end()) < 0)
            throw std::runtime_error("Thread team or affinity mismatch");
        if (hello) {
            for (int r = 0; r < size; ++r) {
                MPI_Barrier(world);
                if (r == rank) {
                    for (int id : ids)
                        std::printf("MPI rank %d of %d, OpenMP thread %d of %d\n",
                                    rank, size, id, actual);
                    std::fflush(stdout);
                }
            }
        }
    }
};

struct Partition {
    int n, count, start;
    std::vector<int> counts, offsets;
    Partition(int length, const Team& team) : n(length) {
        for (int r = 0; r < team.size; ++r) {
            counts.push_back(n/team.size + (r < n%team.size));
            offsets.push_back(r*(n/team.size) + std::min(r, n%team.size));
        }
        count = counts[team.rank];
        start = offsets[team.rank];
    }
};

inline double cpu_seconds() {
#ifdef _WIN32
    FILETIME creation, exit_time, kernel, user;
    if (!GetProcessTimes(GetCurrentProcess(), &creation, &exit_time, &kernel, &user))
        throw std::runtime_error("GetProcessTimes");
    auto seconds = [](FILETIME t) {
        return (4294967296.0*t.dwHighDateTime + t.dwLowDateTime)*1e-7;
    };
    return seconds(kernel) + seconds(user);
#else
    return double(std::clock()) / CLOCKS_PER_SEC;
#endif
}

inline void multiply(const Vector& a, const Vector& x, Vector& y) {
    const int m = int(y.size()), n = int(x.size());
    #pragma omp parallel for schedule(static) if(omp_get_max_threads()>1)
    for (int i = 0; i < m; ++i) {
        double sum = 0;
        const double* row = a.data() + size_t(i)*n;
        for (int j = 0; j < n; ++j) sum += row[j]*x[j];
        y[i] = sum;
    }
}

struct Matvec {
    Partition part;
    Vector a, x, local, result;
    Matvec(int m, int n, const Team& team)
        : part(m, team), a(size_t(part.count)*n), x(n, 1.0), local(part.count),
          result(team.rank == 0 ? m : 0) {
        for (int i = 0; i < part.count; ++i)
            std::fill_n(a.data()+size_t(i)*n, n, double(part.start+i+1));
    }

    int run(double& comm) {
        multiply(a, x, local);
        double start = MPI_Wtime();
        MPI_Gatherv(local.data(), part.count, MPI_DOUBLE, result.data(),
                    part.counts.data(), part.offsets.data(), MPI_DOUBLE, 0, world);
        comm += MPI_Wtime()-start;
        return 1;
    }

    void check() const {
        for (int i = 0; i < int(result.size()); ++i)
            if (result[i] != (i+1)*double(x.size()))
                throw std::runtime_error("Incorrect Ax");
    }
};
