#include "cg.hpp"
#include <fstream>
#include <type_traits>
#include <iomanip>

template<class Task>
void measure(Task& task, const Team& team, std::ofstream& out, const char* name,
             int m, int n, int trials) {
    double comm = 0;
    MPI_Barrier(world);
    double start = MPI_Wtime();
    int steps = task.run(comm);
    double dt = MPI_Wtime()-start;
    MPI_Allreduce(MPI_IN_PLACE, &dt, 1, MPI_DOUBLE, MPI_MAX, world);
    task.check();
    int repeat = std::clamp(int(0.10/std::max(dt, 1e-6)), 1, 2000);
    for (int trial = 1; trial <= trials; ++trial) {
        comm = 0;
        MPI_Barrier(world);
        double cpu = cpu_seconds();
        start = MPI_Wtime();
        for (int j = 0; j < repeat; ++j) {
            if (task.run(comm) != steps) throw std::runtime_error("Iteration mismatch");
        }
        double elapsed = MPI_Wtime()-start;
        double totals[2] = {cpu_seconds()-cpu, comm};
        MPI_Allreduce(MPI_IN_PLACE, &elapsed, 1, MPI_DOUBLE, MPI_MAX, world);
        MPI_Allreduce(MPI_IN_PLACE, totals, 2, MPI_DOUBLE, MPI_SUM, world);
        task.check();
        if (team.rank == 0) {
            double residual = 0, error = 0;
            if constexpr (std::is_same_v<Task, CG>) {
                residual = task.residual;
                error = task.error;
            }
            out << name << ',' << m << ',' << n << ',' << team.size << ','
                << team.threads << ',' << trial << ',' << repeat << ',' << steps
                << ',' << elapsed << ',' << totals[0] << ',' << totals[1]
                << ',' << residual << ',' << error << '\n';
        }
    }
}

void check(const Team& team) {
    double comm = 0;
    for (int m : {3, 37, 1000, 1003}) {
        Matvec task(m, m == 1000 ? m : 51, team);
        task.run(comm);
        task.check();
        CG cg(m, team);
        int steps = cg.run(comm);
        cg.check();
        if (!team.rank)
            std::printf("n=%d steps=%d residual=%.4e error=%.4e\n",
                        m, steps, cg.residual, cg.error);
    }
    CG zero(37, team, true);
    if (zero.run(comm)) throw std::runtime_error("Zero RHS");
    zero.check();
}

int main(int argc, char** argv) {
    int provided = 0;
    MPI_Init_thread(&argc, &argv, MPI_THREAD_FUNNELED, &provided);
    try {
        if (provided < MPI_THREAD_FUNNELED) throw std::runtime_error("MPI thread level");
        Team team;
        const std::string mode = argc > 1 ? argv[1] : "hello";
        team.prepare(mode == "hello");
        if (mode == "check") check(team);
        else if (mode == "bench" && argc >= 3) {
            std::ofstream out;
            if (!team.rank) {
                out.open(argv[2]);
                if (!out) throw std::runtime_error("Cannot open output file");
                out << "task,m,n,p,t,trial,repeat,steps,wall,cpu,mpi,residual,error\n"
                    << std::setprecision(16);
            }
            for (int n : {512, 2048, 4096}) {
                Matvec mat(n*2, n/2, team);
                measure(mat, team, out, "ax", n*2, n/2, 3);
            }
            for (int n : {512, 2048, 4096}) {
                CG cg(n, team);
                measure(cg, team, out, "cg", n, n, 3);
            }
            if (!team.rank && !out.flush()) throw std::runtime_error("CSV write");
        } else if (mode != "hello") {
            throw std::runtime_error("Usage: lab hello | check | bench output.csv");
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        MPI_Abort(world, 1);
    }
    MPI_Finalize();
    return 0;
}
