#ifndef STATS_H
#define STATS_H

#include "models.h"

typedef struct {
    char   name[NAME_LEN];
    int    bookings;
    int    minutes;
    double revenue;
} RoomStat;

typedef struct {
    char   month[8];      // "YYYY-MM"
    int    bookings;
    double revenue;
} MonthStat;
 
int stats_by_room(const ReservationList *res, const RoomList *rooms, RoomStat **out, size_t *count);
int stats_by_month(const ReservationList *res, MonthStat **out, size_t *count);

void stats_print(const ReservationList *res, const RoomList *rooms);

#endif
