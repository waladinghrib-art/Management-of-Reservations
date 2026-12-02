#ifndef Reservations_H
#define Reservations_H

#include "models.h"
#include <stddef.h>

/*
• Vérifier d'abord la disponibilité
• Vérifier que la salle a la capacité suffisante
• Empêcher les réservations qui se chevauchent
• Calcul automatique du tarif : tarif_horaire × durée

behi just fl verification ndefiniw les erreurs li bech nflagiwhom fi ensemble
*/

typedef enum{
    OK = 0, //par defaut mouch mrigla
    err_date,       // ddate mouch maktouba mm-dd-yyyy
    err_time,       // l user keetb l'end 9bal sstart
    err_room,       //rroom li y7ebb 3liha me fammech menha
    err_overlap,    // overlap reservation m3a room deja booked
    err_capacity,   // barcha 3bed, akther men capacity er room
    err_ppl,     //keetb 0 3bed (wela negatif)
    err_memory //self explanatory
} bookingResult;

//taww erreurs l cancellation

typedef enum {
    OK = 0,
    nfound, //reservation ma fammech
    already //already cancelled
} cancelResult;

// initialization w freeing 
void  reservation_list_init(reservationList *list);
void  reservation_list_free(reservationList *list);

// Price = hourly rate * duration, rounded to cents, sta3melt ddollar 5atrou kinda more serious w stuff
double reservation_price(double hourly_rate, int start, int end);

/*ken l user yrequest reservation w l booking duration toverlapi m3a wa7da mte3 reservation o5ra, l fonction hedhi treturni reservation loula sinon NULL
w ken reservation toufe fi wa9t w wa7do5ra tebde fard wa9t trajja3 NULL zeda
ofc medem pointer donc dereferenced*/
const Reservation *reservation_find_conflict(const reservationList *list, const char *room_name, const char *date, int start_min, int end_min);

bookingResult reservation_create(reservationList *list, const roomList *rooms, const char *client, const char *room_name, const char *date, int start_min, int end_min, int people, Reservation *out, int *conflict_id);

Reservation *reservation_find_by_id(const reservationList *list, int id);

cancelResult reservation_cancel(reservationList *list, int id);

const char  *booking_result_message(bookingResult r);
const char  *status_name(Status s);

int   reservations_load(reservationList *list, const char *path);
int   reservations_save(const reservationList *list, const char *path);   /* 1 = ok */

void  reservation_print_header(void);
void  reservation_print_row(const Reservation *r);

#endif
