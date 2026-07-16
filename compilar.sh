#!/bin/bash
# =========================================================================
# compilar.sh  -  Compila el prototipo MPI de checkpoint/rollback.
# Requiere OpenMPI o MPICH (proporciona el compilador 'mpicc').
# =========================================================================
set -e

echo ">> Compilando checkpoint_mpi.c ..."
mpicc -Wall -O2 -o checkpoint_mpi checkpoint_mpi.c
echo ">> Listo. Ejecutable: ./checkpoint_mpi"
