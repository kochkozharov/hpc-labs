#include <mpi.h>

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

enum { MAX_RADIUS = 128 };

typedef struct {
    int width, height, maxval;
    unsigned char *pixels;
} Image;

typedef struct {
    int first, end, left, right;
} Strip;

static void *allocate(size_t bytes) {
    void *memory = malloc(bytes);
    if (!memory) {
        fputs("Out of memory\n", stderr);
        MPI_Abort(MPI_COMM_WORLD, 3);
    }
    return memory;
}

/* PGM header tokens allow whitespace and comments before each token. */
static int token(FILE *file, char *value, size_t capacity, int final) {
    int c;
    do {
        c = fgetc(file);
        if (c == '#')
            while (c != EOF && c != '\n') c = fgetc(file);
    } while (isspace(c));

    size_t length = 0;
    while (c != EOF && !isspace(c) && c != '#') {
        if (length + 1 == capacity) return 0;
        value[length++] = (char)c;
        c = fgetc(file);
    }
    value[length] = '\0';
    if (c == '#') ungetc(c, file);
    return length > 0 && c != EOF && (!final || isspace(c));
}

static int positive_int(const char *text, int maximum) {
    char *end;
    errno = 0;
    long value = strtol(text, &end, 10);
    return !errno && end != text && !*end && value > 0 && value <= maximum ? (int)value : 0;
}

static int pgm_number(FILE *file, int maximum, int final) {
    char value[64];
    return token(file, value, sizeof(value), final) ? positive_int(value, maximum) : 0;
}

static int read_pgm(const char *path, Image *image) {
    FILE *file = fopen(path, "rb");
    if (!file) return 0;

    char magic[8];
    int ok = token(file, magic, sizeof(magic), 0) && magic[0] == 'P' &&
             magic[1] == '5' && magic[2] == '\0';
    if (ok) {
        image->width = pgm_number(file, INT_MAX, 0);
        image->height = pgm_number(file, INT_MAX, 0);
        image->maxval = pgm_number(file, 255, 1);
        ok = image->width && image->height && image->maxval &&
             image->width <= INT_MAX / image->height;
    }

    if (ok) {
        int width = image->width, height = image->height;
        image->pixels = allocate((size_t)width * height);
        unsigned char *row = allocate((size_t)width);
        for (int y = 0; ok && y < height; ++y) {
            ok = fread(row, 1, (size_t)width, file) == (size_t)width;
            for (int x = 0; ok && x < width; ++x) {
                image->pixels[x * height + y] = row[x];
                ok = row[x] <= image->maxval;
            }
        }
        free(row);
    }
    fclose(file);
    return ok;
}

static int write_pgm(const char *path, const Image *image) {
    FILE *file = fopen(path, "wb");
    if (!file) return 0;

    int width = image->width, height = image->height;
    int ok = fprintf(file, "P5\n%d %d\n%d\n", width, height, image->maxval) > 0;
    unsigned char *row = allocate((size_t)width);
    for (int y = 0; ok && y < height; ++y) {
        for (int x = 0; x < width; ++x) row[x] = image->pixels[x * height + y];
        ok = fwrite(row, 1, (size_t)width, file) == (size_t)width;
    }
    free(row);
    return fclose(file) == 0 && ok;
}

static Strip partition(int width, int rank, int size, int radius) {
    int base = width / size, extra = width % size;
    int first = rank * base + (rank < extra ? rank : extra);
    int end = first + base + (rank < extra);
    int left = first > radius ? first - radius : 0;
    int right = width - end > radius ? end + radius : width;
    return (Strip){first, end, left, right};
}

static void gaussian_weights(double *weights, double sigma, int radius) {
    double sum = 0.0;
    for (int d = -radius; d <= radius; ++d) {
        double z = d / sigma;
        weights[d + radius] = exp(-0.5 * z * z);
        sum += weights[d + radius];
    }
    for (int i = 0; i <= 2 * radius; ++i) weights[i] /= sum;
}

static int clamp_offset(int index, int delta, int length) {
    if (delta < -index) return 0;
    if (delta >= length - index) return length - 1;
    return index + delta;
}

static void vertical(const unsigned char *input, double *filtered, int columns,
                     int height, const double *weights, int radius) {
    for (int x = 0; x < columns; ++x) {
        const unsigned char *column = input + x * height;
        double *result = filtered + x * height;
        for (int y = 0; y < height; ++y) {
            double sum = 0.0;
            if (y >= radius && y < height - radius) {
                for (int d = -radius; d <= radius; ++d)
                    sum += weights[d + radius] * column[y + d];
            } else {
                for (int d = -radius; d <= radius; ++d)
                    sum += weights[d + radius] * column[clamp_offset(y, d, height)];
            }
            result[y] = sum;
        }
    }
}

