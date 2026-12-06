#ifndef UTILS_H
#define UTILS_H

#include <stddef.h>

//hedhouma es strings
void trim(char *s);                                   // kima strip mte3 python
void sanitize(char *s);                               // ; w | ywallou space
int  str_eq_nocase(const char *a, const char *b);
int  str_contains_nocase(const char *haystack, const char *needle);
int  split_fields(char *line, char sep, char **fields, int max);

// dates & times
int  is_valid_date(const char *s);                    // strict YYYY-MM-DD, real calendar date
int  parse_time(const char *s, int *minutes);         // "H:MM" or "HH:MM" -> minutes since 00:00
void format_time(int minutes, char out[6]);           // minutes -> "HH:MM"
void format_duration(int minutes, char *out, size_t n); // 150 is "2h 30min"

// console input (all return 0 on end of input baaz ya3ni)
int  read_line(const char *prompt, char *buf, size_t size);
int  read_int(const char *prompt, int min, int max, int *out);
int  read_double(const char *prompt, double min, double *out);
int  confirm(const char *prompt);                     // y/n question kima li f shell w fazet

// filesystem
void ensure_dir(const char *path);

#endif
