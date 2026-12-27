#!/bin/bash
#SBATCH --job-name=cg12
#SBATCH --nodes=4
#SBATCH --ntasks-per-node=1
#SBATCH --cpus-per-task=14
#SBATCH --hint=nomultithread
#SBATCH --time=00:30:00
set -euo pipefail
cd "$SLURM_SUBMIT_DIR"
nodes=$SLURM_JOB_NUM_NODES
cores=$SLURM_CPUS_PER_TASK
out="report/cluster/$SLURM_JOB_ID"
mkdir -p "$out"
export OMP_DYNAMIC=FALSE OMP_PLACES=cores OMP_PROC_BIND=close
for round in 1 2 3; do
    for threads in 1 "$cores"; do
        per=$((cores / threads))
        exe=hybrid
        if [ "$threads" = 1 ]; then exe=mpi; fi
        export OMP_NUM_THREADS=$threads
        srun --mpi="${MPI_PLUGIN:-pmi2}" --exact --cpu-bind=cores \
            -N "$nodes" -n "$((nodes*per))" --ntasks-per-node="$per" -c "$threads" \
            "./build/$exe" bench "$out/${exe}_$round.csv"
    done
done
