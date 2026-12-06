// unit tests for the core logic (bel3arbi mouch console w I/O); run with: make test
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "billing.h"
#include "reservations.h"
#include "rooms.h"
#include "stats.h"
#include "utils.h"

static int failures = 0, checks = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        checks++;                                                                \
        if (!(cond)) {                                                           \
            failures++;                                                          \
            printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);               \
        }                                                                        \
    } while (0)

static void test_dates_and_times(void)
{
    int m;

    CHECK(is_valid_date("2026-12-15"));
    CHECK(is_valid_date("2028-02-29"));      // leap year
    CHECK(!is_valid_date("2027-02-29"));
    CHECK(!is_valid_date("2026-13-01"));
    CHECK(!is_valid_date("2026-4-05"));
    CHECK(!is_valid_date("15/12/2026"));
    CHECK(!is_valid_date(""));

    CHECK(parse_time("09:30", &m) && m == 570);
    CHECK(parse_time("9:05", &m) && m == 545);
    CHECK(!parse_time("24:00", &m));
    CHECK(!parse_time("12:60", &m));
    CHECK(!parse_time("noon", &m));
    CHECK(!parse_time("12:30pm", &m));
}

static void test_booking_rules(void)
{
    RoomList rooms;
    ReservationList list;
    Reservation r;
    int clash = 0;

    room_list_init(&rooms);
    reservation_list_init(&list);
    rooms_load_defaults(&rooms);                 // Boardroom: 12 people, 25.00/h

    CHECK(reservation_create(&list, &rooms, "Alice", "Boardroom", "2026-12-15", 600, 690, 6, &r, &clash) == BOOK_OK);
    CHECK(r.id == 1);
    CHECK(fabs(r.price - 37.50) < 0.001);        // 1h30 x 25.00 

    // overlaps 
    CHECK(reservation_create(&list, &rooms, "Bob", "boardroom", "2026-12-15", 630, 720, 2, NULL, &clash) == BOOK_ERR_OVERLAP);
    CHECK(clash == 1);
    CHECK(reservation_create(&list, &rooms, "Bob", "Boardroom", "2026-12-15", 540, 601, 2, NULL, NULL) == BOOK_ERR_OVERLAP);
    CHECK(reservation_create(&list, &rooms, "Bob", "Boardroom", "2026-12-15", 560, 700, 2, NULL, NULL) == BOOK_ERR_OVERLAP);

    // back-to-back is fine, so are other days and other rooms 
    CHECK(reservation_create(&list, &rooms, "Bob", "Boardroom", "2026-12-15", 690, 750, 2, NULL, NULL) == BOOK_OK);
    CHECK(reservation_create(&list, &rooms, "Bob", "Boardroom", "2026-12-15", 540, 600, 2, NULL, NULL) == BOOK_OK);
    CHECK(reservation_create(&list, &rooms, "Bob", "Boardroom", "2026-12-16", 600, 690, 2, NULL, NULL) == BOOK_OK);
    CHECK(reservation_create(&list, &rooms, "Bob", "Huddle Room", "2026-12-15", 600, 690, 2, NULL, NULL) == BOOK_OK);

    // other validation 
    CHECK(reservation_create(&list, &rooms, "Eve", "Huddle Room", "2026-12-20", 600, 660, 5, NULL, NULL) == BOOK_ERR_CAPACITY);
    CHECK(reservation_create(&list, &rooms, "Eve", "Huddle Room", "2026-12-20", 600, 660, 0, NULL, NULL) == BOOK_ERR_PEOPLE);
    CHECK(reservation_create(&list, &rooms, "Eve", "Nowhere", "2026-12-20", 600, 660, 2, NULL, NULL) == BOOK_ERR_ROOM);
    CHECK(reservation_create(&list, &rooms, "Eve", "Huddle Room", "2026-02-30", 600, 660, 2, NULL, NULL) == BOOK_ERR_DATE);
    CHECK(reservation_create(&list, &rooms, "Eve", "Huddle Room", "2026-12-20", 660, 600, 2, NULL, NULL) == BOOK_ERR_TIME);
    CHECK(reservation_create(&list, &rooms, "Eve", "Huddle Room", "2026-12-20", 600, 600, 2, NULL, NULL) == BOOK_ERR_TIME);

    // a failed booking must not consume an id 
    CHECK(list.next_id == 6);

    // cancelling frees the slot
    CHECK(reservation_cancel(&list, 1) == CANCEL_OK);
    CHECK(reservation_cancel(&list, 1) == CANCEL_ALREADY);
    CHECK(reservation_cancel(&list, 99) == CANCEL_NOT_FOUND);
    CHECK(reservation_create(&list, &rooms, "Carl", "Boardroom", "2026-12-15", 600, 690, 4, NULL, NULL) == BOOK_OK);

    room_list_free(&rooms);
    reservation_list_free(&list);
}

