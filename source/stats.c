#include "stats.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utils.h"

static int cmp_room_popularity(const void *a, const void *b)
{
    const roomStat *x = a, *y = b;

    if (x->bookings != y->bookings)
        return y->bookings - x->bookings;
    if (x->revenue != y->revenue)
        return y->revenue > x->revenue ? 1 : -1;
    return strcmp(x->name, y->name);
}

static int cmp_month(const void *a, const void *b)
{
    return strcmp(((const monthStat *)a)->month, ((const monthStat *)b)->month);
}

int stats_by_room(const reservationList *res, const roomList *rooms, roomStat **out, size_t *count)
{
    size_t n = 0;
    roomStat *s = calloc(rooms->count + res->count + 1, sizeof *s);

    if (!s)
        return 0;

    /* every known room appears, even with zero bookings */
    for (size_t i = 0; i < rooms->count; i++)
        snprintf(s[n++].name, len_name, "%s", rooms->items[i].name);

    for (size_t i = 0; i < res->count; i++) {
        const Reservation *r = &res->items[i];
        size_t k;

        if (r->status != confirmed)
            continue;
        for (k = 0; k < n; k++) {
            if (str_eq_nocase(s[k].name, r->room_name))
                break;
        }
        if (k == n)                       /* room no longer in the tariff file */
            snprintf(s[n++].name, len_name, "%s", r->room_name);
        s[k].bookings++;
        s[k].minutes += r->end - r->start;
        s[k].revenue += r->price;
    }

    qsort(s, n, sizeof *s, cmp_room_popularity);
    *out = s;
    *count = n;
    return 1;
}

int stats_by_month(const reservationList *res, monthStat **out, size_t *count)
{
    size_t n = 0;
    monthStat *s = calloc(res->count + 1, sizeof *s);

    if (!s)
        return 0;

    for (size_t i = 0; i < res->count; i++) {
        const Reservation *r = &res->items[i];
        size_t k;

        if (r->status != confirmed)
            continue;
        for (k = 0; k < n; k++) {
            if (strncmp(s[k].month, r->date, 7) == 0)
                break;
        }
        if (k == n) {
            memcpy(s[n].month, r->date, 7);
            s[n].month[7] = '\0';
            n++;
        }
        s[k].bookings++;
        s[k].revenue += r->price;
    }

    qsort(s, n, sizeof *s, cmp_month);
    *out = s;
    *count = n;
    return 1;
}

void stats_print(const reservationList *res, const roomList *rooms)
{
    roomStat *rs = NULL;
    monthStat *ms = NULL;
    size_t nr = 0, nm = 0;
    double total = 0.0;
    int confirmed = 0, cancelled = 0;

    if (!stats_by_room(res, rooms, &rs, &nr) || !stats_by_month(res, &ms, &nm)) {
        printf("  Not enough memory to compute statistics.\n");
        free(rs);
        free(ms);
        return;
    }

    for (size_t i = 0; i < res->count; i++) {
        if (res->items[i].status == confirmed) {
            confirmed++;
            total += res->items[i].price;
        } else {
            cancelled++;
        }
    }

    printf("\n===== STATISTICS =====\n");
    printf("Confirmed reservations: %d    Cancelled: %d    Total revenue: %.2f %s\n",
           confirmed, cancelled, total, currency);

    printf("\nRevenue per room\n");
    printf("  %-18s %12s %10s\n", "Room", "Revenue", "Hours");
    for (size_t i = 0; i < nr; i++)
        printf("  %-18s %9.2f %s %10.1f\n", rs[i].name, rs[i].revenue, currency, rs[i].minutes / 60.0);

    printf("\nReservations per month\n");
    if (nm == 0)
        printf("  (no confirmed reservations yet)\n");
    for (size_t i = 0; i < nm; i++)
        printf("  %s  %3d reservation(s)  %9.2f %s\n", ms[i].month, ms[i].bookings, ms[i].revenue, currency);

    printf("\nMost popular rooms\n");
    if (confirmed == 0) {
        printf("  (no confirmed reservations yet)\n");
    } else {
        for (size_t i = 0; i < nr && rs[i].bookings > 0; i++)
            printf("  %zu. %-18s %3d reservation(s)\n", i + 1, rs[i].name, rs[i].bookings);
    }
    printf("\n");

    free(rs);
    free(ms);
}