# foxdbf_samples.py - samples for the simple foxdbf binding
#
# Run:
#   python foxdbf_samples.py
#
# Needs foxdbf.dll and foxdbf.py in the same folder or path.

from foxdbf import fox
import os

def banner(title):
    print("")
    print("=" * 70)
    print("  " + title)
    print("=" * 70)

def clean(name):
    base = name
    if base.lower().endswith(".dbf"):
        base = base[:-4]
    exts = [".DBF", ".dbf", ".FPT", ".fpt", ".CDX", ".cdx", ".IDX", ".idx"]
    for ext in exts:
        p = base + ext
        if os.path.isfile(p):
            os.remove(p)
            print("  removed " + p)

def showstatus(db):
    print("--- status ---")
    print("  used       : " + str(fox.used(db) != 0))
    print("  readonly   : " + str(fox.readonly(db) != 0))
    print("  alias      : " + repr(fox.getalias(db)))
    print("  order      : " + repr(fox.getorder(db)))
    print("  reccount   : " + str(fox.recordcount(db)))
    print("  recno      : " + str(fox.recno(db)))
    print("  bof        : " + str(fox.bof(db) != 0))
    print("  eof        : " + str(fox.eof(db) != 0))
    print("  deleted    : " + str(fox.deleted(db) != 0))
    print("  fieldcount : " + str(fox.fieldcount(db)))

def listrecords(db, title=""):
    order = fox.getorder(db)
    if order == b"":
        order = b"none"
    print("")
    print(title + "  (order = " + order.decode("latin-1", errors="replace") + ")")
    fox.gotop(db)
    count = 0
    while fox.eof(db) == 0:
        mark = " "
        if fox.deleted(db) != 0:
            mark = "*"
        recno = fox.recno(db)
        parts = []
        fc = fox.fieldcount(db)
        for i in range(fc):
            name, typ, size, dec = fox.getfieldname(db, i)
            val = fox.getstr(db, i)
            if name is None:
                name = b"?"
            if val is None:
                val = b""
            parts.append(name.decode("latin-1", errors="replace") + "=" +
                         val.decode("latin-1", errors="replace"))
        print("  %s rec %4d  {%s}" % (mark, recno, ", ".join(parts)))
        fox.skip(db, 1)
        count += 1
        if count >= 50:
            print("  ... (truncated)")
            break
    print("  (%d rows shown, reccount=%d)" % (count, fox.recordcount(db)))

# ======================================================================
# 1. SAMPLE1 - rich field types
# ======================================================================

banner("SAMPLE1 - rich field-type table")

clean("SAMPLE1.DBF")

db = fox.new()

structure = b"Npk N(10), Name C(20), Rating F(5,2), Birth D, Notes M, ieee B(8,4), Id I, Salary Y"
print("create ->", fox.create(db, b"SAMPLE1.DBF", structure))

print("")
print("Fields:")
fc = fox.fieldcount(db)
for i in range(fc):
    name, typ, size, dec = fox.getfieldname(db, i)
    print("  %s %s(%d,%d)" % (
        name.decode("latin-1"), typ.decode("latin-1"), size, dec))

print("")
print("fieldcount =", fox.fieldcount(db))
print("recordcount =", fox.recordcount(db))

fox.set(db, fox.fieldindex(db, b"Npk"), b"1")
fox.set(db, fox.fieldindex(db, b"Name"), b"Mickey")
fox.set(db, fox.fieldindex(db, b"Rating"), b"3.15")
fox.set(db, fox.fieldindex(db, b"Birth"), b"20050328")
fox.set(db, fox.fieldindex(db, b"Notes"), b"Some notes about.")
fox.setdouble(db, fox.fieldindex(db, b"ieee"), -9.1678)
fox.setlong(db, fox.fieldindex(db, b"Id"), -2999999)
fox.setdouble(db, fox.fieldindex(db, b"Salary"), 3000.25)

print("insert ->", fox.insert(db))
print("")
showstatus(db)
print("Current record:")
for i in range(fox.fieldcount(db)):
    name, typ, size, dec = fox.getfieldname(db, i)
    val = fox.getstr(db, i)
    print("  %s = %s" % (name.decode("latin-1"),
                         val.decode("latin-1", errors="replace") if val else ""))

fox.close(db)
fox.free(db)
print("closed.")

