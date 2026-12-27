#!/bin/bash
#SBATCH --job-name=hello12
#SBATCH --nodes=2
#SBATCH --ntasks-per-node=1
#SBATCH --cpus-per-task=4
#SBATCH --time=00:03:00
set -euo pipefail
cd "$SLURM_SUBMIT_DIR"
export OMP_NUM_THREADS=$SLURM_CPUS_PER_TASK
export OMP_DYNAMIC=FALSE OMP_PLACES=cores OMP_PROC_BIND=close
srun --mpi="${MPI_PLUGIN:-pmi2}" --cpu-bind=cores ./build/hybrid hello
