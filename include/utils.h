#ifndef UTILS_H
#define UTILS_H

#include <stddef.h>

// es strings
void trim(char *s);                                   /* strip spaces at both ends, in place */
void sanitize(char *s);                               /* replace '|' ';' and control chars by ' ' */
int  str_eq_nocase(const char *a, const char *b);
int  str_contains_nocase(const char *haystack, const char *needle);
int  split_fields(char *line, char sep, char **fields, int max); /* split in place, returns field count */

// time/date utils
int  is_valid_date(const char *s);                    // strict YYYY-MM-DD = real calendar date
int  parse_time(const char *s, int *minutes);         // "H:MM" or "HH:MM" -> minutes since 00:00
void format_time(int minutes, char out[6]);           // minutes -> "HH:MM"
void format_duration(int minutes, char *out, size_t n); // mithel 150 -> "2h 30min"

// console input f terminal (all yreturniw 0 ki youfe l input)
int  read_line(const char *prompt, char *buf, size_t size);
int  read_int(const char *prompt, int min, int max, int *out);
int  read_double(const char *prompt, double min, double *out);
int  confirm(const char *prompt);                     // y/n question, 1 = yes

// filesystem w directories 
void ensure_dir(const char *path);

#endif