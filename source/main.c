#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "billing.h"
#include "reservations.h"
#include "rooms.h"
#include "stats.h"
#include "utils.h"

#define CONFIG_FILE   "config/rooms.cfg"
#define DATA_FILE     "data/reservations.txt"
#define INVOICE_DIR   "invoices"

typedef struct {
    RoomList        rooms;
    ReservationList reservations;
    WaitQueue       waiting;      // queue
    UndoStack       undo;         // stack
} App;

// hedhouma helpers

static void save_reservations(const App *app)
{
    if (!reservations_save(&app->reservations, DATA_FILE))
        printf("  WARNING: could not save reservations to %s\n", DATA_FILE);
}

static void save_rooms(const App *app)
{
    if (!rooms_save(&app->rooms, CONFIG_FILE))
        printf("  WARNING: could not save tariffs to %s\n", CONFIG_FILE);
}

// each ask_* returns 1 on success, 0 if the user left the line empty (= cancel) or input ended
static int ask_date(const char *prompt, char *out)
{
    char buf[64];

    for (;;) {
        if (!read_line(prompt, buf, sizeof buf) || buf[0] == '\0')
            return 0;
        if (is_valid_date(buf)) {
            memcpy(out, buf, DATE_LEN);   // leezm exactly 10 chars w m3ah null terminator
            return 1;
        }
        printf("  Invalid date. Use YYYY-MM-DD (e.g. 2026-12-15), or press Enter to cancel.\n");
    }
}

static int ask_time(const char *prompt, int *minutes)
{
    char buf[64];

    for (;;) {
        if (!read_line(prompt, buf, sizeof buf) || buf[0] == '\0')
            return 0;
        if (parse_time(buf, minutes))
            return 1;
        printf("  Invalid time. Use HH:MM (e.g. 14:30), or press Enter to cancel.\n");
    }
}

static int ask_nonempty(const char *prompt, char *out, size_t size)
{
    for (;;) {
        if (!read_line(prompt, out, size) || out[0] == '\0')
            return 0;
        sanitize(out);
        trim(out);
        if (out[0] != '\0')
            return 1;
    }
}

// books waiting-list requests (oldest first) whose slot has just become free
static void promote_waiting(App *app)
{
    Reservation res;
    char path[256];

    while (waitlist_promote_next(&app->waiting, &app->reservations, &app->rooms, &res)) {
        undo_push(&app->undo, UNDO_BOOKED, res.id);
        save_reservations(app);
        printf("\n  A slot was free: the waiting request of %s is now confirmed.\n", res.client_name);
        reservation_print_header();
        reservation_print_row(&res);
        if (invoice_write(&res, INVOICE_DIR, path, sizeof path))
            printf("  Invoice saved: %s\n", path);
    }
}

// actions

