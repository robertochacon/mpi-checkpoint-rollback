/* =========================================================================
 *  checkpoint_mpi.c
 *  -------------------------------------------------------------------------
 *  Tolerancia a fallos en MPI: CHECKPOINT COORDINADO + ROLLBACK RECOVERY
 *
 *  Semana 11 - Sistemas Distribuidos / Computacion Paralela
 *
 *  Que hace este programa:
 *    1. Inicializa MPI con al menos 3 procesos.
 *    2. Cada proceso ejecuta un bucle computacional simple (suma de vectores)
 *       y acumula un estado critico (una variable + el numero de iteracion).
 *    3. Periodicamente toma un CHECKPOINT COORDINADO: todos los procesos se
 *       sincronizan con MPI_Barrier ANTES de escribir su archivo local, de
 *       modo que el estado global guardado sea consistente (todos guardan la
 *       misma "linea de recuperacion").
 *    4. En una iteracion concreta simula un FALLO (el proceso aborta con
 *       exit()). El trabajo completo cae.
 *    5. Al volver a lanzarse, cada proceso DETECTA su checkpoint, RECUPERA el
 *       estado guardado (ROLLBACK) y CONTINUA desde la ultima linea de
 *       recuperacion consistente, en lugar de empezar de cero.
 *
 *  Idea clave de la consistencia: como el checkpoint es coordinado, o TODOS
 *  los procesos tienen checkpoint de la misma iteracion, o ninguno lo tiene.
 *  Nunca se recupera un estado "mezclado" (unos en la iteracion 10 y otros
 *  en la 5), que seria un estado global inconsistente.
 * =========================================================================*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mpi.h>

/* ---------------------- Parametros de la simulacion --------------------- */
#define N              1000   /* tamano de los vectores                     */
#define TOTAL_ITER       20   /* iteraciones totales del computo            */
#define CKPT_INTERVAL     5   /* se toma un checkpoint cada 5 iteraciones   */
#define FAIL_ITER        12   /* iteracion en la que se simula el fallo     */

/* Estructura con el ESTADO CRITICO que queremos poder recuperar.
 * Guardamos solo lo imprescindible para reanudar el computo:
 *   - la ultima iteracion completada,
 *   - el acumulador con el resultado parcial.
 * Los vectores se regeneran de forma determinista en cada iteracion, por lo
 * que no hace falta guardarlos: el checkpoint queda pequeno y claro.       */
typedef struct {
    int    iteracion_completada;  /* ultima iteracion que termino con exito */
    double acumulador;            /* estado critico acumulado del proceso   */
} Estado;

/* ------------------------------------------------------------------------ *
 *  Construye el nombre del archivo de checkpoint propio de cada proceso.
 *  Cada rank tiene su archivo local: checkpoint_rank_0.dat, _1.dat, ...
 * ------------------------------------------------------------------------ */
static void nombre_checkpoint(int rank, char *buffer, size_t n) {
    snprintf(buffer, n, "checkpoint_rank_%d.dat", rank);
}

/* ------------------------------------------------------------------------ *
 *  Guarda el estado del proceso en su archivo local (checkpoint).
 *  Se escribe en binario y se hace fflush para forzar el volcado a disco
 *  antes de continuar (importante en un mecanismo de tolerancia a fallos).
 * ------------------------------------------------------------------------ */
static void guardar_checkpoint(int rank, const Estado *estado) {
    char ruta[64];
    nombre_checkpoint(rank, ruta, sizeof(ruta));

    FILE *f = fopen(ruta, "wb");
    if (f == NULL) {
        fprintf(stderr, "[Rank %d] ERROR: no se pudo abrir %s\n", rank, ruta);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }
    fwrite(estado, sizeof(Estado), 1, f);
    fflush(f);          /* forzamos el volcado a disco */
    fclose(f);

    printf("[Rank %d]   >> Checkpoint guardado: iter=%d, acumulador=%.1f\n",
           rank, estado->iteracion_completada, estado->acumulador);
    fflush(stdout);
}