# ======================================================================
# 2. SAMPLE2 - DOS FoxPro 2.x format
# ======================================================================

banner("SAMPLE2 - DOS FoxPro 2.6 format")

clean("SAMPLE2.DBF")

db = fox.new()
fox.setdosfox(db, 1)

print("create (DOS) ->", fox.create(db, b"SAMPLE2.DBF",
    b"Npk N(10), Name C(20), Rating F(5,2), Birth D, Notes M"))

fox.set(db, fox.fieldindex(db, b"Npk"), b"1")
fox.set(db, fox.fieldindex(db, b"Name"), b"Billy")
fox.set(db, fox.fieldindex(db, b"Rating"), b"8.15")
fox.set(db, fox.fieldindex(db, b"Birth"), b"20150101")
fox.set(db, fox.fieldindex(db, b"Notes"), b"This is for DOS FOXPRO 2.6x")
fox.insert(db)

print("Record:")
for i in range(fox.fieldcount(db)):
    name, typ, size, dec = fox.getfieldname(db, i)
    val = fox.getstr(db, i)
    print("  %s = %s" % (name.decode("latin-1"),
                         val.decode("latin-1", errors="replace") if val else ""))
showstatus(db)

fox.close(db)
fox.free(db)
print("closed.")

# ======================================================================
# 3. I.DBF + IDX - index, seek, replace, scan
# ======================================================================

banner("I.DBF + I.IDX - INDEX ON / SEEK / REPLACE loop")

clean("I.DBF")
clean("I.IDX")

db = fox.new()

fox.create(db, b"I.DBF", b"Numb N(10)")
fox.createidx(db, b"I.IDX", b"Numb")

for k in range(100):
    fox.setlong(db, fox.fieldindex(db, b"Numb"), k)
    fox.insert(db)
print("Inserted %d records" % fox.recordcount(db))

for k in range(99, -1, -1):
    fox.setlong(db, fox.fieldindex(db, b"Numb"), k)
    if fox.seek(db) != 0:
        fox.setlong(db, fox.fieldindex(db, b"Numb"), 5000 - k)
        fox.replace(db)
    else:
        print("  ERROR: key %d not found" % k)

print("")
print("Verifying new keys 4901 .. 5000:")
for k in range(4901, 5001):
    fox.setlong(db, fox.fieldindex(db, b"Numb"), k)
    if fox.seek(db) != 0:
        print("  Seek %d -> record %d" % (k, fox.recno(db)))
    else:
        print("  ERROR: %d not found" % k)

fox.close(db)
fox.free(db)

db = fox.new()
fox.setreadonly(db, 1)
fox.use(db, b"I.DBF")
fox.setorderidx(db, b"I.IDX")

print("")
print("Sequential scan in index order:")
fox.gotop(db)
while fox.eof(db) == 0:
    val = fox.getstr(db, 0)
    print("  Numb = %s, record %d" % (
        val.decode("latin-1") if val else "", fox.recno(db)))
    fox.skip(db, 1)

fox.close(db)
fox.free(db)
print("done.")

# ======================================================================
# 4. SAMPLE3 - DateTime, Logical, replacefield, delete
# ======================================================================

banner("SAMPLE3 - DateTime (T), Logical (L), replacefield, delete")

clean("SAMPLE3.DBF")

db = fox.new()
fox.create(db, b"SAMPLE3.DBF", b"Name C(10), Born T, Active L")

nameidx = fox.fieldindex(db, b"Name")
bornidx = fox.fieldindex(db, b"Born")
okidx = fox.fieldindex(db, b"Active")
print("field indexes -> Name=%d, Born=%d, Active=%d" % (nameidx, bornidx, okidx))

fox.appendblank(db)
fox.set(db, nameidx, b"Donald")
fox.set(db, bornidx, b"09.06.1934 12:30:00")
fox.setbool(db, okidx, 1)
fox.replace(db)

fox.appendblank(db)
fox.set(db, nameidx, b"Goofy")
fox.replacefield(db, nameidx)
fox.delete(db)

print("")
print("All records (including deleted):")
fox.gotop(db)
while fox.eof(db) == 0:
    flag = " "
    if fox.deleted(db) != 0:
        flag = "*"
    active = " .F."
    if fox.getbool(db, okidx) != 0:
        active = " .T."
    name = fox.getstr(db, nameidx) or b""
    born = fox.getstr(db, bornidx) or b""
    print("  %s [%s] [%s]%s" % (
        flag,
        name.decode("latin-1", errors="replace"),
        born.decode("latin-1", errors="replace"),
        active))
    fox.skip(db, 1)

