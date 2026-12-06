#ifndef MODELS_H
#define MODELS_H

#include <stddef.h>

#define NAME_LEN   64
#define EQUIP_LEN  128
#define DATE_LEN   11            // "YYYY-MM-DD" + '\0'
#define CURRENCY   "$"

typedef enum {
    STATUS_CONFIRMED = 0,
    STATUS_CANCELLED = 1
} Status;

// A bookable meeting room.
typedef struct {
    char   name[NAME_LEN];
    int    capacity;             // max number of people
    double hourly_rate;          // price per hour
    char   equipment[EQUIP_LEN]; // free text, e.g. "Projector, Whiteboard"
} Room;

// A reservation. Times are stored as minutes since midnight.
typedef struct {
    int    id;
    char   client_name[NAME_LEN];
    char   room_name[NAME_LEN];
    char   date[DATE_LEN];       // YYYY-MM-DD
    int    start_min;
    int    end_min;
    int    people;
    double price;                // fixed at booking time
    Status status;
} Reservation;

// growable arrays (heap allocated, doubled when full)
// singly linked lists (one heap-allocated node per element, new elements added at the tail
// so the insertion order is kept)
typedef struct RoomNode {
    Room             data;
    struct RoomNode *next;
} RoomNode;
               
typedef struct {
    RoomNode *head;
    RoomNode *tail;
    size_t    count;
} RoomList;

typedef struct ReservationNode {
    Reservation             data;
    struct ReservationNode *next;
} ReservationNode;

typedef struct {
    ReservationNode *head;
    ReservationNode *tail;
    size_t           count;
    int              next_id;
} ReservationList;

// queue (FIFO) - waiting list: booking requests that clashed with an existing reservation
// enqueued at the tail, served from the head when a slot is freed
typedef struct WaitNode {
    Reservation      data;       // the request (id = 0 until it is really booked)
    struct WaitNode *next;
} WaitNode;

typedef struct {
    WaitNode *head;
    WaitNode *tail;
    size_t    count;
} WaitQueue;

//stack (LIFO) - undo history: the last action done is the first one undone
typedef enum {
    UNDO_BOOKED = 0,             // undo = cancel that reservation
    UNDO_CANCELLED = 1           // undo = restore that reservation
} UndoKind;

typedef struct UndoNode {
    UndoKind         kind;
    int              reservation_id;
    struct UndoNode *next;
} UndoNode;

typedef struct {
    UndoNode *top;
    size_t    count;
} UndoStack;

#endif