static void action_book(App *app)
{
    Reservation res;
    BookingResult result;
    int room_no, start, end, people, conflict_id = 0;
    char client[NAME_LEN], date[DATE_LEN];
    char path[256], s[6], e[6];

    if (app->rooms.count == 0) {
        printf("  No rooms configured. Add one in 'Manage rooms and tariffs'.\n");
        return;
    }

    printf("\n--- New reservation (press Enter on any question to cancel) ---\n");
    rooms_print(&app->rooms);
    if (!read_int("Room number (0 to cancel): ", 0, (int)app->rooms.count, &room_no) || room_no == 0)
        return;
    if (!ask_nonempty("Client name: ", client, sizeof client))
        return;
    if (!ask_date("Date (YYYY-MM-DD): ", date))
        return;

    for (;;) {
        if (!ask_time("Start time (HH:MM): ", &start) || !ask_time("End time (HH:MM): ", &end))
            return;
        if (end > start)
            break;
        printf("  The end time must be after the start time.\n");
    }
    if (!read_int("Number of people: ", 1, 100000, &people))
        return;

    result = reservation_create(&app->reservations, &app->rooms, client,
                                room_at(&app->rooms, (size_t)room_no - 1)->name, date, start, end, people,
                                &res, &conflict_id);
    if (result != BOOK_OK) {
        printf("\n  Could not book: %s\n", booking_result_message(result));
        if (result == BOOK_ERR_OVERLAP) {
            const Reservation *c = reservation_find_by_id(&app->reservations, conflict_id);
            if (c) {
                format_time(c->start_min, s);
                format_time(c->end_min, e);
                printf("  Conflicts with reservation #%d (%s-%s).\n", c->id, s, e);
            }
            if (people <= room_at(&app->rooms, (size_t)room_no - 1)->capacity &&
                confirm("  Join the waiting list for this slot? (y/n): ")) {
                Reservation req;

                memset(&req, 0, sizeof req);
                snprintf(req.client_name, sizeof req.client_name, "%s", client);
                snprintf(req.room_name, sizeof req.room_name, "%s",
                         room_at(&app->rooms, (size_t)room_no - 1)->name);
                snprintf(req.date, sizeof req.date, "%s", date);
                req.start_min = start;
                req.end_min = end;
                req.people = people;
                if (waitlist_enqueue(&app->waiting, &req))
                    printf("  Added to the waiting list (position %zu). You will be booked "
                           "automatically if the slot is freed.\n", app->waiting.count);
                else
                    printf("  Out of memory.\n");
            }
        } else if (result == BOOK_ERR_CAPACITY) {
            const Room *room = room_at(&app->rooms, (size_t)room_no - 1);

            printf("  %s holds at most %d people.\n", room->name, room->capacity);
        }
        return;
    }

    undo_push(&app->undo, UNDO_BOOKED, res.id);
    save_reservations(app);
    printf("\n  %s\n", booking_result_message(result));
    reservation_print_header();
    reservation_print_row(&res);
    if (invoice_write(&res, INVOICE_DIR, path, sizeof path))
        printf("\n  Invoice saved: %s\n", path);
}

static void action_cancel(App *app)
{
    Reservation *r;
    int id;

    printf("\n--- Cancel a reservation ---\n");
    if (!read_int("Reservation ID (0 to go back): ", 0, 1000000, &id) || id == 0)
        return;

    r = reservation_find_by_id(&app->reservations, id);
    if (!r) {
        printf("  No reservation with ID %d.\n", id);
        return;
    }
    reservation_print_header();
    reservation_print_row(r);
    if (r->status == STATUS_CANCELLED) {
        printf("\n  This reservation is already cancelled.\n");
        return;
    }
    if (!confirm("\nCancel this reservation? (y/n): "))
        return;

    reservation_cancel(&app->reservations, id);
    invoice_remove(INVOICE_DIR, id);
    undo_push(&app->undo, UNDO_CANCELLED, id);
    save_reservations(app);
    printf("  Reservation #%d cancelled; the slot is free again and its invoice was removed.\n", id);
    promote_waiting(app);
}

static void action_waiting_list(const App *app)
{
    size_t pos = 1;
    char s[6], e[6];

    printf("\n--- Waiting list (%zu) ---\n", app->waiting.count);
    if (app->waiting.count == 0) {
        printf("  (nobody is waiting)\n");
        return;
    }
    for (const WaitNode *n = app->waiting.head; n; n = n->next, pos++) {
        const Reservation *r = &n->data;

        format_time(r->start_min, s);
        format_time(r->end_min, e);
        printf("  %zu. %-20s %-16s %s %s-%s  %d people\n", pos, r->client_name, r->room_name,
               r->date, s, e, r->people);
    }
}

