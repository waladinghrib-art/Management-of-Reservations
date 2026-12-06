#ifndef ROOMS_H
#define ROOMS_H

#include "models.h"

void  room_list_init(RoomList *list);
void  room_list_free(RoomList *list);

int   room_list_add(RoomList *list, const Room *room);     // 1 = ok, 0 = out of memory
Room *room_find(const RoomList *list, const char *name);   // case-insensitive; NULL if absent

int   room_list_add(RoomList *list, const Room *room);     // 1 = ok, 0 = out of memory
Room *room_at(const RoomList *list, size_t index);        // 0-based position, NULL if out of range
Room *room_find(const RoomList *list, const char *name);   // case-insensitive, NULL if absent

int   rooms_load(RoomList *list, const char *path);
int   rooms_save(const RoomList *list, const char *path);  // 1 = ok, 0 = error eez
void  rooms_load_defaults(RoomList *list);

void  rooms_print(const RoomList *list);

#endif
