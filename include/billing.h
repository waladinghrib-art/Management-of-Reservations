#ifndef BILLING_H
#define BILLING_H

#include <stddef.h>

#include "models.h"

// builds "<dir>/invoice_0007.txt" for reservation id 7
void invoice_path(const char *dir, int reservation_id, char *out, size_t n);

// writes a simple text invoice (client, room, date, duration, amount) into its own file
// returns 1 on success and copies the file path into path_out (w tnejjm tkoun NULL)
int  invoice_write(const Reservation *r, const char *dir, char *path_out, size_t n);

// deletes the invoice of a cancelled reservation
void invoice_remove(const char *dir, int reservation_id);

#endif
