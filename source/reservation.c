#include "reservations.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rooms.h"
#include "utils.h"

/* --------------------------------------------------------------- list basics */

void reservation_list_init(reservationList *list)
{
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
    list->next = 1;
}

void reservation_list_free(reservationList *list)
{
    free(list->items);
    reservation_list_init(list);
}

static int list_add(reservationList *list, const Reservation *r)
{
    if (list->count == list->capacity) {
        size_t new_cap = list->capacity ? list->capacity * 2 : 16;
        Reservation *p = realloc(list->items, new_cap * sizeof *p);

        if (!p)
            return 0;
        list->items = p;
        list->capacity = new_cap;
    }
    list->items[list->count++] = *r;
    return 1;
}

//l booking:

double reservation_price(double hourly_rate, int start_min, int end_min)
{
    long cents = (long)(hourly_rate * (end_min - start_min) / 60.0 * 100.0 + 0.5);

    return cents / 100.0;
}

const Reservation *reservation_find_conflict(const reservationList *list, const char *room_name, const char *date, int start_min, int end_min)
{
    for (size_t i = 0; i < list->count; i++) {
        const Reservation *r = &list->items[i];

        if (r->status != confirmed)
            continue;
        if (!str_eq_nocase(r->room_name, room_name) || strcmp(r->date, date) != 0)
            continue;
        if (start_min < r->end && r->start < end_min)   // intervals intersect
            return r;
    }
    return NULL;
}

bookingResult reservation_create(reservationList *list, const roomList *rooms, const char *client, const char *room_name, const char *date, int start, int end, int num_ppl, Reservation *out, int *conflict_id)
{
    const Room *room;
    const Reservation *clash;
    Reservation r;

    if (!is_valid_date(date))
        return err_date;
    if (start < 0 || end <= start || end > 24 * 60)
        return err_time;
    if (num_ppl < 1)
        return err_ppl;

    room = room_find(rooms, room_name);
    if (!room)
        return err_room;

    /*
    1) availability,
    2) capacity - nafs order specification */
    clash = reservation_find_conflict(list, room->name, date, start, end);
    if (clash) {
        if (conflict_id)
            *conflict_id = clash->id;
        return err_overlap;
    }
    if (num_ppl > room->capacity)
        return err_capacity;

    memset(&r, 0, sizeof r);
    r.id = list->next;
    snprintf(r.client_name, sizeof r.client_name, "%s", client);
    snprintf(r.room_name, sizeof r.room_name, "%s", room->name);
    snprintf(r.date, sizeof r.date, "%s", date);
    r.start = start;
    r.end = end;
    r.num_ppl = num_ppl;
    r.price = reservation_price(room->hourly_rate, start, end);
    r.status = confirmed;

    if (!list_add(list, &r))
        return err_memory;
    list->next++;
    if (out)
        *out = r;
    return OK;
}

Reservation *reservation_find_by_id(const reservationList *list, int id)
{
    for (size_t i = 0; i < list->count; i++) {
        if (list->items[i].id == id)
            return &list->items[i];
    }
    return NULL;
}

cancelResult reservation_cancel(reservationList *list, int id)
{
    Reservation *r = reservation_find_by_id(list, id);

    if (!r)
        return nfound;
    if (r->status == cancelled)
        return already;
    r->status = cancelled;
    return cancel_ok;
}

const char *booking_result_message(bookingResult r)
{
    switch (r) {
    case OK:                return "Reservation confirmed.";
    case err_date:          return "Invalid date (use YYYY-MM-DD).";
    case err_time:          return "The end time must be after the start time.";
    case err_room:          return "Unknown room.";
    case err_overlap:       return "The room is already booked during that time.";
    case err_capacity:      return "The room is too small for that number of people.";
    case err_ppl:           return "The number of people must be at least 1.";
    case err_memory:        return "Out of memory.";
    }
    return "Unknown error.";
}

const char *status_name(Status s)
{
    return s == cancelled ? "CANCELLED" : "CONFIRMED";
}

/* --------------------------------------------------------------- persistence */

