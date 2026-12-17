# stresstest.py - CDX stress test for the foxdbf binding
#
# Run:
#   python stresstest.py            (N = 100000)
#   python stresstest.py 10000      (quick run with a smaller N)
#
# Needs foxdbf.dll and foxdbf.py in the same folder or path.
# Disk space for N = 10M: roughly 1 GB for DBF + FPT, plus the CDX.

from foxdbf import fox
import datetime
import os
import random
import sys
import time

N = int(sys.argv[1]) if len(sys.argv) > 1 else 100000
PROGRESS = max(1, N // 100)
SEED = 12345                      # same seed = same data on every run

BASE = "STRESS"
DBF = b"STRESS.DBF"

PEOPLE = ["Alice", "Mike", "Bill", "Anna", "John", "Kate", "Peter", "Laura",
          "Tom", "Emma", "Oscar", "Nina", "David", "Sofia", "Mark", "Julia",
          "Eric", "Marta", "Victor", "Elena"]

PAIRS = [("Alice", "Mike"), ("Bill", "Mike"), ("Anna", "John"),
         ("Kate", "Peter"), ("Laura", "Tom"), ("Emma", "Oscar"),
         ("Nina", "David"), ("Sofia", "Mark"), ("Julia", "Eric"),
         ("Marta", "Victor"), ("Elena", "Alice"), ("John", "Bill")]

THINGS = ["bicycle", "lamp", "chair", "table", "phone",
          "laptop", "sofa", "camera", "watch", "guitar"]

FIRST_DAY = datetime.date(2022, 1, 1)
LAST_DAY = datetime.date(2026, 12, 16)


# ----------------------------------------------------------------------
# helpers
# ----------------------------------------------------------------------

def banner(title):
    print("")
    print("=" * 70)
    print("  " + title)
    print("=" * 70)

def clean(base):
    for ext in [".DBF", ".dbf", ".FPT", ".fpt", ".CDX", ".cdx"]:
        p = base + ext
        if os.path.isfile(p):
            os.remove(p)
            print("  removed " + p)

def text(db, i):
    val = fox.getstr(db, i)
    return val.decode("latin-1", errors="replace").strip() if val else ""

def ymd(s):
    """Date field text -> YYYYMMDD (accepts YYYYMMDD or DD.MM.YYYY)."""
    if len(s) >= 10 and s[2] == "." and s[5] == ".":
        return s[6:10] + s[3:5] + s[0:2]
    return s[:8]

def pretty(s):
    """YYYYMMDD -> DD.MM.YYYY"""
    return "%s.%s.%s" % (s[6:8], s[4:6], s[0:4])


# ----------------------------------------------------------------------
# build: table, three CDX tags, N inserts
# ----------------------------------------------------------------------

def make_calendar():
    """For each day: its date strings and who can sell on that day."""
    # every person has own attendance rate, so working days differ
    rate = {p: random.uniform(0.25, 0.90) for p in PEOPLE}
    days = []
    d = FIRST_DAY
    while d <= LAST_DAY:
        present = set(p for p in PEOPLE if random.random() < rate[p])
        if not present:
            present.add(random.choice(PEOPLE))
        sellers = [p.encode("ascii") for p in PEOPLE if p in present]
        sellers += [("%s & %s" % (a, b)).encode("ascii")
                    for a, b in PAIRS if a in present and b in present]
        days.append((d.strftime("%Y%m%d").encode("ascii"),
                     d.strftime("%d.%m.%Y"),
                     sellers))
        d += datetime.timedelta(days=1)
    return days

def build(db):
    banner("BUILD - %d records, tags TOPSEL / WORKED / INCOME" % N)
    clean(BASE)

    ok = fox.create(db, DBF, b"Date D, Name C(20), Income N(9,2), Notes M")
    print("create ->", ok)
    if ok == 0:
        sys.exit("create failed")

    # all tags exist before the insert loop, so every insert updates them
    # args: tag, expression, FOR, unique, descending
    print("TOPSEL ->", fox.indexon(db, b"TOPSEL",
                                  b"DTOS(Date)+STR(Income,9,2)", None, 0, 1))
    print("WORKED ->", fox.indexon(db, b"WORKED",
                                  b"Name+DTOS(Date)", None, 0, 0))
    print("INCOME ->", fox.indexon(db, b"INCOME", b"Income", None, 0, 0))

    idate = fox.fieldindex(db, b"Date")
    iname = fox.fieldindex(db, b"Name")
    iincome = fox.fieldindex(db, b"Income")
    inotes = fox.fieldindex(db, b"Notes")

    days = make_calendar()
    ndays = len(days)
    notes = [[("%s_%s" % (t, day[1])).encode("ascii") for t in THINGS]
             for day in days]

    # what Python knows about the data, to compare with what CDX returns
    day_top = {}                  # YYYYMMDD -> highest income in cents
    lo = 10 ** 9
    hi = 0

    rnd = random.random
    t0 = time.perf_counter()
    for k in range(1, N + 1):
        n = int(rnd() * ndays)
        dtos, _, sellers = days[n]
        cents = 100 + int(rnd() * 99999900)        # 1.00 .. 999999.99

        fox.set(db, idate, dtos)
        fox.set(db, iname, sellers[int(rnd() * len(sellers))])
        fox.setdouble(db, iincome, cents / 100.0)
        fox.set(db, inotes, notes[n][int(rnd() * len(THINGS))])
        fox.insert(db)

        if cents > day_top.get(dtos, 0):
            day_top[dtos] = cents
        if cents < lo:
            lo = cents
        if cents > hi:
            hi = cents

        if k % PROGRESS == 0 or k == N:
            count = fox.recordcount(db)
            sec = time.perf_counter() - t0
            speed = k / sec if sec > 0 else 0.0
            eta = (N - k) / speed if speed else 0.0
            print("  %10d  %8.0f rec/s  elapsed %7.0fs  left %7.0fs"
                  % (k, speed, sec, eta))
            if count != k:
                sys.exit("insert failed: reccount=%d, expected %d" % (count, k))

    fox.flush(db)
    print("inserted %d records in %.1fs"
          % (fox.recordcount(db), time.perf_counter() - t0))
    return day_top, lo / 100.0, hi / 100.0


# ----------------------------------------------------------------------
# report 1: three random days (SEEK on TOPSEL)
# ----------------------------------------------------------------------

def report_random_days(db, day_top, how_many=3, rows=5):
    banner("TOPSEL - %d random days, best %d sales of each" % (how_many, rows))
    t0 = time.perf_counter()

    idate = fox.fieldindex(db, b"Date")
    iname = fox.fieldindex(db, b"Name")
    iincome = fox.fieldindex(db, b"Income")
    inotes = fox.fieldindex(db, b"Notes")

    fox.setordertag(db, b"TOPSEL")
    picked = random.sample(sorted(day_top), min(how_many, len(day_top)))
    for dtos in picked:
        print("")
        print("  Day " + pretty(dtos.decode("ascii")))
        # seek() builds the key from the field values in the record buffer
        fox.set(db, idate, dtos)
        fox.setdouble(db, iincome, day_top[dtos] / 100.0)
        if fox.seek(db) == 0:
            print("    ERROR: SEEK failed for income %.2f"
                  % (day_top[dtos] / 100.0))
            continue
        shown = 0
        while fox.eof(db) == 0 and shown < rows:
            day = ymd(text(db, idate))
            if day != dtos.decode("ascii"):
                break
            print("    %s  %10s  %-20s %s" % (
                pretty(day), text(db, iincome), text(db, iname),
                text(db, inotes)))
            fox.skip(db, 1)
            shown += 1
    print("")
    print("  time: %.3fs" % (time.perf_counter() - t0))


# ----------------------------------------------------------------------
# report 2: working days (full walk on WORKED)
# ----------------------------------------------------------------------

def report_workers(db):
    banner("WORKED - working days per seller and per person")
    t0 = time.perf_counter()

    idate = fox.fieldindex(db, b"Date")
    iname = fox.fieldindex(db, b"Name")

    fox.setordertag(db, b"WORKED")
    sellers = {}                  # "Alice" or "Alice & Mike" -> set of days
    prev = ("", "")
    seen = 0
    bad_order = 0
    fox.gotop(db)
    while fox.eof(db) == 0:
        key = (text(db, iname), ymd(text(db, idate)))
        if key != prev:
            if key < prev:
                bad_order += 1
            sellers.setdefault(key[0], set()).add(key[1])
            prev = key
        seen += 1
        fox.skip(db, 1)

    print("")
    print("  %-20s %8s" % ("Seller (solo or pair)", "days"))
    for name in sorted(sellers):
        print("  %-20s %8d" % (name, len(sellers[name])))

    # a day worked in a pair counts for both, and only once per person
    solo = {}
    pair = {}
    for name, dates in sellers.items():
        if " & " in name:
            for p in name.split(" & "):
                pair.setdefault(p, set()).update(dates)
        else:
            solo.setdefault(name, set()).update(dates)

    print("")
    print("  %-10s %10s %10s %10s" % ("Person", "solo", "in pairs", "TOTAL"))
    for p in sorted(set(solo) | set(pair)):
        a = solo.get(p, set())
        b = pair.get(p, set())
        print("  %-10s %10d %10d %10d" % (p, len(a), len(b), len(a | b)))

    print("")
    print("  records walked : %d of %d" % (seen, fox.recordcount(db)))
    print("  order errors   : %d" % bad_order)
    print("  time: %.1fs" % (time.perf_counter() - t0))


# ----------------------------------------------------------------------
# report 3: min / max (INCOME tag)
# ----------------------------------------------------------------------

def report_minmax(db, lo=None, hi=None):
    banner("INCOME - min and max")
    t0 = time.perf_counter()

    iincome = fox.fieldindex(db, b"Income")
    fox.setordertag(db, b"INCOME")

    for label, move, expected in (("min", fox.gotop, lo),
                                  ("max", fox.gobottom, hi)):
        move(db)
        val = text(db, iincome)
        line = "  %s income : %10s  (rec %d)" % (label, val, fox.recno(db))
        if expected is not None:
            good = val != "" and abs(float(val) - expected) < 0.005
            line += "  OK" if good else "  ERROR, expected %.2f" % expected
        print(line)
    print("  time: %.3fs" % (time.perf_counter() - t0))


# ----------------------------------------------------------------------
# main
# ----------------------------------------------------------------------

random.seed(SEED)

db = fox.new()
day_top, lo, hi = build(db)

report_random_days(db, day_top)
report_workers(db)
report_minmax(db, lo, hi)

# ----------------------------------------------------------------------
# LATER: delete a bunch of records, PACK, REINDEX, look again.
# Uncomment this whole block (remove the leading "# ").
# ----------------------------------------------------------------------
banner("DELETE / PACK / REINDEX")
fox.setorderoff(db)
fox.gotop(db)
deleted = 0
while fox.eof(db) == 0:
    if fox.recno(db) % 7 == 0:              # every 7th record
        fox.delete(db)
        deleted += 1
    fox.skip(db, 1)
print("deleted  ->", deleted)

t0 = time.perf_counter()
print("PACK     ->", fox.pack(db))
print("  time: %.1fs" % (time.perf_counter() - t0))
t0 = time.perf_counter()
print("REINDEX  ->", fox.reindex(db))
print("  time: %.1fs" % (time.perf_counter() - t0))
print("reccount ->", fox.recordcount(db), "expected", N - deleted)

# the top sale of a day may be gone now, so collect the tops again
idate = fox.fieldindex(db, b"Date")
iincome = fox.fieldindex(db, b"Income")
day_top = {}
fox.setorderoff(db)
fox.gotop(db)
while fox.eof(db) == 0:
    dtos = ymd(text(db, idate)).encode("ascii")
    cents = int(round(float(text(db, iincome)) * 100))
    if cents > day_top.get(dtos, 0):
        day_top[dtos] = cents
    fox.skip(db, 1)

report_random_days(db, day_top)
report_workers(db)
report_minmax(db)

fox.close(db)
fox.free(db)
print("")
print("Done. STRESS.DBF / FPT / CDX are left on disk for inspection.")