/* ------------------------------------------------------------------------ *
 *  Intenta cargar el checkpoint del proceso.
 *  Devuelve 1 si existia y se cargo (ROLLBACK), 0 si no habia checkpoint.
 * ------------------------------------------------------------------------ */
static int cargar_checkpoint(int rank, Estado *estado) {
    char ruta[64];
    nombre_checkpoint(rank, ruta, sizeof(ruta));

    FILE *f = fopen(ruta, "rb");
    if (f == NULL) {
        return 0;       /* no existe: es la primera ejecucion */
    }
    size_t leidos = fread(estado, sizeof(Estado), 1, f);
    fclose(f);

    if (leidos != 1) {  /* archivo corrupto o incompleto */
        fprintf(stderr, "[Rank %d] AVISO: checkpoint ilegible, se inicia de cero\n", rank);
        return 0;
    }
    return 1;
}

/* ------------------------------------------------------------------------ *
 *  Borra el checkpoint (se llama al terminar con exito el computo, para
 *  dejar el sistema limpio para la siguiente demostracion).
 * ------------------------------------------------------------------------ */
static void borrar_checkpoint(int rank) {
    char ruta[64];
    nombre_checkpoint(rank, ruta, sizeof(ruta));
    remove(ruta);
}

/* ------------------------------------------------------------------------ *
 *  Un paso de computo: suma de vectores determinista.
 *  Se generan a[] y b[] a partir de (iteracion, rank), se calcula
 *  c = a + b y se devuelve la suma de todos los elementos de c.
 *  Al ser determinista, tras el rollback se reproduce exactamente el mismo
 *  resultado que se habria obtenido sin fallo.
 * ------------------------------------------------------------------------ */
static double paso_computo(int iteracion, int rank) {
    double suma_local = 0.0;
    for (int k = 0; k < N; k++) {
        double a = (double)(k + iteracion + rank);
        double b = (double)(k) * 0.5;
        double c = a + b;          /* suma de vectores elemento a elemento */
        suma_local += c;
    }
    return suma_local;
}

