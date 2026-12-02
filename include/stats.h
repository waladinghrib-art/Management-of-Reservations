#ifndef STATS_H
#define STATS_H

#include "models.h"

/*• Calculer le chiffre d'affaires par salle /per room
• Compter le nombre de réservations par mois /per month
• Afficher les salles les plus populaires .just print
*/

typedef struct {
    char   name[len_name];
    int    bookings;
    int    minutes;
    double revenue;
} roomStat;

typedef struct {
    char   month[8];      // "yyyy-mm" 5ir
    int    bookings;
    double revenue;
} monthStat;

// only CONFIRMED reservations are counted, the arrays are heap allocated (free them)
// room stats are sorted by number of bookings (and then by revenue), most popular first
// month stats are sorted chronologically, returns 0 on out-of-memory
int stats_by_room(const reservationList *res, const roomList *rooms, roomStat **out, size_t *count);
int stats_by_month(const reservationList *res, monthStat **out, size_t *count);

void stats_print(const reservationList *res, const roomList *rooms);

#endif