int reservations_save(const reservationList *list, const char *path)
{
    char tmp[256];
    FILE *f;

    /* Write to a temporary file first so a crash cannot corrupt the existing data. */
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    f = fopen(tmp, "w");
    if (!f) {
        fprintf(stderr, "Cannot write '%s': %s\n", tmp, strerror(errno));
        return 0;
    }
    fprintf(f, "# id|client|room|date|start|end|people|price|status\n");
    for (size_t i = 0; i < list->count; i++) {
        const Reservation *r = &list->items[i];

        fprintf(f, "%d|%s|%s|%s|%d|%d|%d|%.2f|%s\n", r->id, r->client_name, r->room_name, r->date,
                r->start, r->end, r->num_ppl, r->price, status_name(r->status));
    }
    if (fclose(f) != 0) {
        remove(tmp);
        return 0;
    }
#ifdef _WIN32
    remove(path);               /* rename() fails on Windows if the target exists */
#endif
    if (rename(tmp, path) != 0) {
        fprintf(stderr, "Cannot replace '%s': %s\n", path, strerror(errno));
        return 0;
    }
    return 1;
}

int reservations_load(reservationList *list, const char *path)
{
    FILE *f = fopen(path, "r");
    char line[512];
    int loaded = 0, lineno = 0;

    if (!f)
        return -1;

    while (fgets(line, sizeof line, f)) {
        char *fields[9];
        char *end;
        Reservation r;
        long id, start, endm, people;

        lineno++;
        trim(line);
        if (line[0] == '\0' || line[0] == '#')
            continue;

        if (split_fields(line, '|', fields, 9) != 9) {
            fprintf(stderr, "%s:%d: expected 9 fields - line skipped\n", path, lineno);
            continue;
        }

        memset(&r, 0, sizeof r);
        id = strtol(fields[0], &end, 10);
        if (*end != '\0' || id < 1) goto bad;
        start = strtol(fields[4], &end, 10);
        if (*end != '\0' || start < 0) goto bad;
        endm = strtol(fields[5], &end, 10);
        if (*end != '\0' || endm <= start || endm > 24 * 60) goto bad;
        people = strtol(fields[6], &end, 10);
        if (*end != '\0' || people < 1) goto bad;
        r.price = strtod(fields[7], &end);
        if (*end != '\0' || r.price < 0) goto bad;
        if (!is_valid_date(fields[3])) goto bad;

        if (strcmp(fields[8], "CONFIRMED") == 0)
            r.status = confirmed;
        else if (strcmp(fields[8], "CANCELLED") == 0)
            r.status = cancelled;
        else
            goto bad;

        r.id = (int)id;
        snprintf(r.client_name, sizeof r.client_name, "%s", fields[1]);
        snprintf(r.room_name, sizeof r.room_name, "%s", fields[2]);
        snprintf(r.date, sizeof r.date, "%s", fields[3]);
        r.start = (int)start;
        r.end = (int)endm;
        r.num_ppl = (int)people;

        if (!list_add(list, &r)) {
            fprintf(stderr, "Out of memory while loading reservations\n");
            break;
        }
        if (r.id >= list->next)
            list->next = r.id + 1;
        loaded++;
        continue;
    bad:
        fprintf(stderr, "%s:%d: invalid value - line skipped\n", path, lineno);
    }
    fclose(f);
    return loaded;
}

//display, mas3bou

void reservation_print_header(void)
{
    printf("\n  %-4s %-18s %-16s %-10s %-11s %-4s %9s  %s\n", "ID", "Client", "Room", "Date",
           "Time", "Ppl", "Price", "Status");
    printf("  %-4s %-18s %-16s %-10s %-11s %-4s %9s  %s\n", "----", "------------------",
           "----------------", "----------", "-----------", "----", "---------", "---------");
}

void reservation_print_row(const Reservation *r)
{
    char s[6], e[6], span[16];

    format_time(r->start, s);
    format_time(r->end, e);
    snprintf(span, sizeof span, "%s-%s", s, e);
    printf("  %-4d %-18.18s %-16.16s %-10s %-11s %-4d %8.2f%s  %s\n", r->id, r->client_name,
           r->room_name, r->date, span, r->num_ppl, r->price, currency, status_name(r->status));
}