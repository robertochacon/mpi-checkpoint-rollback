#!/bin/bash
# =========================================================================
# ejecutar.sh  -  Demuestra el ciclo completo: fallo + rollback recovery.
#
#   1a ejecucion: corre hasta la iteracion del fallo y aborta (deja los
#                 checkpoints de la ultima iteracion coordinada en disco).
#   2a ejecucion: al reiniciar, cada proceso detecta su checkpoint, hace
#                 rollback y completa el computo.
#
# Uso:   ./ejecutar.sh [NUM_PROCESOS]     (por defecto 3)
# =========================================================================
NP=${1:-3}

# OpenMPI a veces exige esta bandera cuando hay mas procesos que nucleos.
OVERSUBSCRIBE="--oversubscribe"

echo "#########################################################"
echo "#  PRIMERA EJECUCION  (se producira un fallo simulado)  #"
echo "#########################################################"
mpirun $OVERSUBSCRIBE -np "$NP" ./checkpoint_mpi
RC1=$?
echo ""
echo ">> Codigo de salida de la 1a ejecucion: $RC1  (distinto de 0 = fallo)"
echo ""
echo ">> Checkpoints que quedaron en disco tras el fallo:"
ls -1 checkpoint_rank_*.dat 2>/dev/null || echo "   (ninguno)"
echo ""

echo "#########################################################"
echo "#  SEGUNDA EJECUCION  (rollback y recuperacion)         #"
echo "#########################################################"
mpirun $OVERSUBSCRIBE -np "$NP" ./checkpoint_mpi
RC2=$?
echo ""
echo ">> Codigo de salida de la 2a ejecucion: $RC2  (0 = exito)"
