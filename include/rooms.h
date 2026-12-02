#ifndef Rooms_H
#define Rooms_H

#include "models.h"

void  room_list_init(roomList *list);
void  room_list_free(roomList *list);
int   room_list_add(roomList *list, const Room *room);     // 1 = ok, 0 = out of memory */
Room *room_find(const roomList *list, const char *name);   // case-insensitive, NULL if absent


int   rooms_load(roomList *list, const char *path);
int   rooms_save(const roomList *list, const char *path);  // 1 = ok, 0 = error
void  rooms_load_defaults(roomList *list);

void  rooms_print(const roomList *list);

#endif