static void test_persistence(void)
{
    RoomList rooms;
    ReservationList a, b;
    const char *path = "tests/_tmp_reservations.txt";

    room_list_init(&rooms);
    reservation_list_init(&a);
    reservation_list_init(&b);
    rooms_load_defaults(&rooms);

    reservation_create(&a, &rooms, "Alice", "Boardroom", "2026-12-15", 600, 690, 6, NULL, NULL);
    reservation_create(&a, &rooms, "Bob", "Huddle Room", "2027-01-05", 480, 540, 3, NULL, NULL);
    reservation_cancel(&a, 2);
    CHECK(reservations_save(&a, path));

    CHECK(reservations_load(&b, path) == 2);
    CHECK(b.count == 2 && b.next_id == 3);
    CHECK(strcmp(b.head->data.client_name, "Alice") == 0);
    CHECK(b.head->next->data.status == STATUS_CANCELLED);
    CHECK(fabs(b.head->data.price - 37.50) < 0.001);
    CHECK(b.tail == b.head->next && b.tail->next == NULL);
    CHECK(reservations_load(&b, "tests/does_not_exist.txt") == -1);

    remove(path);
    room_list_free(&rooms);
    reservation_list_free(&a);
    reservation_list_free(&b);
}

static void test_rooms_file(void)
{
    RoomList a, b;
    const char *path = "tests/_tmp_rooms.cfg";

    room_list_init(&a);
    room_list_init(&b);
    rooms_load_defaults(&a);
    CHECK(rooms_save(&a, path));
    CHECK(rooms_load(&b, path) == 4);
    CHECK(room_find(&b, "training room") != NULL);
    CHECK(fabs(room_find(&b, "Creative Studio")->hourly_rate - 18.50) < 0.001);

    remove(path);
    room_list_free(&a);
    room_list_free(&b);
}

static void test_stats_and_invoice(void)
{
    RoomList rooms;
    ReservationList list;
    RoomStat *rs = NULL;
    MonthStat *ms = NULL;
    size_t nr = 0, nm = 0;
    char path[256], line[128];
    FILE *f;
    int found_amount = 0;

    room_list_init(&rooms);
    reservation_list_init(&list);
    rooms_load_defaults(&rooms);

    reservation_create(&list, &rooms, "A", "Boardroom", "2026-11-03", 600, 660, 2, NULL, NULL);   /* 25.00 */
    reservation_create(&list, &rooms, "B", "Boardroom", "2026-12-03", 600, 720, 2, NULL, NULL);   /* 50.00 */
    reservation_create(&list, &rooms, "C", "Huddle Room", "2026-12-04", 600, 660, 2, NULL, NULL); /* 10.00 */
    reservation_create(&list, &rooms, "D", "Huddle Room", "2026-12-05", 600, 660, 2, NULL, NULL); /* 10.00 */
    reservation_create(&list, &rooms, "E", "Huddle Room", "2026-12-06", 600, 660, 2, NULL, NULL); /* cancelled below */
    reservation_cancel(&list, 5);

    CHECK(stats_by_room(&list, &rooms, &rs, &nr));
    CHECK(nr == 4);
    CHECK(strcmp(rs[0].name, "Boardroom") == 0 && rs[0].bookings == 2 && fabs(rs[0].revenue - 75.0) < 0.001);
    CHECK(strcmp(rs[1].name, "Huddle Room") == 0 && rs[1].bookings == 2 && fabs(rs[1].revenue - 20.0) < 0.001);
    CHECK(rs[2].bookings == 0);

    CHECK(stats_by_month(&list, &ms, &nm));
    CHECK(nm == 2);
    CHECK(strcmp(ms[0].month, "2026-11") == 0 && ms[0].bookings == 1);
    CHECK(strcmp(ms[1].month, "2026-12") == 0 && ms[1].bookings == 3);

    ensure_dir("tests/_tmp_invoices");
    CHECK(invoice_write(&list.head->next->data, "tests/_tmp_invoices", path, sizeof path));
    f = fopen(path, "r");
    CHECK(f != NULL);
    if (f) {
        while (fgets(line, sizeof line, f))
            if (strstr(line, "50.00"))
                found_amount = 1;
        fclose(f);
    }
    CHECK(found_amount);
    invoice_remove("tests/_tmp_invoices", 2);
    remove("tests/_tmp_invoices");

    free(rs);
    free(ms);
    room_list_free(&rooms);
    reservation_list_free(&list);
}

