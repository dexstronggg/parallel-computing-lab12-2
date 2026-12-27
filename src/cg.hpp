#pragma once
#include "common.hpp"

struct CG {
    Partition part;
    Vector a, b, x, r, p, ap, full, truth;
    double rhs2 = 0, residual = 0, error = 0;
    explicit CG(int n, const Team& team, bool zero=false)
        : part(n, team), a(size_t(part.count)*n), b(part.count), x(part.count),
          r(part.count), p(part.count), ap(part.count), full(n), truth(n) {
        for (int j = 0; j < n; ++j)
            truth[j] = zero ? 0.0 : (j%23-11)/11.0;
        for (int i = 0; i < part.count; ++i) {
            int k = part.start+i;
            double sum = 0;
            for (int j = 0; j < n; ++j) {
                double v = k == j ? 1.0+3.0*(k%17)/16 : 1.0/(n+std::abs(k-j));
                a[size_t(i)*n+j] = v;
                sum += v*truth[j];
            }
            b[i] = sum;
        }
    }

    double dot(const Vector& u, const Vector& v, double& comm) const {
        double local = 0, total = 0;
        int m = part.count;
        #pragma omp parallel for reduction(+:local) schedule(static) if(omp_get_max_threads()>1)
        for (int i = 0; i < m; ++i) local += u[i]*v[i];
        double start = MPI_Wtime();
        MPI_Allreduce(&local, &total, 1, MPI_DOUBLE, MPI_SUM, world);
        comm += MPI_Wtime()-start;
        return total;
    }

    void gather(const Vector& local, double& comm) {
        double start = MPI_Wtime();
        MPI_Allgatherv(local.data(), part.count, MPI_DOUBLE, full.data(),
                       part.counts.data(), part.offsets.data(), MPI_DOUBLE, world);
        comm += MPI_Wtime()-start;
    }

    int run(double& comm) {
        const int m = part.count;
        std::fill(x.begin(), x.end(), 0.0);
        r = p = b;
        rhs2 = dot(r, r, comm);
        if (rhs2 == 0) return 0;
        double rho = rhs2;
        for (int it = 1; it <= 2*part.n; ++it) {
            gather(p, comm);
            multiply(a, full, ap);
            double denom = dot(p, ap, comm);
            if (!(denom > 0) || !std::isfinite(denom))
                throw std::runtime_error("Invalid CG denominator");
            const double alpha = rho/denom;
            #pragma omp parallel for schedule(static) if(omp_get_max_threads()>1)
            for (int i = 0; i < m; ++i) {
                x[i] += alpha*p[i];
                r[i] -= alpha*ap[i];
            }
            double next = dot(r, r, comm);
            if (!std::isfinite(next)) throw std::runtime_error("Invalid residual");
            if (next <= 1e-20*rhs2) {
                gather(x, comm);
                return it;
            }
            const double beta = next/rho;
            #pragma omp parallel for schedule(static) if(omp_get_max_threads()>1)
            for (int i = 0; i < m; ++i) p[i] = r[i] + beta*p[i];
            rho = next;
        }
        throw std::runtime_error("No convergence");
    }

    void check() {
        double unused = 0;
        gather(x, unused);
        multiply(a, full, ap);
        for (int i = 0; i < part.count; ++i) ap[i] -= b[i];
        double diff = 0, norm = 0;
        for (int i = 0; i < part.n; ++i) {
            double e = full[i]-truth[i];
            diff += e*e;
            norm += truth[i]*truth[i];
        }
        residual = std::sqrt(dot(ap, ap, unused)/(rhs2 ? rhs2 : 1));
        error = std::sqrt(diff/(norm ? norm : 1));
        if (!(residual < 1.01e-10 && error < 1e-9))
            throw std::runtime_error("Incorrect CG solution");
    }
};