static void horizontal(const double *filtered, unsigned char *output, double *sums,
                       Strip strip, int width, int height, const double *weights, int radius) {
    for (int x = strip.first; x < strip.end; ++x) {
        for (int y = 0; y < height; ++y) sums[y] = 0.0;
        for (int d = -radius; d <= radius; ++d) {
            int neighbor = clamp_offset(x, d, width) - strip.left;
            const double *column = filtered + neighbor * height;
            for (int y = 0; y < height; ++y)
                sums[y] += weights[d + radius] * column[y];
        }
        unsigned char *result = output + (x - strip.first) * height;
        for (int y = 0; y < height; ++y) result[y] = (unsigned char)(sums[y] + 0.5);
    }
}

static void distribute(const Image *image, unsigned char *local, Strip strip,
                       int rank, int size, int radius) {
    int height = image->height;
    if (rank == 0) {
        for (int p = 1; p < size; ++p) {
            Strip other = partition(image->width, p, size, radius);
            MPI_Send(image->pixels + other.left * height, (other.right - other.left) * height,
                     MPI_UNSIGNED_CHAR, p, 0, MPI_COMM_WORLD);
        }
    } else {
        MPI_Recv(local, (strip.right - strip.left) * height, MPI_UNSIGNED_CHAR,
                 0, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
    }
}

int main(int argc, char **argv) {
    MPI_Init(&argc, &argv);
    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    Image image = {0};
    double sigma = 3.0;
    int radius = 9;
    int metadata[3] = {0};
    if (rank == 0) {
        if (argc >= 4) {
            char *end;
            sigma = strtod(argv[3], &end);
            if (end == argv[3] || *end) sigma = 0;
        }
        if (argc >= 5) radius = positive_int(argv[4], MAX_RADIUS);
        if (argc < 3 || argc > 5 || !isfinite(sigma) || sigma <= 0 || !radius) {
            fprintf(stderr, "Usage: %s input.pgm output.pgm|- [sigma=3] [radius=9, 1..128]\n",
                    argv[0]);
        } else if (!read_pgm(argv[1], &image)) {
            fprintf(stderr, "Cannot read 8-bit P5 PGM: %s\n", argv[1]);
        } else if (size > image.width) {
            fprintf(stderr, "MPI process count must not exceed image width (%d)\n", image.width);
        } else {
            metadata[0] = image.width;
            metadata[1] = image.height;
            metadata[2] = radius;
        }
    }

    MPI_Bcast(metadata, 3, MPI_INT, 0, MPI_COMM_WORLD);
    if (!metadata[0]) {
        free(image.pixels);
        MPI_Finalize();
        return 2;
    }
    image.width = metadata[0];
    image.height = metadata[1];
    radius = metadata[2];
    MPI_Bcast(&sigma, 1, MPI_DOUBLE, 0, MPI_COMM_WORLD);

    int width = image.width, height = image.height;
    Strip strip = partition(width, rank, size, radius);
    int local_count = (strip.right - strip.left) * height;
    int output_count = (strip.end - strip.first) * height;
    unsigned char *local = rank == 0 ? image.pixels : allocate((size_t)local_count);
    unsigned char *output = allocate((size_t)output_count);
    double *filtered = allocate((size_t)local_count * sizeof(*filtered));
    double *sums = allocate((size_t)height * sizeof(*sums));
    double weights[2 * MAX_RADIUS + 1];
    gaussian_weights(weights, sigma, radius);

    Image result = {width, height, image.maxval, NULL};
    int *counts = NULL, *offsets = NULL;
    if (rank == 0) {
        result.pixels = allocate((size_t)width * height);
        counts = allocate((size_t)size * sizeof(*counts));
        offsets = allocate((size_t)size * sizeof(*offsets));
        for (int p = 0; p < size; ++p) {
            Strip part = partition(width, p, size, radius);
            counts[p] = (part.end - part.first) * height;
            offsets[p] = part.first * height;
        }
    }

    MPI_Barrier(MPI_COMM_WORLD);
    double start = MPI_Wtime();
    distribute(&image, local, strip, rank, size, radius);
    vertical(local, filtered, strip.right - strip.left, height, weights, radius);
    horizontal(filtered, output, sums, strip, width, height, weights, radius);
    MPI_Gatherv(output, output_count, MPI_UNSIGNED_CHAR,
                result.pixels, counts, offsets, MPI_UNSIGNED_CHAR, 0, MPI_COMM_WORLD);
    double elapsed = MPI_Wtime() - start, seconds;
    MPI_Reduce(&elapsed, &seconds, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);

    int ok = 1;
    if (rank == 0) {
        const char *path = argv[2];
        if (!(path[0] == '-' && path[1] == '\0') && !write_pgm(path, &result)) {
            fprintf(stderr, "Cannot write PGM: %s\n", path);
            ok = 0;
        }
        if (ok) printf("width=%d height=%d ranks=%d sigma=%.8g radius=%d seconds=%.9f\n",
                       width, height, size, sigma, radius, seconds);
    }
    MPI_Bcast(&ok, 1, MPI_INT, 0, MPI_COMM_WORLD);

    free(local);
    free(output);
    free(filtered);
    free(sums);
    free(result.pixels);
    free(counts);
    free(offsets);
    MPI_Finalize();
    return ok ? 0 : 1;
}
