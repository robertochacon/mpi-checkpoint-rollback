# Tolerancia a Fallos en MPI — Checkpoint Coordinado y Rollback Recovery

Prototipo en **C con MPI** que toma *checkpoints* del estado crítico de varios
procesos, simula un fallo y **recupera la ejecución** (rollback) desde el último
checkpoint global consistente.

> Actividad Semana 11 — Sistemas Distribuidos / Computación Paralela.

---

## Contenido del repositorio

| Archivo | Descripción |
|---|---|
| `checkpoint_mpi.c` | Programa MPI: cómputo, checkpoint coordinado, detección de checkpoint y rollback. |
| `compilar.sh` | Compila el programa con `mpicc`. |
| `ejecutar.sh` | Demostración completa: 1ª ejecución (falla) + 2ª ejecución (recupera). |
| `limpiar.sh` | Borra checkpoints y el binario para repetir la demo. |
| `Makefile` | Objetivos `all`, `run`, `once`, `clean`. |
| `README.md` | Este archivo. |

---

## Requisitos

- Un compilador MPI: **OpenMPI** (`mpicc`, `mpirun`) o MPICH.
- En Ubuntu/Debian:
  ```bash
  sudo apt-get update
  sudo apt-get install -y openmpi-bin libopenmpi-dev
  ```

---

## Cómo compilar

```bash
./compilar.sh          # o bien:  make
```
Genera el ejecutable `./checkpoint_mpi`.

---

## Cómo ejecutar y simular el fallo

La forma más simple es el script de demostración, que lanza el programa **dos veces**
con 3 procesos:

```bash
./ejecutar.sh 3        # o bien:  make run NP=3
```

1. **Primera ejecución:** los 3 procesos calculan, toman checkpoints coordinados en
   las iteraciones 5 y 10, y en la iteración 12 el proceso `rank 1` **aborta**
   (fallo simulado). El trabajo MPI cae y quedan en disco los archivos
   `checkpoint_rank_0.dat`, `checkpoint_rank_1.dat`, `checkpoint_rank_2.dat`
   (todos de la iteración 10 → *línea de recuperación consistente*).
2. **Segunda ejecución:** cada proceso detecta su checkpoint, hace **rollback** a la
   iteración 10, reanuda en la 11 y completa el cómputo hasta la 20.

### Provocar el fallo manualmente (paso a paso)

```bash
make clean && make        # compilar limpio
mpirun --oversubscribe -np 3 ./checkpoint_mpi   # 1ª vez -> falla en iter 12
ls checkpoint_rank_*.dat                          # checkpoints en disco
mpirun --oversubscribe -np 3 ./checkpoint_mpi   # 2ª vez -> recupera y termina
```

> `--oversubscribe` permite lanzar más procesos MPI que núcleos físicos.
> En algunos contenedores hay que exportar además
> `OMPI_ALLOW_RUN_AS_ROOT=1` y `OMPI_ALLOW_RUN_AS_ROOT_CONFIRM=1`
> (el `Makefile` ya lo hace).

---

## Parámetros configurables

En la cabecera de `checkpoint_mpi.c`:

```c
#define N              1000   // tamaño de los vectores
#define TOTAL_ITER       20   // iteraciones totales
#define CKPT_INTERVAL     5   // frecuencia de checkpoint
#define FAIL_ITER        12   // iteración del fallo simulado
```

---

## Idea del mecanismo (resumen)

- **Checkpoint coordinado:** antes de que cada proceso escriba su archivo local se
  ejecuta un `MPI_Barrier`. Así todos guardan el estado de la *misma* iteración y el
  estado global es consistente (no hay procesos "adelantados" respecto a otros).
- **Rollback recovery:** al arrancar, cada proceso comprueba si existe su checkpoint;
  si existe, restaura el estado y continúa; si no, empieza de cero.
- Como el checkpoint es coordinado, **o todos** los procesos recuperan **o ninguno**,
  lo que evita estados globales inconsistentes.

Ver el informe (`informe.docx`) para el análisis detallado y la comparación con el
checkpointing **no coordinado**.
