#include <mpi.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static long integer(const char *arg) {
    char *end;
    errno = 0;
    long value = strtol(arg, &end, 10);
    return (errno || *end || end == arg) ? -1 : value;
}

static double sweep(double *t, int n, int rows, int first, int color) {
    double change = 0;
    for (int r = 1; r <= rows; ++r) {
        int global_i = first + r - 1;
        for (int j = 1 + ((global_i + 1 + color) % 2); j < n-1; j += 2) {
            int k = r*n + j;
            double next = 0.25*(t[k-n] + t[k+n] + t[k-1] + t[k+1]);
            change = fmax(change, fabs(next - t[k]));
            t[k] = next;
        }
    }
    return change;
}

static void exchange(double *t, int n, int rows, int prev, int next) {
    MPI_Sendrecv(t+n, n, MPI_DOUBLE, prev, 0,
                 t+(rows+1)*n, n, MPI_DOUBLE, next, 0,
                 MPI_COMM_WORLD, MPI_STATUS_IGNORE);
    MPI_Sendrecv(t+rows*n, n, MPI_DOUBLE, next, 1,
                 t, n, MPI_DOUBLE, prev, 1,
                 MPI_COMM_WORLD, MPI_STATUS_IGNORE);
}

static int export_grid(const char *path, double *t, int n, int rows, int rank, int size) {
    double *grid = NULL;
    int *counts = NULL, *offsets = NULL;
    int ok = 1;
    if (rank == 0) {
        grid = calloc((size_t)n*n, sizeof(*grid));
        counts = malloc((size_t)size*sizeof(int));
        offsets = malloc((size_t)size*sizeof(int));
        if (!grid || !counts || !offsets) MPI_Abort(MPI_COMM_WORLD, 3);
        int offset = n;
        for (int p = 0; p < size; ++p) {
            offsets[p] = offset;
            counts[p] = n*((n-2)/size + (p < (n-2)%size));
            offset += counts[p];
        }
    }
    MPI_Gatherv(t+n, rows*n, MPI_DOUBLE, grid, counts, offsets, MPI_DOUBLE, 0, MPI_COMM_WORLD);
    if (rank == 0) {
        char *tmp = malloc(strlen(path)+sizeof(".XXXXXX"));
        if (!tmp) MPI_Abort(MPI_COMM_WORLD, 3);
        sprintf(tmp, "%s.XXXXXX", path);
        int fd = mkstemp(tmp);
        FILE *file = fd < 0 ? NULL : fdopen(fd, "w");
        ok = file != NULL;
        if (file) {
            for (int i = 0; ok && i < n; ++i)
                for (int j = 0; j < n; ++j)
                    if (fprintf(file, "%.17g%c", grid[i*n+j], j+1 == n ? '\n' : ',') < 0) {
                        ok = 0;
                        break;
                    }
            if (fclose(file)) ok = 0;
        } else if (fd >= 0) close(fd);
        if (ok && rename(tmp, path)) ok = 0;
        if (!ok) {
            perror(path);
            if (fd >= 0) unlink(tmp);
        }
        free(tmp);
        free(grid);
        free(counts);
        free(offsets);
    }
    MPI_Bcast(&ok, 1, MPI_INT, 0, MPI_COMM_WORLD);
    return ok;
}

int main(int argc, char **argv) {
    MPI_Init(&argc, &argv);
    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    const char *output = NULL;
    int positional = 1, valid = 1;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--output") == 0) {
            if (output || i+1 == argc || !argv[i+1][0]) { valid = 0; break; }
            output = argv[++i];
        } else argv[positional++] = argv[i];
    }
    argc = positional;
    long nodes = argc > 1 ? integer(argv[1]) : 12;
    char *end;
    double eps = argc > 2 ? strtod(argv[2], &end) : 1e-10;
    long limit = argc > 3 ? integer(argv[3]) : 1000000;
    if (!valid || argc > 4 || nodes < 3 || nodes > 46340 || size > nodes-2 ||
        (argc > 2 && (*end || end == argv[2])) || !isfinite(eps) ||
        eps <= 0 || limit < 1 || limit >= INT_MAX) {
        if (!rank) fprintf(stderr, "Usage: heat [N=3..46340] [epsilon>0] [max_iter] [--output grid.csv]; ranks <= N-2\n");
        MPI_Finalize();
        return 2;
    }
    int n = (int)nodes, base = (n-2)/size, extra = (n-2)%size;
    int rows = base + (rank < extra);
    int first = 1 + rank*base + (rank < extra ? rank : extra);
    double *t = calloc((size_t)(rows+2)*n, sizeof(*t));
    if (!t) MPI_Abort(MPI_COMM_WORLD, 3);
    int prev = rank ? rank-1 : MPI_PROC_NULL;
    int next = rank+1 < size ? rank+1 : MPI_PROC_NULL;
    for (int r = 1; r <= rows; ++r) {
        double y = (double)(first + r - 1)/(n-1);
        t[r*n] = 100.0 * (1.0 - fabs(2.0*y - 1.0));
        t[r*n+n-1] = 100.0 * fabs(2.0*y - 1.0);
    }

    double delta = 0;
    int iterations = 0;
    MPI_Barrier(MPI_COMM_WORLD);
    double start = MPI_Wtime();
    do {
        double local = 0;
        for (int color = 0; color < 2; ++color) {
            local = fmax(local, sweep(t, n, rows, first, color));
            if (size > 1) exchange(t, n, rows, prev, next);
        }
        MPI_Allreduce(&local, &delta, 1, MPI_DOUBLE, MPI_MAX, MPI_COMM_WORLD);
        ++iterations;
    } while (delta > eps && iterations < limit);
    double elapsed = MPI_Wtime() - start, seconds;
    MPI_Reduce(&elapsed, &seconds, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);

    double residual = 0, sample = 0, max_residual, center;
    for (int r = 1; r <= rows; ++r) {
        int i = first + r - 1;
        for (int j = 1; j < n-1; ++j) {
            int k = r*n+j;
            double average = 0.25*(t[k-n]+t[k+n]+t[k-1]+t[k+1]);
            residual = fmax(residual, fabs(t[k]-average));
        }
        if (i == n/2) sample = t[r*n+n/2];
    }
    MPI_Reduce(&residual, &max_residual, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    MPI_Reduce(&sample, &center, 1, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
    if (!rank) printf("N=%d ranks=%d iterations=%d delta=%.9g T_mid=%.9f max_residual=%.9g seconds=%.6f converged=%d\n",
                      n, size, iterations, delta, center, max_residual, seconds, delta <= eps);
    int saved = !output || delta > eps || export_grid(output, t, n, rows, rank, size);
    free(t);
    MPI_Finalize();
    return delta <= eps && saved ? 0 : 1;
}