fox.close(db)
fox.free(db)
print("done.")

# ======================================================================
# 5. SAMPLE4 - structural CDX, SEEK, PACK, REINDEX
# ======================================================================

banner("SAMPLE4 - structural CDX tags, SEEK, REPLACE, DELETE, PACK, REINDEX")

clean("SAMPLE4.DBF")

db = fox.new()
fox.create(db, b"SAMPLE4.DBF", b"Name C(12), Age N(3), Notes M")

def addperson(name, age, notes):
    fox.set(db, fox.fieldindex(db, b"Name"), name)
    fox.setlong(db, fox.fieldindex(db, b"Age"), age)
    fox.set(db, fox.fieldindex(db, b"Notes"), notes)
    fox.insert(db)

addperson(b"Mickey", 95, b"mouse")
addperson(b"donald", 90, b"duck")

fox.indexon(db, b"NAME", b"UPPER(Name)", None, 0, 0)
fox.indexon(db, b"AGE", b"Age", None, 0, 1)
fox.indexon(db, b"ADULT", b"Name", b"Age >= 18", 0, 0)

addperson(b"Huey", 8, b"nephew")
addperson(b"Goofy", 93, b"friend")

print("")
print("--- ordered by NAME ---")
fox.setordertag(db, b"NAME")
listrecords(db)

print("")
print("--- ordered by AGE DESC ---")
fox.setordertag(db, b"AGE")
listrecords(db)

fox.setordertag(db, b"NAME")
fox.set(db, fox.fieldindex(db, b"Name"), b"Goofy")
if fox.seek(db) != 0:
    print("")
    print("SEEK Goofy -> record %d" % fox.recno(db))
    fox.set(db, fox.fieldindex(db, b"Name"), b"Pluto")
    fox.replace(db)
else:
    print("SEEK Goofy failed")

fox.set(db, fox.fieldindex(db, b"Name"), b"donald")
if fox.seek(db) != 0:
    fox.delete(db)
    print("deleted donald")

print("")
print("--- after REPLACE + DELETE ---")
listrecords(db)

print("")
print("PACK ->", fox.pack(db))
listrecords(db, "after PACK")

print("")
print("REINDEX ->", fox.reindex(db))
fox.setordertag(db, b"ADULT")
listrecords(db, "after REINDEX, FOR Age >= 18")

fox.close(db)
fox.free(db)
print("done.")

# ======================================================================
# 6. ERASE
# ======================================================================

banner("ERASE - remove table and companions")

clean("SAMPLE5.DBF")

db = fox.new()
if fox.create(db, b"SAMPLE5.DBF", b"Name C(5), Notes M") != 0:
    fox.indexon(db, b"NAME", b"Name", None, 0, 0)
    fox.createidx(db, b"SAMPLE5.IDX", b"Name")
    print("files created")
    print("ERASE SAMPLE5 ->", fox.erase(db, b"SAMPLE5.DBF"))
else:
    print("create failed")

fox.close(db)
fox.free(db)

# ======================================================================
# 7. Navigation, BOF/EOF, deleted, status
# ======================================================================

banner("Navigation primitives and status")

clean("NAV.DBF")
db = fox.new()
fox.create(db, b"NAV.DBF", b"Id N(4), Label C(10)")

for i in range(1, 6):
    fox.setlong(db, fox.fieldindex(db, b"Id"), i)
    fox.set(db, fox.fieldindex(db, b"Label"), ("row%d" % i).encode("ascii"))
    fox.insert(db)

print("Initial reccount =", fox.recordcount(db))

fox.gotop(db)
print("gotop   -> recno=%d, bof=%s, eof=%s" % (
    fox.recno(db), fox.bof(db) != 0, fox.eof(db) != 0))

fox.gobottom(db)
print("gobottom -> recno=%d, bof=%s, eof=%s" % (
    fox.recno(db), fox.bof(db) != 0, fox.eof(db) != 0))

fox.skip(db, 1)
print("skip(+1) -> recno=%d, bof=%s, eof=%s" % (
    fox.recno(db), fox.bof(db) != 0, fox.eof(db) != 0))

