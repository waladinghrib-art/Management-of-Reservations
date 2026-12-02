#include "rooms.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utils.h"

void room_list_init(roomList *list)
{
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

void room_list_free(roomList *list)
{
    free(list->items);
    room_list_init(list);
}

int room_list_add(roomList *list, const Room *room)
{
    if (list->count == list->capacity) {
        size_t new_cap = list->capacity ? list->capacity * 2 : 8;
        Room *p = realloc(list->items, new_cap * sizeof *p);

        if (!p)
            return 0;
        list->items = p;
        list->capacity = new_cap;
    }
    list->items[list->count++] = *room;
    return 1;
}

Room *room_find(const roomList *list, const char *name)
{
    for (size_t i = 0; i < list->count; i++) {
        if (str_eq_nocase(list->items[i].name, name))
            return &list->items[i];
    }
    return NULL;
}

int rooms_load(roomList *list, const char *path)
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

int rooms_save(const roomList *list, const char *path)
{
    FILE *f = fopen(path, "w");

    if (!f) {
        fprintf(stderr, "Cannot write '%s': %s\n", path, strerror(errno));
        return 0;
    }
    fprintf(f, "# Rooms and tariffs\n# name;capacity;hourly_rate;equipment\n");
    for (size_t i = 0; i < list->count; i++) {
        const Room *r = &list->items[i];
        fprintf(f, "%s;%d;%.2f;%s\n", r->name, r->capacity, r->hourly_rate, r->equipment);
    }
    return fclose(f) == 0;
}

void rooms_load_defaults(roomList *list)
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

void rooms_print(const roomList *list)
{
    printf("\n  #  %-18s %8s %12s  %s\n", "Room", "Capacity", "Rate / hour", "Equipment");
    printf("  -- %-18s %8s %12s  %s\n", "------------------", "--------", "------------", "---------");
    for (size_t i = 0; i < list->count; i++) {
        const Room *r = &list->items[i];
        printf("  %-2zu %-18s %8d %9.2f %s  %s\n", i + 1, r->name, r->capacity,
               r->hourly_rate, currency, r->equipment);
    }
    printf("\n");
}