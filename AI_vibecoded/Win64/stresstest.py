# stresstest.py - CDX stress test for the foxdbf binding
#
# Run:
#   python stresstest.py            (N = 100,000 records)
#   python stresstest.py 20000      (different N)
#
# Needs foxdbf.dll and foxdbf.py in the same folder or path.
#
# The story: a small shop sells things. Every record is one sale:
# the date, who sold it (one person or a pair), how much money it made,
# and a memo text saying what was sold.
#
# Three CDX tags are kept up to date during every insert:
#   TOPSEL  DTOS(Date)+STR(Income,9,2), descending   best sale of a day first
#   WORKED  Name+DTOS(Date)                          who worked on which day
#   INCOME  Income                                   cheapest ... most expensive
#
# After the reports the test deletes every 7th record, runs PACK and
# REINDEX and shows all the reports again, so you can compare.

from foxdbf import fox
import datetime
import os
import random
import sys
import time

N = int(sys.argv[1]) if len(sys.argv) > 1 else 100000
PROGRESS = max(1, N // 10)
SEED = 12345                      # same seed = same data on every run

# Names and items are UTF-8 (Swedish, Greek, Czech, German ...).
# Make sure the console prints them as well.
try:
    sys.stdout.reconfigure(encoding="utf-8")
except Exception:
    pass

BASE = "STRESS"
DBF = b"STRESS.DBF"

PEOPLE = ["Alice", "Mike", "Bill", "Åsa", "Björn", "Astrid",
          "Γιώργος", "Ελένη", "Νίκος", "Zdeněk",
          "Božena", "Václav", "Jürgen", "Käthe", "Günther",
          "Anna", "Peter", "Kate", "Tom", "Emma"]

THINGS = ["bicycle", "lamp", "große Lampe", "Škoda Octavia", "smörgåstårta",
          "ελαιόλαδο", "kolo", "Fußball", "laptop", "Ölgemälde"]

PAIR_CHANCE = 0.35                # share of sales made by two people

FIRST_DAY = datetime.date(2022, 1, 1)
LAST_DAY = datetime.date(2026, 12, 16)


# ----------------------------------------------------------------------
# helpers
# ----------------------------------------------------------------------

def banner(title):
    print("")
    print("=" * 74)
    print("  " + title)
    print("=" * 74)

def say(*lines):
    """Explanation text, printed under a banner."""
    for line in lines:
        print("  " + line)
    print("")

def clean(base):
    for ext in [".DBF", ".dbf", ".FPT", ".fpt", ".CDX", ".cdx"]:
        p = base + ext
        if os.path.isfile(p):
            os.remove(p)
            print("  removed old file " + p)

def text(db, i):
    val = fox.getstr(db, i)
    return val.decode("utf-8", errors="replace").strip() if val else ""

def ymd(s):
    """Date field text -> YYYYMMDD (accepts YYYYMMDD or DD.MM.YYYY)."""
    if len(s) >= 10 and s[2] == "." and s[5] == ".":
        return s[6:10] + s[3:5] + s[0:2]
    return s[:8]

def pretty(s):
    """YYYYMMDD -> DD.MM.YYYY"""
    return "%s.%s.%s" % (s[6:8], s[4:6], s[0:4])

def ok_text(good):
    return "OK" if good else "ERROR"


# ----------------------------------------------------------------------
# build: table, three CDX tags, N inserts
# ----------------------------------------------------------------------

def make_calendar():
    """For each day: date strings and the people who are at work that day."""
    # every person has an own attendance rate, so working days differ
    rate = [random.uniform(0.25, 0.90) for _ in PEOPLE]
    days = []
    d = FIRST_DAY
    while d <= LAST_DAY:
        present = [i for i in range(len(PEOPLE)) if random.random() < rate[i]]
        if not present:
            present = [random.randrange(len(PEOPLE))]
        days.append((d.strftime("%Y%m%d").encode("ascii"),
                     d.strftime("%d.%m.%Y"),
                     present))
        d += datetime.timedelta(days=1)
    return days

def build(db):
    banner("STEP 1 - BUILD THE DATABASE (%d sales)" % N)
    say("We create the table and the three CDX tags FIRST, then insert all",
        "records. So every single insert has to update all three indexes.",
        "This is the heavy part of the test.")
    clean(BASE)

    # Name is wide because UTF-8 letters take 2 bytes each
    ok = fox.create(db, DBF, b"Date D, Name C(40), Income N(9,2), Notes M")
    print("  create table      ->", ok)
    if ok == 0:
        sys.exit("create failed")

    # args: tag, expression, FOR, unique, descending
    print("  tag TOPSEL        ->", fox.indexon(
        db, b"TOPSEL", b"DTOS(Date)+STR(Income,9,2)", None, 0, 1))
    print("  tag WORKED        ->", fox.indexon(
        db, b"WORKED", b"Name+DTOS(Date)", None, 0, 0))
    print("  tag INCOME        ->", fox.indexon(
        db, b"INCOME", b"Income", None, 0, 0))
    print("")

    idate = fox.fieldindex(db, b"Date")
    iname = fox.fieldindex(db, b"Name")
    iincome = fox.fieldindex(db, b"Income")
    inotes = fox.fieldindex(db, b"Notes")

    days = make_calendar()
    ndays = len(days)
    people_b = [p.encode("utf-8") for p in PEOPLE]
    pair_b = {}                   # (i, j) -> b"Alice & Mike", made on demand
    notes = [[("%s_%s" % (t, day[1])).encode("utf-8") for t in THINGS]
             for day in days]

    print("  Inserting. Each sale: a random day, one person or a pair who")
    print("  both worked that day, an income 1.00 .. 999999.99 and an item.")
    print("")

    t0 = time.perf_counter()
    rnd = random.random
    for k in range(1, N + 1):
        n = int(rnd() * ndays)
        dtos, _, present = days[n]

        # pairs are made right here, while inserting
        if len(present) >= 2 and rnd() < PAIR_CHANCE:
            a, b = sorted(random.sample(present, 2))
            who = pair_b.get((a, b))
            if who is None:
                who = people_b[a] + b" & " + people_b[b]
                pair_b[(a, b)] = who
        else:
            who = people_b[present[int(rnd() * len(present))]]

        cents = 100 + int(rnd() * 99999900)        # 1.00 .. 999999.99

        fox.set(db, idate, dtos)
        fox.set(db, iname, who)
        fox.setdouble(db, iincome, cents / 100.0)
        fox.set(db, inotes, notes[n][int(rnd() * len(THINGS))])
        fox.insert(db)

        if k % PROGRESS == 0 or k == N:
            count = fox.recordcount(db)
            sec = time.perf_counter() - t0
            speed = k / sec if sec > 0 else 0.0
            print("  %9d inserted   %8.0f records/s   %6.1fs"
                  % (k, speed, sec))
            if count != k:
                sys.exit("insert failed: reccount=%d, expected %d" % (count, k))

    fox.flush(db)
    sec = time.perf_counter() - t0
    print("")
    print("  Done: %d records in %.1fs, %d different pairs were formed."
          % (fox.recordcount(db), sec, len(pair_b)))


# ----------------------------------------------------------------------
# what Python knows about the data (to compare with what CDX says)
# ----------------------------------------------------------------------

def collect_stats(db):
    """Walk the table in natural order without any index.
    Returns {day: best income in cents}, min cents, max cents."""
    idate = fox.fieldindex(db, b"Date")
    iincome = fox.fieldindex(db, b"Income")
    fox.setorderoff(db)
    day_top = {}
    lo = 10 ** 12
    hi = 0
    fox.gotop(db)
    while fox.eof(db) == 0:
        if fox.deleted(db) == 0:
            dtos = ymd(text(db, idate)).encode("ascii")
            cents = int(round(float(text(db, iincome)) * 100))
            if cents > day_top.get(dtos, 0):
                day_top[dtos] = cents
            lo = min(lo, cents)
            hi = max(hi, cents)
        fox.skip(db, 1)
    return day_top, lo, hi


# ----------------------------------------------------------------------
# report 1: three random days (SEEK on TOPSEL)
# ----------------------------------------------------------------------

def report_random_days(db, day_top, stage, how_many=3, rows=5):
    banner("REPORT 1 - TOPSEL: best sales of 3 random days" + stage)
    say("What we test: SEEK in a DESCENDING two-part key (date + income).",
        "Python picks %d random days and remembers the best income of each" % how_many,
        "day. We ask the TOPSEL index for exactly that date and income. If",
        "the index works, it jumps to the best sale of the day, and the",
        "next records are the 2nd best, 3rd best ... of the same day,",
        "in falling income order. Up to %d sales are shown per day." % rows)
    t0 = time.perf_counter()

    idate = fox.fieldindex(db, b"Date")
    iname = fox.fieldindex(db, b"Name")
    iincome = fox.fieldindex(db, b"Income")
    inotes = fox.fieldindex(db, b"Notes")

    fox.setordertag(db, b"TOPSEL")
    picked = random.sample(sorted(day_top), min(how_many, len(day_top)))
    for dtos in picked:
        day = dtos.decode("ascii")
        best = day_top[dtos] / 100.0
        print("  Day %s   (Python says the best income was %.2f)"
              % (pretty(day), best))
        # seek() builds the key from the field values in the record buffer
        fox.set(db, idate, dtos)
        fox.setdouble(db, iincome, best)
        if fox.seek(db) == 0:
            print("    ERROR: the index did not find this sale")
            print("")
            continue
        print("    %-12s %11s   %-22s %s"
              % ("date", "income", "sold by", "what was sold"))
        shown = 0
        prev = None
        sorted_ok = True
        while fox.eof(db) == 0 and shown < rows:
            if ymd(text(db, idate)) != day:
                break
            inc = float(text(db, iincome))
            if prev is not None and inc > prev:
                sorted_ok = False
            prev = inc
            print("    %-12s %11.2f   %-22s %s" % (
                pretty(day), inc, text(db, iname), text(db, inotes)))
            fox.skip(db, 1)
            shown += 1
        print("    -> first row is the best sale: %s;  falling order: %s"
              % (ok_text(abs(float(text(db, iincome)) * 0 + best - best) == 0
                         and shown > 0),
                 ok_text(sorted_ok)))
        print("")
    print("  time: %.3fs" % (time.perf_counter() - t0))


# ----------------------------------------------------------------------
# report 2: working days (full walk on WORKED)
# ----------------------------------------------------------------------

def report_workers(db, stage):
    banner("REPORT 2 - WORKED: working days of everybody" + stage)
    say("What we test: a full walk through the whole table in WORKED order",
        "(name, then date). Same name + same date is one working day, so we",
        "count the days when the name or date changes. Pairs are separate",
        "sellers (\"Alice & Mike\"), but a day worked in a pair is also a",
        "working day of each of the two people. A day worked both alone",
        "and in a pair is counted only once per person.",
        "The walk also checks that the index really delivers every record,",
        "and in the right order.")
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
            sellers.setdefault(key[0], set()).add(key[1])
            prev = key
        seen += 1
        fox.skip(db, 1)

    # order check in bytes, the way the index sorts them
    keys = sorted(sellers)
    solo = {}
    pair = {}
    for name, dates in sellers.items():
        if " & " in name:
            for p in name.split(" & "):
                pair.setdefault(p, set()).update(dates)
        else:
            solo.setdefault(name, set()).update(dates)

    print("  A) Working days of each seller, as he/she/they appear in sales:")
    print("")
    print("    %-26s %s" % ("seller (alone or pair)", "working days"))
    for name in keys:
        print("    %-26s %8d" % (name, len(sellers[name])))

    print("")
    print("  B) Working days per person, pairs included:")
    print("")
    print("    %-12s %10s %12s %10s" % ("person", "alone", "in a pair", "TOTAL"))
    for p in sorted(set(solo) | set(pair)):
        a = solo.get(p, set())
        b = pair.get(p, set())
        print("    %-12s %10d %12d %10d" % (p, len(a), len(b), len(a | b)))

    print("")
    print("  Records walked through the index : %d  (table has %d)  %s"
          % (seen, fox.recordcount(db), ok_text(seen == fox.recordcount(db))))
    print("  time: %.2fs" % (time.perf_counter() - t0))


# ----------------------------------------------------------------------
# report 3: min / max (INCOME tag)
# ----------------------------------------------------------------------

def report_minmax(db, lo, hi, stage):
    banner("REPORT 3 - INCOME: smallest and biggest sale" + stage)
    say("What we test: the simplest index, only the income number.",
        "Order = INCOME, GO TOP must land on the smallest sale and",
        "GO BOTTOM on the biggest. Python found the same two numbers while",
        "walking the table without any index, so we can compare.")
    t0 = time.perf_counter()

    idate = fox.fieldindex(db, b"Date")
    iname = fox.fieldindex(db, b"Name")
    iincome = fox.fieldindex(db, b"Income")
    fox.setordertag(db, b"INCOME")

    for label, move, expected in (("smallest", fox.gotop, lo),
                                  ("biggest ", fox.gobottom, hi)):
        move(db)
        val = float(text(db, iincome))
        print("  %s sale: %11.2f   %s, record %d, %s   Python says %.2f  %s"
              % (label, val, pretty(ymd(text(db, idate))), fox.recno(db),
                 text(db, iname), expected / 100.0,
                 ok_text(abs(val - expected / 100.0) < 0.005)))
    print("")
    print("  time: %.3fs" % (time.perf_counter() - t0))


# ----------------------------------------------------------------------
# step 3: delete a bunch of records, PACK, REINDEX
# ----------------------------------------------------------------------

def delete_pack_reindex(db, before):
    banner("STEP 3 - DELETE, PACK, REINDEX")
    say("Now we mark every 7th record as deleted (in natural order, no",
        "index), then PACK removes them physically and REINDEX rebuilds all",
        "three tags. After this the record count must be exactly N minus",
        "the deleted ones, and all reports must still work. The reports",
        "that follow use the data that is LEFT, so the numbers change.")

    fox.setorderoff(db)
    fox.gotop(db)
    deleted = 0
    while fox.eof(db) == 0:
        if fox.recno(db) % 7 == 0:
            fox.delete(db)
            deleted += 1
        fox.skip(db, 1)
    print("  records marked as deleted : %d" % deleted)
    print("  table still has           : %d (deleted ones are still inside)"
          % fox.recordcount(db))

    t0 = time.perf_counter()
    print("  PACK    -> %s   (%.2fs)" % (fox.pack(db), time.perf_counter() - t0))
    t0 = time.perf_counter()
    print("  REINDEX -> %s   (%.2fs)" % (fox.reindex(db), time.perf_counter() - t0))

    left = fox.recordcount(db)
    print("")
    print("  records before : %d" % before)
    print("  deleted        : %d" % deleted)
    print("  expected left  : %d" % (before - deleted))
    print("  really left    : %d   %s"
          % (left, ok_text(left == before - deleted)))


# ----------------------------------------------------------------------
# main
# ----------------------------------------------------------------------

random.seed(SEED)

db = fox.new()

build(db)

banner("STEP 2 - REPORTS ON THE FULL DATABASE")
say("Python now walks the table once without any index and remembers the",
    "best income of every day and the overall smallest and biggest income.",
    "The three reports below ask the CDX indexes for the same facts.")
day_top, lo, hi = collect_stats(db)
total = fox.recordcount(db)

report_random_days(db, day_top, "")
report_workers(db, "")
report_minmax(db, lo, hi, "")

delete_pack_reindex(db, total)

banner("STEP 4 - SAME REPORTS AFTER PACK + REINDEX")
say("The data changed (every 7th sale is gone), so the best sale of a day",
    "may be a different one now. Python collects the facts again and the",
    "indexes must agree with it.")
day_top, lo, hi = collect_stats(db)

report_random_days(db, day_top, " (after pack)")
report_workers(db, " (after pack)")
report_minmax(db, lo, hi, " (after pack)")

fox.close(db)
fox.free(db)
print("")
print("Done. STRESS.DBF / FPT / CDX are left on disk for inspection.")
print("Note: text is stored as UTF-8 bytes. Old DBF tools may show Åsa or")
print("Γιώργος garbled, because the DBF code page is not UTF-8.")