static void action_undo(App *app)
{
    UndoKind kind;
    int id;
    char path[256];

    printf("\n--- Undo last action ---\n");
    if (!undo_pop(&app->undo, &kind, &id)) {
        printf("  Nothing to undo.\n");
        return;
    }
    if (kind == UNDO_BOOKED) {
        if (reservation_cancel(&app->reservations, id) == CANCEL_OK) {
            invoice_remove(INVOICE_DIR, id);
            save_reservations(app);
            printf("  Undone: reservation #%d was cancelled.\n", id);
        }
    } else {
        int rc = reservation_restore(&app->reservations, id);

        if (rc == 1) {
            const Reservation *r = reservation_find_by_id(&app->reservations, id);

            save_reservations(app);
            printf("  Undone: reservation #%d is confirmed again.\n", id);
            if (r && invoice_write(r, INVOICE_DIR, path, sizeof path))
                printf("  Invoice saved: %s\n", path);
        } else if (rc == -1) {
            printf("  Cannot restore reservation #%d: its slot has been booked by someone else.\n", id);
        }
    }
}

static void action_list_all(const App *app)
{
    printf("\n--- All reservations (%zu) ---", app->reservations.count);
    if (app->reservations.count == 0) {
        printf("\n  (none yet)\n");
        return;
    }
    reservation_print_header();
    for (const ReservationNode *n = app->reservations.head; n; n = n->next)
        reservation_print_row(&n->data);
    printf("\n");
}

static void action_search_client(const App *app)
{
    char query[NAME_LEN];
    int found = 0;

    printf("\n--- Search by client ---\n");
    if (!read_line("Client name (or part of it): ", query, sizeof query) || query[0] == '\0')
        return;

    for (const ReservationNode *n = app->reservations.head; n; n = n->next) {
        const Reservation *r = &n->data;

        if (!str_contains_nocase(r->client_name, query))
            continue;
        if (!found)
            reservation_print_header();
        reservation_print_row(r);
        found++;
    }
    if (found == 0)
        printf("  No reservation found for '%s'.\n", query);
    else
        printf("\n  %d reservation(s) found.\n", found);
}

static int cmp_schedule(const void *a, const void *b)
{
    const Reservation *x = *(const Reservation *const *)a;
    const Reservation *y = *(const Reservation *const *)b;
    int c = strcmp(x->room_name, y->room_name);

    return c != 0 ? c : x->start_min - y->start_min;
}

static void action_daily_schedule(const App *app)
{
    char date[DATE_LEN];
    const Reservation **list;
    size_t n = 0;

    printf("\n--- Daily schedule ---\n");
    if (!ask_date("Date (YYYY-MM-DD): ", date))
        return;

    list = malloc((app->reservations.count + 1) * sizeof *list);
    if (!list) {
        printf("  Out of memory.\n");
        return;
    }
    for (const ReservationNode *node = app->reservations.head; node; node = node->next) {
        const Reservation *r = &node->data;
        if (r->status == STATUS_CONFIRMED && strcmp(r->date, date) == 0)
            list[n++] = r;
    }

    if (n == 0) {
        printf("  Nothing booked on %s - every room is free all day.\n", date);
    } else {
        qsort(list, n, sizeof *list, cmp_schedule);
        reservation_print_header();
        for (size_t i = 0; i < n; i++)
            reservation_print_row(list[i]);
        printf("\n");
    }
    free(list);
}

static void action_invoice(const App *app)
{
    const Reservation *r;
    char path[256];
    int id;

    printf("\n--- (Re)generate an invoice ---\n");
    if (!read_int("Reservation ID (0 to go back): ", 0, 1000000, &id) || id == 0)
        return;

    r = reservation_find_by_id(&app->reservations, id);
    if (!r)
        printf("  No reservation with ID %d.\n", id);
    else if (r->status == STATUS_CANCELLED)
        printf("  Reservation #%d is cancelled - no invoice.\n", id);
    else if (invoice_write(r, INVOICE_DIR, path, sizeof path))
        printf("  Invoice saved: %s\n", path);
}