static void test_waitlist_and_undo(void)
{
    ReservationList list;
    RoomList rooms;
    WaitQueue q;
    UndoStack st;
    Reservation req, got;
    UndoKind kind;
    int id;

    reservation_list_init(&list);
    room_list_init(&rooms);
    rooms_load_defaults(&rooms);
    waitlist_init(&q);
    undo_init(&st);

    /* queue: first in, first out */
    CHECK(!waitlist_dequeue(&q, &got));
    memset(&req, 0, sizeof req);
    snprintf(req.room_name, sizeof req.room_name, "Boardroom");
    snprintf(req.date, sizeof req.date, "2026-12-20");
    req.start_min = 600; req.end_min = 660; req.people = 4;
    snprintf(req.client_name, sizeof req.client_name, "First");
    CHECK(waitlist_enqueue(&q, &req));
    snprintf(req.client_name, sizeof req.client_name, "Second");
    CHECK(waitlist_enqueue(&q, &req));
    snprintf(req.client_name, sizeof req.client_name, "Third");
    req.start_min = 720; req.end_min = 780;                  /* a different, free slot */
    CHECK(waitlist_enqueue(&q, &req));
    CHECK(q.count == 3 && strcmp(q.head->data.client_name, "First") == 0 && q.tail->next == NULL);

    /* slot taken: First and Second still clash, Third (free slot) is served; the others keep their order */
    CHECK(reservation_create(&list, &rooms, "Owner", "Boardroom", "2026-12-20", 600, 660, 2, NULL, NULL) == BOOK_OK);
    CHECK(waitlist_promote_next(&q, &list, &rooms, &got) && strcmp(got.client_name, "Third") == 0);
    CHECK(q.count == 2 && strcmp(q.head->data.client_name, "First") == 0 &&
          strcmp(q.tail->data.client_name, "Second") == 0);

    /* free the slot: First is served before Second, then Second still clashes with First */
    CHECK(reservation_cancel(&list, 1) == CANCEL_OK);
    CHECK(waitlist_promote_next(&q, &list, &rooms, &got) && strcmp(got.client_name, "First") == 0);
    CHECK(!waitlist_promote_next(&q, &list, &rooms, &got) && q.count == 1);

    /* stack: last in, first out */
    CHECK(!undo_pop(&st, &kind, &id));
    CHECK(undo_push(&st, UNDO_BOOKED, 1) && undo_push(&st, UNDO_CANCELLED, 2) && undo_push(&st, UNDO_BOOKED, 3));
    CHECK(st.count == 3);
    CHECK(undo_pop(&st, &kind, &id) && kind == UNDO_BOOKED && id == 3);
    CHECK(undo_pop(&st, &kind, &id) && kind == UNDO_CANCELLED && id == 2);
    CHECK(undo_pop(&st, &kind, &id) && kind == UNDO_BOOKED && id == 1);
    CHECK(!undo_pop(&st, &kind, &id));

    /* restoring a cancelled reservation: only if its slot is still free */
    CHECK(reservation_restore(&list, 1) == -1);              /* #1 cancelled, slot now held by First */
    CHECK(reservation_restore(&list, 999) == 0);
    CHECK(reservation_cancel(&list, 2) == CANCEL_OK);        /* free it again... */
    CHECK(reservation_restore(&list, 2) == 1 && reservation_find_by_id(&list, 2)->status == STATUS_CONFIRMED);

    waitlist_free(&q);
    undo_free(&st);
    CHECK(q.count == 0 && q.head == NULL && q.tail == NULL && st.top == NULL);
    reservation_list_free(&list);
    room_list_free(&rooms);
}

int main(void)
{
    test_dates_and_times();
    test_booking_rules();
    test_persistence();
    test_rooms_file();
    test_stats_and_invoice();
    test_waitlist_and_undo();

    printf("%d checks, %d failure(s)\n", checks, failures);
    return failures ? 1 : 0;
}
