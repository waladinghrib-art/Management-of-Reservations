#ifndef RESERVATIONS_H
#define RESERVATIONS_H

#include "models.h"

typedef enum {
    BOOK_OK = 0,
    BOOK_ERR_DATE,       // date is not a valid YYYY-MM-DD
    BOOK_ERR_TIME,       // end time is not after start time
    BOOK_ERR_ROOM,       // unknown room
    BOOK_ERR_OVERLAP,    // room already booked in that slot
    BOOK_ERR_CAPACITY,   // more people than the room can hold
    BOOK_ERR_PEOPLE,     // fewer than one person
    BOOK_ERR_MEMORY
} BookingResult;

typedef enum {
    CANCEL_OK = 0,
    CANCEL_NOT_FOUND,
    CANCEL_ALREADY
} CancelResult;

void  reservation_list_init(ReservationList *list);
void  reservation_list_free(ReservationList *list);

// price = hourly rate x duration, rounded to cents
double reservation_price(double hourly_rate, int start_min, int end_min);

// returns the confirmed reservation that overlaps the requested slot, or NULL if the slot is free
// a booking that ends at 11:00 does not conflict with one that starts at 11:00
const Reservation *reservation_find_conflict(const ReservationList *list, const char *room_name,
                                             const char *date, int start_min, int end_min);

// validates everything (date, times, room, availability, capacity), computes the price and adds the
// reservation. On success *out receives a copy of it. On BOOK_ERR_OVERLAP *conflict_id (if not NULL)
// receives the id of the clashing reservation
BookingResult reservation_create(ReservationList *list, const RoomList *rooms, const char *client,
                                 const char *room_name, const char *date, int start_min, int end_min,
                                 int people, Reservation *out, int *conflict_id);

Reservation *reservation_find_by_id(const ReservationList *list, int id);
CancelResult reservation_cancel(ReservationList *list, int id);

// waiting list (queue, first in first out)
void  waitlist_init(WaitQueue *q);
void  waitlist_free(WaitQueue *q);
int   waitlist_enqueue(WaitQueue *q, const Reservation *request);   // 1 = ok, 0 = out of memory
int   waitlist_dequeue(WaitQueue *q, Reservation *out);             // 1 = ok, 0 = empty

// tries to book the oldest waiting request whose slot is now free. Requests that still clash keep
// their place in the queue; invalid ones are dropped. Returns 1 and fills *booked when one was booked
// (call again for the next), 0 when nobody could be served
int   waitlist_promote_next(WaitQueue *q, ReservationList *list, const RoomList *rooms, Reservation *booked);

// undo history (stack, last in first out)
void  undo_init(UndoStack *s);
void  undo_free(UndoStack *s);
int   undo_push(UndoStack *s, UndoKind kind, int reservation_id);   // 1 = ok, 0 = out of memory
int   undo_pop(UndoStack *s, UndoKind *kind, int *reservation_id);  // 1 = ok, 0 = empty

// puts a cancelled reservation back to CONFIRMED if its slot is still free (used by undo)
// returns 1 = restored, 0 = not found / not cancelled, -1 = the slot has been taken meanwhile
int   reservation_restore(ReservationList *list, int id);

const char  *booking_result_message(BookingResult r);
const char  *status_name(Status s);

// persistence: one reservation per line, fields separated by '|'
// load returns the number of reservations read, or -1 if the file does not exist
int   reservations_load(ReservationList *list, const char *path);
int   reservations_save(const ReservationList *list, const char *path);   // 1 = ok

void  reservation_print_header(void);
void  reservation_print_row(const Reservation *r);

#endif
