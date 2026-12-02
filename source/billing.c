#include "billing.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h> //interesting hedha

#include "utils.h"

void invoice_path(const char *dir, int reservation_id, char *out, size_t n)
{
    snprintf(out, n, "%s/invoice_%04d.txt", dir, reservation_id);
}

int invoice_write(const Reservation *r, const char *dir, char *path_out, size_t n)
{
    char path[256], start[6], end[6], duration[32], issued[32];
    time_t now = time(NULL);
    FILE *f;

    invoice_path(dir, r->id, path, sizeof path);
    f = fopen(path, "w");
    if (!f) {
        fprintf(stderr, "Cannot write '%s': %s\n", path, strerror(errno));
        return 0;
    }

    format_time(r->start, start);
    format_time(r->end, end);
    format_duration(r->end - r->start, duration, sizeof duration);
    strftime(issued, sizeof issued, "%Y-%m-%d", localtime(&now));

    fprintf(f, "========================================\n");
    fprintf(f, "              INVOICE #%04d\n", r->id);
    fprintf(f, "========================================\n");
    fprintf(f, "Issued on : %s\n", issued);
    fprintf(f, "Client    : %s\n", r->client_name);
    fprintf(f, "Room      : %s\n", r-> room_name);
    fprintf(f, "Date      : %s\n", r->date);
    fprintf(f, "Time      : %s - %s\n", start, end);
    fprintf(f, "Duration  : %s\n", duration);
    fprintf(f, "People    : %d\n", r->num_ppl);
    fprintf(f, "----------------------------------------\n");
    fprintf(f, "AMOUNT DUE: %.2f %s\n", r->price, currency);
    fprintf(f, "========================================\n");

    if (fclose(f) != 0)
        return 0;
    if (path_out && n > 0)
        snprintf(path_out, n, "%s", path);
    return 1;
}

void invoice_remove(const char *dir, int reservation_id)
{
    char path[256];

    invoice_path(dir, reservation_id, path, sizeof path);
    remove(path);
}