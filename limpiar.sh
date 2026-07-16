#!/bin/bash
# =========================================================================
# limpiar.sh  -  Elimina checkpoints residuales y el ejecutable.
# Util para repetir la demostracion desde cero.
# =========================================================================
rm -f checkpoint_rank_*.dat
rm -f checkpoint_mpi
echo ">> Limpieza completada (checkpoints y binario eliminados)."