static void action_manage_rooms(App *app)
{
    for (;;) {
        int choice;

        printf("\n--- Manage rooms and tariffs ---\n");
        rooms_print(&app->rooms);
        printf("  1. Add a room\n  2. Change a room's hourly rate\n  0. Back\n");
        if (!read_int("Choice: ", 0, 2, &choice) || choice == 0)
            return;

        if (choice == 1) {
            Room r;
            double rate;
            int cap;
            char equip[EQUIP_LEN];

            memset(&r, 0, sizeof r);
            if (!ask_nonempty("Room name: ", r.name, sizeof r.name))
                continue;
            if (room_find(&app->rooms, r.name)) {
                printf("  A room with that name already exists.\n");
                continue;
            }
            if (!read_int("Capacity: ", 1, 100000, &cap) ||
                !read_double("Hourly rate: ", 0.0, &rate))
                return;
            read_line("Equipment (comma separated, optional): ", equip, sizeof equip);
            sanitize(equip);
            r.capacity = cap;
            r.hourly_rate = rate;
            snprintf(r.equipment, sizeof r.equipment, "%s", equip);
            if (room_list_add(&app->rooms, &r)) {
                save_rooms(app);
                printf("  Room added.\n");
            } else {
                printf("  Out of memory.\n");
            }
        } else {
            int no;
            double rate;

            if (app->rooms.count == 0)
                continue;
            if (!read_int("Room number (0 to cancel): ", 0, (int)app->rooms.count, &no) || no == 0)
                continue;
            if (!read_double("New hourly rate: ", 0.0, &rate))
                return;
            room_at(&app->rooms, (size_t)no - 1)->hourly_rate = rate;
            save_rooms(app);
            printf("  Rate updated. Existing reservations keep the price they were booked at.\n");
        }
    }
}

// main

static void print_menu(void)
{
    printf("\n=========== MEETING ROOM RESERVATIONS ===========\n");
    printf("  1. List rooms and tariffs\n");
    printf("  2. New reservation\n");
    printf("  3. Cancel a reservation\n");
    printf("  4. List all reservations\n");
    printf("  5. Search reservations by client\n");
    printf("  6. Daily schedule\n");
    printf("  7. (Re)generate an invoice\n");
    printf("  8. Statistics\n");
    printf("  9. Manage rooms and tariffs\n");
    printf(" 10. Waiting list\n");
    printf(" 11. Undo last action\n");
    printf("  0. Exit\n");
}

static void startup(App *app)
{
    int n;

    room_list_init(&app->rooms);
    reservation_list_init(&app->reservations);
    waitlist_init(&app->waiting);
    undo_init(&app->undo);
    ensure_dir("config");
    ensure_dir("data");
    ensure_dir(INVOICE_DIR);

    n = rooms_load(&app->rooms, CONFIG_FILE);
    if (n <= 0) {
        printf("No tariff file found - creating %s with default rooms.\n", CONFIG_FILE);
        rooms_load_defaults(&app->rooms);
        save_rooms(app);
    }

    n = reservations_load(&app->reservations, DATA_FILE);
    if (n >= 0)
        printf("Loaded %d reservation(s) from %s.\n", n, DATA_FILE);
}

int main(void)
{
    App app;
    int choice;

    startup(&app);

    for (;;) {
        print_menu();
        if (!read_int("Your choice: ", 0, 11, &choice) || choice == 0)
            break;
        switch (choice) {
        case 1: rooms_print(&app.rooms);          break;
        case 2: action_book(&app);                break;
        case 3: action_cancel(&app);              break;
        case 4: action_list_all(&app);            break;
        case 5: action_search_client(&app);       break;
        case 6: action_daily_schedule(&app);      break;
        case 7: action_invoice(&app);             break;
        case 8: stats_print(&app.reservations, &app.rooms); break;
        case 9: action_manage_rooms(&app);        break;
        case 10: action_waiting_list(&app);       break;
        case 11: action_undo(&app);               break;
        }
    }

    save_reservations(&app);   // data zeeda saved after every change; hedhi one last safety net
    room_list_free(&app.rooms);
    reservation_list_free(&app.reservations);
    waitlist_free(&app.waiting);
    undo_free(&app.undo);
    printf("Goodbye!\n");
    return 0;
}
