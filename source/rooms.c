#include "rooms.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utils.h"

void room_list_init(RoomList *list)
{
    list->head = NULL;
    list->tail = NULL;
    list->count = 0;
}

void room_list_free(RoomList *list)
{
    RoomNode *n = list->head;

    while (n) {
        RoomNode *next = n->next;

        free(n);
        n = next;
    }
    room_list_init(list);
}

int room_list_add(RoomList *list, const Room *room)
{
    RoomNode *n = malloc(sizeof *n);

    if (!n)
        return 0;
    n->data = *room;
    n->next = NULL;
    if (list->tail)
        list->tail->next = n;
    else
        list->head = n;
    list->tail = n;
    list->count++;
    return 1;
}

Room *room_at(const RoomList *list, size_t index)
{
    RoomNode *n = list->head;

    while (n && index--)
        n = n->next;
    return n ? &n->data : NULL;
}

Room *room_find(const RoomList *list, const char *name)
{
    for (RoomNode *n = list->head; n; n = n->next) {
        if (str_eq_nocase(n->data.name, name))
            return &n->data;
    }
    return NULL;
}

int rooms_load(RoomList *list, const char *path)
{
    FILE *f = fopen(path, "r");
    char line[512];
    int loaded = 0, lineno = 0;

    if (!f)
        return -1;

    while (fgets(line, sizeof line, f)) {
        char *fields[4];
        char *end;
        Room r;
        long cap;
        double rate;
        int n;

        lineno++;
        trim(line);
        if (line[0] == '\0' || line[0] == '#')
            continue;

        n = split_fields(line, ';', fields, 4);
        if (n < 3) {
            fprintf(stderr, "%s:%d: expected name;capacity;rate;equipment - line skipped\n", path, lineno);
            continue;
        }
        for (int i = 0; i < n; i++)
            trim(fields[i]);

        cap = strtol(fields[1], &end, 10);
        if (*end != '\0' || cap <= 0 || cap > 100000) {
            fprintf(stderr, "%s:%d: invalid capacity - line skipped\n", path, lineno);
            continue;
        }
        rate = strtod(fields[2], &end);
        if (*end != '\0' || rate < 0) {
            fprintf(stderr, "%s:%d: invalid hourly rate - line skipped\n", path, lineno);
            continue;
        }
        if (fields[0][0] == '\0' || room_find(list, fields[0])) {
            fprintf(stderr, "%s:%d: empty or duplicate room name - line skipped\n", path, lineno);
            continue;
        }

        memset(&r, 0, sizeof r);
        snprintf(r.name, sizeof r.name, "%s", fields[0]);
        r.capacity = (int)cap;
        r.hourly_rate = rate;
        snprintf(r.equipment, sizeof r.equipment, "%s", n == 4 ? fields[3] : "");

        if (!room_list_add(list, &r)) {
            fprintf(stderr, "Out of memory while loading rooms\n");
            break;
        }
        loaded++;
    }
    fclose(f);
    return loaded;
}

int rooms_save(const RoomList *list, const char *path)
{
    FILE *f = fopen(path, "w");

    if (!f) {
        fprintf(stderr, "Cannot write '%s': %s\n", path, strerror(errno));
        return 0;
    }
    fprintf(f, "# Rooms and tariffs\n# name;capacity;hourly_rate;equipment\n");
    for (const RoomNode *n = list->head; n; n = n->next) {
        const Room *r = &n->data;
        fprintf(f, "%s;%d;%.2f;%s\n", r->name, r->capacity, r->hourly_rate, r->equipment);
    }
    return fclose(f) == 0;
}

void rooms_load_defaults(RoomList *list)
{
    static const Room defaults[] = {
        {"Boardroom",       12, 25.00, "Projector, Whiteboard, Video conferencing"},
        {"Huddle Room",      4, 10.00, "TV screen"},
        {"Training Room",   30, 40.00, "Projector, Sound system, Flipcharts"},
        {"Creative Studio",  8, 18.50, "Whiteboard, Wall screen"},
    };

    for (size_t i = 0; i < sizeof defaults / sizeof defaults[0]; i++)
        room_list_add(list, &defaults[i]);
}

void rooms_print(const RoomList *list)
{
    printf("\n  #  %-18s %8s %12s  %s\n", "Room", "Capacity", "Rate / hour", "Equipment");
    printf("  -- %-18s %8s %12s  %s\n", "------------------", "--------", "------------", "---------");
    size_t i = 0;

    for (const RoomNode *n = list->head; n; n = n->next, i++) {
        const Room *r = &n->data;
        printf("  %-2zu %-18s %8d %9.2f %s  %s\n", i + 1, r->name, r->capacity,
               r->hourly_rate, CURRENCY, r->equipment);
    }
    printf("\n");
}
