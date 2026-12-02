#ifndef Models_H
#define Models_H

#include <stddef.h>
#define len_name 64 //na3rech ay 7aja generique puissance 2, nbaddelha ba3d
#define currency "$" //dollar 5ir

/*Reservation (<u>id</u>, nom_client, #salle, date, heure_début, heure_fin, nombre_personnes, tarif, statut)
*/
typedef struct{
    int id; //primary key
    char client_name[len_name];
    int room_id; //foreign key
    char date[11]; //systeme americain logique akther: yyyy-mm-dd + \0 -> 11
    char start[9]; //hh:mm:ss +\0 -> 9
    char end[9];
    int num_ppl;
    double price; //ye5i tarif soum mao ma3neha??
    Status status; //na3mlouh ensemble?
} Reservation;

typedef enum{
    confirmed = 0, //par defaut
    cancelled = 1 
} Status;

//Salle(nom, capacité, tarif_horaire, équipements)

typedef struct{
    char name[len_name];
    int room_id; //foreign key
    double hourly_rate; //price/time = "rate", ay 7aja ma9souma b time esmha rate like duh
    char equipment[2*len_name]; 
} Room;

//taw des list bech nstochiwhom

typedef struct{
    Reservation *items; //nderefernci 5atr items is just a pointer
    size_t count; //9adeech men reservation majoudin fih
    size_t capacity; //9addech yhezz
    int next; //nest7a9 l id li mba3d
} reservationList;

typedef struct{
    Room *items; //nderefernci 5atr items is just a pointer
    size_t count; //9adeech men reservation majoudin fih
    size_t capacity; //9addech yhezz
} roomList;

#endif