fox.go(db, 3)
label = fox.getstr(db, fox.fieldindex(db, b"Label")) or b""
print("go(3)    -> recno=%d, Label=%s" % (
    fox.recno(db), label.decode("latin-1")))

fox.skip(db, -10)
print("skip(-10)-> recno=%d, bof=%s, eof=%s" % (
    fox.recno(db), fox.bof(db) != 0, fox.eof(db) != 0))

fox.go(db, 2)
fox.delete(db)
print("deleted record 2 -> deleted=" + str(fox.deleted(db) != 0))
fox.recall(db)
print("after recall     -> deleted=" + str(fox.deleted(db) != 0))

showstatus(db)
fox.close(db)
fox.free(db)

# ======================================================================
# 8. setorderoff, flush, language driver, letterpair
# ======================================================================

banner("Miscellaneous controls")

clean("MISC.DBF")
db = fox.new()

fox.setlanguagedriver(db, 3)
fox.letterpair(db, ord("a"), ord("A"))

fox.create(db, b"MISC.DBF", b"Code C(1), Name C(20)")
fox.set(db, fox.fieldindex(db, b"Code"), b"A")
fox.set(db, fox.fieldindex(db, b"Name"), b"Alpha")
fox.insert(db)
fox.set(db, fox.fieldindex(db, b"Code"), b"B")
fox.set(db, fox.fieldindex(db, b"Name"), b"Beta")
fox.insert(db)

fox.indexon(db, b"CODE", b"Code", None, 0, 0)
fox.setordertag(db, b"CODE")
print("with order CODE:")
listrecords(db)

fox.setorderoff(db)
print("")
print("after setorderoff (natural order):")
listrecords(db)

fox.flush(db)
print("flush called")
showstatus(db)

fox.close(db)
fox.free(db)

# ======================================================================
# 9. Binary helpers
# ======================================================================

banner("Binary file helpers")

db = fox.new()

data = b"\x00\x01\x02FoxPro binary test\xff\xfe"
print("writebinary ->", fox.writebinary(db, b"testbin.dat", data, len(data)))

readback = fox.readbinfile(b"testbin.dat")
if readback is not None:
    print("readbinary  -> (%d bytes)" % len(readback))
    print("round-trip OK:", readback == data)
else:
    print("readbinary failed")

if os.path.isfile("testbin.dat"):
    os.remove("testbin.dat")
fox.free(db)

# ======================================================================
# 10. Re-open SAMPLE1 / SAMPLE2
# ======================================================================

banner("Re-open SAMPLE1 / SAMPLE2 and list contents")

def listtable(path):
    d = fox.new()
    if fox.use(d, path) == 0:
        print("  cannot open " + path.decode("latin-1"))
        fox.free(d)
        return
    print("")
    print("%s, %d record(s)" % (
        fox.getalias(d).decode("latin-1", errors="replace"),
        fox.recordcount(d)))
    names = []
    for i in range(fox.fieldcount(d)):
        name, typ, size, dec = fox.getfieldname(d, i)
        if name:
            names.append(name.decode("latin-1"))
    print("Fields: " + ", ".join(names))
    fox.gotop(d)
    while fox.eof(d) == 0:
        parts = []
        for i in range(fox.fieldcount(d)):
            name, typ, size, dec = fox.getfieldname(d, i)
            val = fox.getstr(d, i) or b""
            parts.append((name or b"?").decode("latin-1") + "=" +
                         val.decode("latin-1", errors="replace"))
        print("  {" + ", ".join(parts) + "}")
        fox.skip(d, 1)
    fox.close(d)
    fox.free(d)

listtable(b"SAMPLE1.DBF")

db = fox.new()
fox.setdosfox(db, 1)
listtable(b"SAMPLE2.DBF")
fox.free(db)

# ======================================================================
# 11. Clean-up
# ======================================================================

banner("Clean-up generated files")

bases = ["SAMPLE1", "SAMPLE2", "SAMPLE3", "SAMPLE4", "SAMPLE5", "I", "NAV", "MISC"]
for base in bases:
    clean(base + ".DBF")

print("")
print("All tests finished.")
print("""
Notes from the C library:
- Single-user, no locking.
- MACHINE collation.
- No NULL index keys.
- ASCII-only case maps unless you add pairs with letterpair().
- Deleted records are NOT skipped by skip() / gotop() etc.
- At EOF recno == reccount + 1; at BOF recno == 0.
""")
