/* Unit tests for the core logic (no console I/O). Run with: make test */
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
    CHECK(is_valid_date("2028-02-29"));      /* leap year */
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
    roomList rooms;
    reservationList list;
    Reservation r;
    int clash = 0;

    room_list_init(&rooms);
    reservation_list_init(&list);
    rooms_load_defaults(&rooms);                 /* Boardroom: 12 people, 25.00/h */

    CHECK(reservation_create(&list, &rooms, "Alice", "Boardroom", "2026-12-15", 600, 690, 6, &r, &clash) == OK);
    CHECK(r.id == 1);
    CHECK(fabs(r.price - 37.50) < 0.001);        /* 1h30 x 25.00 */

    /* overlaps */
    CHECK(reservation_create(&list, &rooms, "Bob", "boardroom", "2026-12-15", 630, 720, 2, NULL, &clash) == err_overlap);
    CHECK(clash == 1);
    CHECK(reservation_create(&list, &rooms, "Bob", "Boardroom", "2026-12-15", 540, 601, 2, NULL, NULL) == err_overlap);
    CHECK(reservation_create(&list, &rooms, "Bob", "Boardroom", "2026-12-15", 560, 700, 2, NULL, NULL) == err_overlap);

    /* back-to-back is fine, so are other days and other rooms */
    CHECK(reservation_create(&list, &rooms, "Bob", "Boardroom", "2026-12-15", 690, 750, 2, NULL, NULL) == OK);
    CHECK(reservation_create(&list, &rooms, "Bob", "Boardroom", "2026-12-15", 540, 600, 2, NULL, NULL) == OK);
    CHECK(reservation_create(&list, &rooms, "Bob", "Boardroom", "2026-12-16", 600, 690, 2, NULL, NULL) == OK);
    CHECK(reservation_create(&list, &rooms, "Bob", "Huddle Room", "2026-12-15", 600, 690, 2, NULL, NULL) == OK);

    /* other validation */
    CHECK(reservation_create(&list, &rooms, "Eve", "Huddle Room", "2026-12-20", 600, 660, 5, NULL, NULL) == err_capacity);
    CHECK(reservation_create(&list, &rooms, "Eve", "Huddle Room", "2026-12-20", 600, 660, 0, NULL, NULL) == err_ppl);
    CHECK(reservation_create(&list, &rooms, "Eve", "Nowhere", "2026-12-20", 600, 660, 2, NULL, NULL) == err_room);
    CHECK(reservation_create(&list, &rooms, "Eve", "Huddle Room", "2026-02-30", 600, 660, 2, NULL, NULL) == err_date);
    CHECK(reservation_create(&list, &rooms, "Eve", "Huddle Room", "2026-12-20", 660, 600, 2, NULL, NULL) == err_time);
    CHECK(reservation_create(&list, &rooms, "Eve", "Huddle Room", "2026-12-20", 600, 600, 2, NULL, NULL) == err_time);

    /* a failed booking must not consume an id */
    CHECK(list.next == 6);

    /* cancelling frees the slot */
    CHECK(reservation_cancel(&list, 1) == cancel_ok);
    CHECK(reservation_cancel(&list, 1) == already);
    CHECK(reservation_cancel(&list, 99) == nfound);
    CHECK(reservation_create(&list, &rooms, "Carl", "Boardroom", "2026-12-15", 600, 690, 4, NULL, NULL) == OK);

    room_list_free(&rooms);
    reservation_list_free(&list);
}

static void test_persistence(void)
{
    roomList rooms;
    reservationList a, b;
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
    CHECK(b.count == 2 && b.next == 3);
    CHECK(strcmp(b.items[0].client_name, "Alice") == 0);
    CHECK(b.items[1].status == cancelled);
    CHECK(fabs(b.items[0].price - 37.50) < 0.001);
    CHECK(reservations_load(&b, "tests/does_not_exist.txt") == -1);

    remove(path);
    room_list_free(&rooms);
    reservation_list_free(&a);
    reservation_list_free(&b);
}

static void test_rooms_file(void)
{
    roomList a, b;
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
    roomList rooms;
    reservationList list;
    roomStat *rs = NULL;
    monthStat *ms = NULL;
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
    CHECK(invoice_write(&list.items[1], "tests/_tmp_invoices", path, sizeof path));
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

int main(void)
{
    test_dates_and_times();
    test_booking_rules();
    test_persistence();
    test_rooms_file();
    test_stats_and_invoice();

    printf("%d checks, %d failure(s)\n", checks, failures);
    return failures ? 1 : 0;
}