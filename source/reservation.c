#include "reservations.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rooms.h"
#include "utils.h"

//list basics

void reservation_list_init(ReservationList *list)
{
    list->head = NULL;
    list->tail = NULL;
    list->count = 0;
    list->next_id = 1;
}

void reservation_list_free(ReservationList *list)
{
    ReservationNode *n = list->head;

    while (n) {
        ReservationNode *next = n->next;

        free(n);
        n = next;
    }
    reservation_list_init(list);
}

static int list_add(ReservationList *list, const Reservation *r)
{
    ReservationNode *n = malloc(sizeof *n);

    if (!n)
        return 0;
    n->data = *r;
    n->next = NULL;
    if (list->tail)
        list->tail->next = n;
    else
        list->head = n;
    list->tail = n;
    list->count++;
    return 1;
}

// booking

double reservation_price(double hourly_rate, int start_min, int end_min)
{
    long cents = (long)(hourly_rate * (end_min - start_min) / 60.0 * 100.0 + 0.5);

    return cents / 100.0;
}

const Reservation *reservation_find_conflict(const ReservationList *list, const char *room_name,
                                             const char *date, int start_min, int end_min)
{
    for (const ReservationNode *n = list->head; n; n = n->next) {
        const Reservation *r = &n->data;

        if (r->status != STATUS_CONFIRMED)
            continue;
        if (!str_eq_nocase(r->room_name, room_name) || strcmp(r->date, date) != 0)
            continue;
        if (start_min < r->end_min && r->start_min < end_min)   // intervals intersect
            return r;
    }
    return NULL;
}

BookingResult reservation_create(ReservationList *list, const RoomList *rooms, const char *client,
                                 const char *room_name, const char *date, int start_min, int end_min,
                                 int people, Reservation *out, int *conflict_id)
{
    const Room *room;
    const Reservation *clash;
    Reservation r;

    if (!is_valid_date(date))
        return BOOK_ERR_DATE;
    if (start_min < 0 || end_min <= start_min || end_min > 24 * 60)
        return BOOK_ERR_TIME;
    if (people < 1)
        return BOOK_ERR_PEOPLE;

    room = room_find(rooms, room_name);
    if (!room)
        return BOOK_ERR_ROOM;

    // 1) availability
    // 2) capacity - same order as the specification
    clash = reservation_find_conflict(list, room->name, date, start_min, end_min);
    if (clash) {
        if (conflict_id)
            *conflict_id = clash->id;
        return BOOK_ERR_OVERLAP;
    }
    if (people > room->capacity)
        return BOOK_ERR_CAPACITY;

    memset(&r, 0, sizeof r);
    r.id = list->next_id;
    snprintf(r.client_name, sizeof r.client_name, "%s", client);
    snprintf(r.room_name, sizeof r.room_name, "%s", room->name);
    snprintf(r.date, sizeof r.date, "%s", date);
    r.start_min = start_min;
    r.end_min = end_min;
    r.people = people;
    r.price = reservation_price(room->hourly_rate, start_min, end_min);
    r.status = STATUS_CONFIRMED;

    if (!list_add(list, &r))
        return BOOK_ERR_MEMORY;
    list->next_id++;
    if (out)
        *out = r;
    return BOOK_OK;
}

Reservation *reservation_find_by_id(const ReservationList *list, int id)
{
    for (ReservationNode *n = list->head; n; n = n->next) {
        if (n->data.id == id)
            return &n->data;
    }
    return NULL;
}

CancelResult reservation_cancel(ReservationList *list, int id)
{
    Reservation *r = reservation_find_by_id(list, id);

    if (!r)
        return CANCEL_NOT_FOUND;
    if (r->status == STATUS_CANCELLED)
        return CANCEL_ALREADY;
    r->status = STATUS_CANCELLED;
    return CANCEL_OK;
}

// waiting list (queue)

void waitlist_init(WaitQueue *q)
{
    q->head = NULL;
    q->tail = NULL;
    q->count = 0;
}

void waitlist_free(WaitQueue *q)
{
    while (waitlist_dequeue(q, NULL))
        ;
}

int waitlist_enqueue(WaitQueue *q, const Reservation *request)
{
    WaitNode *n = malloc(sizeof *n);

    if (!n)
        return 0;
    n->data = *request;
    n->next = NULL;
    if (q->tail)
        q->tail->next = n;
    else
        q->head = n;
    q->tail = n;
    q->count++;
    return 1;
}

int waitlist_dequeue(WaitQueue *q, Reservation *out)
{
    WaitNode *n = q->head;

    if (!n)
        return 0;
    if (out)
        *out = n->data;
    q->head = n->next;
    if (!q->head)
        q->tail = NULL;
    q->count--;
    free(n);
    return 1;
}

