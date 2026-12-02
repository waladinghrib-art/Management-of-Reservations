#ifndef Billing_H
#define Billing_H

#include <stddef.h>

#include "models.h"

//behi hne lezm nnadhmou l contratoet mte3 reservaation, l invoices

// mithel reservation id 5 ta3ti directory dir>/invoice_0005.txt
void invoice_path(const char *dir, int reservation_id, char *out, size_t n);

// yekteb simple text invoice (client, room, date, duration, amount) fl file mte3ha hia
// yreturni 1 on success w ta3ml copies lel file path fi path_out (ama zeda tnejjm taswe NULL)
int  invoice_write(const Reservation *r, const char *dir, char *path_out, size_t n);

//wa9telli reservation tetcancel yremovi l invoice mte3ha
void invoice_remove(const char *dir, int reservation_id);

#endif