/* ============================== PROGRAMA ================================ */
int main(int argc, char **argv) {
    int rank, size;

    /* 1) Inicializacion de MPI ------------------------------------------- */
    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);   /* id del proceso  */
    MPI_Comm_size(MPI_COMM_WORLD, &size);   /* nº de procesos  */

    if (rank == 0) {
        printf("=====================================================\n");
        printf(" MPI Checkpoint / Rollback Recovery  (%d procesos)\n", size);
        printf("=====================================================\n");
        fflush(stdout);
    }

    /* 2) DETECCION DE CHECKPOINT + ROLLBACK ------------------------------ *
     * Justo despues de MPI_Init, cada proceso comprueba si tiene un
     * checkpoint previo. Si lo hay, recupera el estado (rollback); si no,
     * inicia desde cero.                                                    */
    Estado estado;
    int recuperado = cargar_checkpoint(rank, &estado);

    /* Los procesos deben coincidir en si es un arranque limpio o una
     * recuperacion. Sumamos los 'recuperado' de todos: por ser coordinado,
     * el total debe ser 0 (nadie recupera) o 'size' (todos recuperan).     */
    int total_recuperados = 0;
    MPI_Allreduce(&recuperado, &total_recuperados, 1, MPI_INT, MPI_SUM,
                  MPI_COMM_WORLD);

    int iter_inicial;
    if (recuperado) {
        iter_inicial = estado.iteracion_completada + 1;   /* continuar */
        printf("[Rank %d] ROLLBACK: checkpoint hallado. Reanudo en iter %d "
               "(acumulador=%.1f)\n", rank, iter_inicial, estado.acumulador);
    } else {
        estado.iteracion_completada = 0;
        estado.acumulador = 0.0;
        iter_inicial = 1;
        printf("[Rank %d] INICIO LIMPIO: sin checkpoint. Empiezo en iter 1\n",
               rank);
    }
    fflush(stdout);

    if (rank == 0) {
        if (total_recuperados == size)
            printf("\n--- Todos los procesos recuperaron: linea de "
                   "recuperacion consistente ---\n\n");
        else if (total_recuperados == 0)
            printf("\n--- Arranque limpio en todos los procesos ---\n\n");
        fflush(stdout);
    }

    /* 3) BUCLE DE COMPUTO ----------------------------------------------- */
    for (int i = iter_inicial; i <= TOTAL_ITER; i++) {

        /* --- Paso de computo (suma de vectores) --- */
        double aporte = paso_computo(i, rank);
        estado.acumulador       += aporte;
        estado.iteracion_completada = i;

        printf("[Rank %d] iter %2d  aporte=%.1f  acumulador=%.1f\n",
               rank, i, aporte, estado.acumulador);
        fflush(stdout);

        /* --- CHECKPOINT COORDINADO ---------------------------------- *
         * Cada CKPT_INTERVAL iteraciones tomamos un checkpoint global.
         * PRIMERO todos los procesos se sincronizan con MPI_Barrier: asi
         * garantizamos que ninguno guarde su estado mientras otro va por
         * una iteracion distinta. El estado global queda consistente.    */
        if (i % CKPT_INTERVAL == 0) {
            MPI_Barrier(MPI_COMM_WORLD);        /* <-- coordinacion */
            if (rank == 0) {
                printf("\n--- CHECKPOINT COORDINADO en iter %d (barrera OK) ---\n", i);
                fflush(stdout);
            }
            guardar_checkpoint(rank, &estado);
            MPI_Barrier(MPI_COMM_WORLD);        /* todos terminan de guardar */
            if (rank == 0) { printf("\n"); fflush(stdout); }
        }

        /* --- SIMULACION DE FALLO ------------------------------------ *
         * Solo en la PRIMERA ejecucion (cuando NO venimos de un rollback).
         * En una ejecucion recuperada este bloque se salta, por lo que el
         * programa puede completar el computo tras reiniciarse.
         *
         * Sincronizamos con una barrera para fijar el punto de fallo y
         * despues todos abortan con exit(): esto simula la caida global
         * del trabajo MPI (en un fallo real, la caida de un solo proceso
         * fuerza a MPI a terminar el resto -> rollback global).           */
        if (i == FAIL_ITER && !recuperado) {
            MPI_Barrier(MPI_COMM_WORLD);
            if (rank == 1) {
                printf("\n[Rank %d] *** FALLO SIMULADO en la iteracion %d ***\n",
                       rank, i);
                printf("[Rank %d] El proceso aborta; el trabajo MPI caera.\n", rank);
                fflush(stdout);
            }
            exit(EXIT_FAILURE);   /* aborto intencionado del proceso */
        }
    }

    /* 4) COMPUTO COMPLETADO --------------------------------------------- */
    MPI_Barrier(MPI_COMM_WORLD);

    /* Reducimos el acumulador de todos los procesos para un resultado global */
    double resultado_global = 0.0;
    MPI_Reduce(&estado.acumulador, &resultado_global, 1, MPI_DOUBLE, MPI_SUM,
               0, MPI_COMM_WORLD);

    printf("[Rank %d] COMPLETADO. acumulador local final = %.1f\n",
           rank, estado.acumulador);
    fflush(stdout);

    /* Al terminar bien, cada proceso borra su checkpoint (limpieza). */
    borrar_checkpoint(rank);

    if (rank == 0) {
        printf("\n=====================================================\n");
        printf(" RESULTADO GLOBAL (suma de acumuladores) = %.1f\n",
               resultado_global);
        printf(" Computo finalizado correctamente tras la recuperacion.\n");
        printf("=====================================================\n");
        fflush(stdout);
    }

    /* 5) Cierre de MPI -------------------------------------------------- */
    MPI_Finalize();
    return 0;
}
