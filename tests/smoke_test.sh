#!/bin/sh
# End-to-end test: drives the real menu with scripted input in a throw-away folder.
set -e

ROOT=$(cd "$(dirname "$0")/.." && pwd)
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
cd "$WORK"

fail() { echo "SMOKE TEST FAILED: $1"; exit 1; }

# Session 1: book, book an overlapping slot (must fail), book too many people (must fail),
# search, cancel, then exit.
"$ROOT/reservations" > out1.txt <<'EOF'
2
1
Alice Martin
2026-12-15
10:00
11:30
6
2
1
Bob Stone
2026-12-15
11:00
12:00
3
2
2
Carol
2026-12-15
09:00
10:00
9
5
alice
6
2026-12-15
3
1
y
0
EOF
grep -q "Reservation confirmed"        out1.txt || fail "first booking not confirmed"
grep -q "already booked"               out1.txt || fail "overlap not detected"
grep -q "too small"                    out1.txt || fail "capacity not checked"
grep -q "1 reservation(s) found"       out1.txt || fail "search by client"
grep -q "cancelled; the slot is free"  out1.txt || fail "cancellation"
[ ! -f invoices/invoice_0001.txt ]               || fail "invoice should be removed after cancel"
[ -f data/reservations.txt ]                     || fail "data file missing"

# Session 2: restart -> data must be reloaded; the freed slot can be booked again.
"$ROOT/reservations" > out2.txt <<'EOF'
2
1
Bob Stone
2026-12-15
10:00
11:30
6
8
0
EOF
grep -q "Loaded 1 reservation"   out2.txt || fail "data not reloaded at startup"
grep -q "Reservation confirmed"  out2.txt || fail "freed slot could not be rebooked"
grep -q "37.50"                  invoices/invoice_0002.txt || fail "invoice amount wrong"
grep -q "Revenue per room"       out2.txt || fail "statistics missing"

echo "Smoke test passed."