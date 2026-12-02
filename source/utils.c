#define _POSIX_C_SOURCE 200809L

#include "utils.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#define MKDIR(p) mkdir((p), 0755)
#endif

/* ------------------------------------------------------------------ strings */

void trim(char *s)
{
    size_t len = strlen(s);
    size_t start = 0;

    while (len > 0 && isspace((unsigned char)s[len - 1]))
        s[--len] = '\0';
    while (s[start] && isspace((unsigned char)s[start]))
        start++;
    if (start > 0)
        memmove(s, s + start, strlen(s + start) + 1);
}

void sanitize(char *s)
{
    for (; *s; s++) {
        if (*s == '|' || *s == ';' || iscntrl((unsigned char)*s))
            *s = ' ';
    }
}

int str_eq_nocase(const char *a, const char *b)
{
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return 0;
        a++;
        b++;
    }
    return *a == *b;
}

int str_contains_nocase(const char *haystack, const char *needle)
{
    size_t n = strlen(needle);

    if (n == 0)
        return 1;
    for (; *haystack; haystack++) {
        size_t i = 0;
        while (i < n && haystack[i] &&
               tolower((unsigned char)haystack[i]) == tolower((unsigned char)needle[i]))
            i++;
        if (i == n)
            return 1;
    }
    return 0;
}

/* Split "a;b;c;d" in place. At most `max` fields; the last one keeps the remainder. */
int split_fields(char *line, char sep, char **fields, int max)
{
    int n = 0;

    fields[n++] = line;
    for (char *p = line; *p && n < max; p++) {
        if (*p == sep) {
            *p = '\0';
            fields[n++] = p + 1;
        }
    }
    return n;
}

/* ------------------------------------------------------------ dates / times */

static int days_in_month(int year, int month)
{
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int leap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);

    if (month == 2 && leap)
        return 29;
    return days[month - 1];
}

int is_valid_date(const char *s)
{
    int y, m, d;

    if (strlen(s) != 10 || s[4] != '-' || s[7] != '-')
        return 0;
    for (int i = 0; i < 10; i++) {
        if (i == 4 || i == 7)
            continue;
        if (!isdigit((unsigned char)s[i]))
            return 0;
    }
    if (sscanf(s, "%4d-%2d-%2d", &y, &m, &d) != 3)
        return 0;
    if (y < 2000 || y > 2100 || m < 1 || m > 12)
        return 0;
    return d >= 1 && d <= days_in_month(y, m);
}

int parse_time(const char *s, int *minutes)
{
    int h, m;
    char extra;
    size_t len = strlen(s);

    if (len < 4 || len > 5 || s[len - 3] != ':')
        return 0;
    if (sscanf(s, "%d:%d%c", &h, &m, &extra) != 2)
        return 0;
    if (h < 0 || h > 23 || m < 0 || m > 59)
        return 0;
    *minutes = h * 60 + m;
    return 1;
}

void format_time(int minutes, char out[6])
{
    if (minutes < 0)
        minutes = 0;
    if (minutes > 24 * 60)
        minutes = 24 * 60;
    snprintf(out, 6, "%02d:%02d", minutes / 60, minutes % 60);
}

void format_duration(int minutes, char *out, size_t n)
{
    int h = minutes / 60;
    int m = minutes % 60;

    if (h > 0 && m > 0)
        snprintf(out, n, "%dh %02dmin", h, m);
    else if (h > 0)
        snprintf(out, n, "%dh", h);
    else
        snprintf(out, n, "%dmin", m);
}

/* ------------------------------------------------------------------- input */

int read_line(const char *prompt, char *buf, size_t size)
{
    if (prompt) {
        printf("%s", prompt);
        fflush(stdout);
    }
    if (!fgets(buf, (int)size, stdin))
        return 0;
    if (!strchr(buf, '\n')) {            /* line longer than buffer: discard the rest */
        int c;
        while ((c = getchar()) != '\n' && c != EOF)
            ;
    }
    trim(buf);
    return 1;
}

int read_int(const char *prompt, int min, int max, int *out)
{
    char buf[64];

    for (;;) {
        char *end;
        long v;

        if (!read_line(prompt, buf, sizeof buf))
            return 0;
        errno = 0;
        v = strtol(buf, &end, 10);
        if (buf[0] == '\0' || *end != '\0' || errno != 0 || v < min || v > max) {
            printf("  Please enter a whole number between %d and %d.\n", min, max);
            continue;
        }
        *out = (int)v;
        return 1;
    }
}

int read_double(const char *prompt, double min, double *out)
{
    char buf[64];

    for (;;) {
        char *end;
        double v;

        if (!read_line(prompt, buf, sizeof buf))
            return 0;
        errno = 0;
        v = strtod(buf, &end);
        if (buf[0] == '\0' || *end != '\0' || errno != 0 || v < min) {
            printf("  Please enter a number >= %.2f.\n", min);
            continue;
        }
        *out = v;
        return 1;
    }
}

int confirm(const char *prompt)
{
    char buf[16];

    for (;;) {
        if (!read_line(prompt, buf, sizeof buf))
            return 0;
        if (str_eq_nocase(buf, "y") || str_eq_nocase(buf, "yes"))
            return 1;
        if (str_eq_nocase(buf, "n") || str_eq_nocase(buf, "no"))
            return 0;
        printf("  Please answer y or n.\n");
    }
}

/* -------------------------------------------------------------- filesystem */

void ensure_dir(const char *path)
{
    if (MKDIR(path) != 0 && errno != EEXIST)
        fprintf(stderr, "Warning: cannot create directory '%s': %s\n", path, strerror(errno));
}