int waitlist_promote_next(WaitQueue *q, ReservationList *list, const RoomList *rooms, Reservation *booked)
{
    size_t pending = q->count;
    int found = 0;

    // one pass over the queue: serve the first request that fits, put the others back in order
    while (pending-- > 0) {
        Reservation req;
        BookingResult res;

        waitlist_dequeue(q, &req);
        if (found) {
            waitlist_enqueue(q, &req);          // already served someone: just keep the rest
            continue;
        }
        res = reservation_create(list, rooms, req.client_name, req.room_name, req.date,
                                 req.start_min, req.end_min, req.people, booked, NULL);
        if (res == BOOK_OK)
            found = 1;
        else if (res == BOOK_ERR_OVERLAP || res == BOOK_ERR_MEMORY)
            waitlist_enqueue(q, &req);          // still waiting
        /* any other error: the request can never succeed, it is dropped */
    }
    return found;
}

/* ------------------------------------------------------------ undo (stack) */

void undo_init(UndoStack *s)
{
    s->top = NULL;
    s->count = 0;
}

void undo_free(UndoStack *s)
{
    while (undo_pop(s, NULL, NULL))
        ;
}

int undo_push(UndoStack *s, UndoKind kind, int reservation_id)
{
    UndoNode *n = malloc(sizeof *n);

    if (!n)
        return 0;
    n->kind = kind;
    n->reservation_id = reservation_id;
    n->next = s->top;
    s->top = n;
    s->count++;
    return 1;
}

int undo_pop(UndoStack *s, UndoKind *kind, int *reservation_id)
{
    UndoNode *n = s->top;

    if (!n)
        return 0;
    if (kind)
        *kind = n->kind;
    if (reservation_id)
        *reservation_id = n->reservation_id;
    s->top = n->next;
    s->count--;
    free(n);
    return 1;
}

int reservation_restore(ReservationList *list, int id)
{
    Reservation *r = reservation_find_by_id(list, id);

    if (!r || r->status != STATUS_CANCELLED)
        return 0;
    if (reservation_find_conflict(list, r->room_name, r->date, r->start_min, r->end_min))
        return -1;
    r->status = STATUS_CONFIRMED;
    return 1;
}

const char *booking_result_message(BookingResult r)
{
    switch (r) {
    case BOOK_OK:           return "Reservation confirmed.";
    case BOOK_ERR_DATE:     return "Invalid date (use YYYY-MM-DD).";
    case BOOK_ERR_TIME:     return "The end time must be after the start time.";
    case BOOK_ERR_ROOM:     return "Unknown room.";
    case BOOK_ERR_OVERLAP:  return "The room is already booked during that time.";
    case BOOK_ERR_CAPACITY: return "The room is too small for that number of people.";
    case BOOK_ERR_PEOPLE:   return "The number of people must be at least 1.";
    case BOOK_ERR_MEMORY:   return "Out of memory.";
    }
    return "Unknown error.";
}

const char *status_name(Status s)
{
    return s == STATUS_CANCELLED ? "CANCELLED" : "CONFIRMED";
}

// persistence

int reservations_save(const ReservationList *list, const char *path)
{
    char tmp[256];
    FILE *f;

    // Write to a temporary file first so a crash cannot corrupt the existing data.
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    f = fopen(tmp, "w");
    if (!f) {
        fprintf(stderr, "Cannot write '%s': %s\n", tmp, strerror(errno));
        return 0;
    }
    fprintf(f, "# id|client|room|date|start|end|people|price|status\n");
    for (const ReservationNode *n = list->head; n; n = n->next) {
        const Reservation *r = &n->data;

        fprintf(f, "%d|%s|%s|%s|%d|%d|%d|%.2f|%s\n", r->id, r->client_name, r->room_name, r->date,
                r->start_min, r->end_min, r->people, r->price, status_name(r->status));
    }
    if (fclose(f) != 0) {
        remove(tmp);
        return 0;
    }
#ifdef _WIN32
remove(path);               // rename() fails on Windows if the target exists
#endif
    if (rename(tmp, path) != 0) {
        fprintf(stderr, "Cannot replace '%s': %s\n", path, strerror(errno));
        return 0;
    }
    return 1;
}

int reservations_load(ReservationList *list, const char *path)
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
            r.status = STATUS_CONFIRMED;
        else if (strcmp(fields[8], "CANCELLED") == 0)
            r.status = STATUS_CANCELLED;
        else
            goto bad;

        r.id = (int)id;
        snprintf(r.client_name, sizeof r.client_name, "%s", fields[1]);
        snprintf(r.room_name, sizeof r.room_name, "%s", fields[2]);
        snprintf(r.date, sizeof r.date, "%s", fields[3]);
        r.start_min = (int)start;
        r.end_min = (int)endm;
        r.people = (int)people;

        if (!list_add(list, &r)) {
            fprintf(stderr, "Out of memory while loading reservations\n");
            break;
        }
        if (r.id >= list->next_id)
            list->next_id = r.id + 1;
        loaded++;
        continue;
    bad:
        fprintf(stderr, "%s:%d: invalid value - line skipped\n", path, lineno);
    }
    fclose(f);
    return loaded;
}

// display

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

    format_time(r->start_min, s);
    format_time(r->end_min, e);
    snprintf(span, sizeof span, "%s-%s", s, e);
    printf("  %-4d %-18.18s %-16.16s %-10s %-11s %-4d %8.2f%s  %s\n", r->id, r->client_name,
           r->room_name, r->date, span, r->people, r->price, CURRENCY, status_name(r->status));
}
