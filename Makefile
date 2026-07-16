# =========================================================================
# Makefile - Prototipo MPI de Checkpoint / Rollback Recovery
# =========================================================================
CC      = mpicc
CFLAGS  = -Wall -O2
TARGET  = checkpoint_mpi
NP     ?= 3

# Permite ejecutar mpirun como root (necesario en algunos contenedores).
export OMPI_ALLOW_RUN_AS_ROOT = 1
export OMPI_ALLOW_RUN_AS_ROOT_CONFIRM = 1

all: $(TARGET)

$(TARGET): checkpoint_mpi.c
	$(CC) $(CFLAGS) -o $(TARGET) checkpoint_mpi.c

# Ejecuta la demostracion completa (fallo + recuperacion).
run: $(TARGET)
	./ejecutar.sh $(NP)

# Ejecuta una sola vez (util para provocar el primer fallo manualmente).
once: $(TARGET)
	mpirun --oversubscribe -np $(NP) ./$(TARGET)

clean:
	rm -f $(TARGET) checkpoint_rank_*.dat

.PHONY: all run once clean
