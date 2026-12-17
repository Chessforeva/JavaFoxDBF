--[[
  foxdbf_samples.lua - samples for the simple foxdbf binding

  Run:
    luajit foxdbf_samples.lua

  Needs foxdbf.dll and foxdbf.lua in the same folder or path.
]]

require("foxdbf")

local function banner(title)
  print("")
  print("======================================================================")
  print("  " .. title)
  print("======================================================================")
end

local function clean(name)
  local base = string.gsub(name, "%.[Dd][Bb][Ff]$", "")
  local exts = { ".DBF", ".dbf", ".FPT", ".fpt", ".CDX", ".cdx", ".IDX", ".idx" }
  for i = 1, #exts do
    local p = base .. exts[i]
    local f = io.open(p, "rb")
    if f then
      f:close()
      os.remove(p)
      print("  removed " .. p)
    end
  end
end

local function showstatus(db)
  print("--- status ---")
  print("  used       : " .. tostring(fox.used(db) ~= 0))
  print("  readonly   : " .. tostring(fox.readonly(db) ~= 0))
  print("  alias      : " .. fox.getalias(db))
  print("  order      : " .. fox.getorder(db))
  print("  reccount   : " .. tonumber(fox.recordcount(db)))
  print("  recno      : " .. tonumber(fox.recno(db)))
  print("  bof        : " .. tostring(fox.bof(db) ~= 0))
  print("  eof        : " .. tostring(fox.eof(db) ~= 0))
  print("  deleted    : " .. tostring(fox.deleted(db) ~= 0))
  print("  fieldcount : " .. fox.fieldcount(db))
end

local function listrecords(db, title)
  title = title or ""
  local order = fox.getorder(db)
  if order == "" then order = "none" end
  print("")
  print(title .. "  (order = " .. order .. ")")
  fox.gotop(db)
  local count = 0
  while fox.eof(db) == 0 do
    local mark = " "
    if fox.deleted(db) ~= 0 then mark = "*" end
    local recno = tonumber(fox.recno(db))
    local parts = {}
    local fc = fox.fieldcount(db)
    for i = 0, fc - 1 do
      local name = fox.getfieldname(db, i)
      local val = fox.getstr(db, i)
      parts[#parts + 1] = name .. "=" .. tostring(val)
    end
    print(string.format("  %s rec %4d  {%s}", mark, recno, table.concat(parts, ", ")))
    fox.skip(db, 1)
    count = count + 1
    if count >= 50 then
      print("  ... (truncated)")
      break
    end
  end
  print(string.format("  (%d rows shown, reccount=%d)", count, tonumber(fox.recordcount(db))))
end

-- ======================================================================
-- 1. SAMPLE1 - rich field types
-- ======================================================================

banner("SAMPLE1 - rich field-type table")

clean("SAMPLE1.DBF")

local db = fox.new()

local structure = "Npk N(10), Name C(20), Rating F(5,2), Birth D, Notes M, ieee B(8,4), Id I, Salary Y"
print("create ->", fox.create(db, "SAMPLE1.DBF", structure))

print("")
print("Fields:")
local fc = fox.fieldcount(db)
for i = 0, fc - 1 do
  local name, typ, size, dec = fox.getfieldname(db, i)
  print(string.format("  %s %s(%d,%d)", name, typ, size, dec))
end

print("")
print("fieldcount =", fox.fieldcount(db))
print("recordcount =", tonumber(fox.recordcount(db)))

fox.set(db, fox.fieldindex(db, "Npk"), "1")
fox.set(db, fox.fieldindex(db, "Name"), "Mickey")
fox.set(db, fox.fieldindex(db, "Rating"), "3.15")
fox.set(db, fox.fieldindex(db, "Birth"), "20050328")
fox.set(db, fox.fieldindex(db, "Notes"), "Some notes about.")
fox.setdouble(db, fox.fieldindex(db, "ieee"), -9.1678)
fox.setlong(db, fox.fieldindex(db, "Id"), -2999999)
fox.setdouble(db, fox.fieldindex(db, "Salary"), 3000.25)

print("insert ->", fox.insert(db))
print("")
showstatus(db)
print("Current record:")
for i = 0, fox.fieldcount(db) - 1 do
  local name = fox.getfieldname(db, i)
  print("  " .. name .. " = " .. tostring(fox.getstr(db, i)))
end

fox.close(db)
fox.free(db)
print("closed.")

-- ======================================================================
-- 2. SAMPLE2 - DOS FoxPro 2.x format
-- ======================================================================

banner("SAMPLE2 - DOS FoxPro 2.6 format")

clean("SAMPLE2.DBF")

db = fox.new()
fox.setdosfox(db, 1)

print("create (DOS) ->", fox.create(db, "SAMPLE2.DBF",
  "Npk N(10), Name C(20), Rating F(5,2), Birth D, Notes M"))

fox.set(db, fox.fieldindex(db, "Npk"), "1")
fox.set(db, fox.fieldindex(db, "Name"), "Billy")
fox.set(db, fox.fieldindex(db, "Rating"), "8.15")
fox.set(db, fox.fieldindex(db, "Birth"), "20150101")
fox.set(db, fox.fieldindex(db, "Notes"), "This is for DOS FOXPRO 2.6x")
fox.insert(db)

print("Record:")
for i = 0, fox.fieldcount(db) - 1 do
  local name = fox.getfieldname(db, i)
  print("  " .. name .. " = " .. tostring(fox.getstr(db, i)))
end
showstatus(db)

fox.close(db)
fox.free(db)
print("closed.")

-- ======================================================================
-- 3. I.DBF + IDX - index, seek, replace, scan
-- ======================================================================

banner("I.DBF + I.IDX - INDEX ON / SEEK / REPLACE loop")

clean("I.DBF")
clean("I.IDX")

db = fox.new()

fox.create(db, "I.DBF", "Numb N(10)")
fox.createidx(db, "I.IDX", "Numb")

for k = 0, 99 do
  fox.setlong(db, fox.fieldindex(db, "Numb"), k)
  fox.insert(db)
end
print("Inserted " .. tonumber(fox.recordcount(db)) .. " records")

for k = 99, 0, -1 do
  fox.setlong(db, fox.fieldindex(db, "Numb"), k)
  if fox.seek(db) ~= 0 then
    fox.setlong(db, fox.fieldindex(db, "Numb"), 5000 - k)
    fox.replace(db)
  else
    print("  ERROR: key " .. k .. " not found")
  end
end

print("")
print("Verifying new keys 4901 .. 5000:")
for k = 4901, 5000 do
  fox.setlong(db, fox.fieldindex(db, "Numb"), k)
  if fox.seek(db) ~= 0 then
    print("  Seek " .. k .. " -> record " .. tonumber(fox.recno(db)))
  else
    print("  ERROR: " .. k .. " not found")
  end
end

fox.close(db)
fox.free(db)

db = fox.new()
fox.setreadonly(db, 1)
fox.use(db, "I.DBF")
fox.setorderidx(db, "I.IDX")

print("")
print("Sequential scan in index order:")
fox.gotop(db)
while fox.eof(db) == 0 do
  print("  Numb = " .. tostring(fox.getstr(db, 0)) .. ", record " .. tonumber(fox.recno(db)))
  fox.skip(db, 1)
end

fox.close(db)
fox.free(db)
print("done.")

-- ======================================================================
-- 4. SAMPLE3 - DateTime, Logical, replacefield, delete
-- ======================================================================

banner("SAMPLE3 - DateTime (T), Logical (L), replacefield, delete")

clean("SAMPLE3.DBF")

db = fox.new()
fox.create(db, "SAMPLE3.DBF", "Name C(10), Born T, Active L")

local nameidx = fox.fieldindex(db, "Name")
local bornidx = fox.fieldindex(db, "Born")
local okidx = fox.fieldindex(db, "Active")
print(string.format("field indexes -> Name=%d, Born=%d, Active=%d", nameidx, bornidx, okidx))

fox.appendblank(db)
fox.set(db, nameidx, "Donald")
fox.set(db, bornidx, "09.06.1934 12:30:00")
fox.setbool(db, okidx, 1)
fox.replace(db)

fox.appendblank(db)
fox.set(db, nameidx, "Goofy")
fox.replacefield(db, nameidx)
fox.delete(db)

print("")
print("All records (including deleted):")
fox.gotop(db)
while fox.eof(db) == 0 do
  local flag = " "
  if fox.deleted(db) ~= 0 then flag = "*" end
  local active = " .F."
  if fox.getbool(db, okidx) ~= 0 then active = " .T." end
  print(string.format("  %s [%s] [%s]%s",
    flag,
    tostring(fox.getstr(db, nameidx)),
    tostring(fox.getstr(db, bornidx)),
    active))
  fox.skip(db, 1)
end

fox.close(db)
fox.free(db)
print("done.")

-- ======================================================================
-- 5. SAMPLE4 - structural CDX, SEEK, PACK, REINDEX
-- ======================================================================

banner("SAMPLE4 - structural CDX tags, SEEK, REPLACE, DELETE, PACK, REINDEX")

clean("SAMPLE4.DBF")

db = fox.new()
fox.create(db, "SAMPLE4.DBF", "Name C(12), Age N(3), Notes M")

local function addperson(name, age, notes)
  fox.set(db, fox.fieldindex(db, "Name"), name)
  fox.setlong(db, fox.fieldindex(db, "Age"), age)
  fox.set(db, fox.fieldindex(db, "Notes"), notes)
  fox.insert(db)
end

addperson("Mickey", 95, "mouse")
addperson("donald", 90, "duck")

fox.indexon(db, "NAME", "UPPER(Name)", nil, 0, 0)
fox.indexon(db, "AGE", "Age", nil, 0, 1)
fox.indexon(db, "ADULT", "Name", "Age >= 18", 0, 0)

addperson("Huey", 8, "nephew")
addperson("Goofy", 93, "friend")

print("")
print("--- ordered by NAME ---")
fox.setordertag(db, "NAME")
listrecords(db)

print("")
print("--- ordered by AGE DESC ---")
fox.setordertag(db, "AGE")
listrecords(db)

fox.setordertag(db, "NAME")
fox.set(db, fox.fieldindex(db, "Name"), "Goofy")
if fox.seek(db) ~= 0 then
  print("")
  print("SEEK Goofy -> record " .. tonumber(fox.recno(db)))
  fox.set(db, fox.fieldindex(db, "Name"), "Pluto")
  fox.replace(db)
else
  print("SEEK Goofy failed")
end

fox.set(db, fox.fieldindex(db, "Name"), "donald")
if fox.seek(db) ~= 0 then
  fox.delete(db)
  print("deleted donald")
end

print("")
print("--- after REPLACE + DELETE ---")
listrecords(db)

print("")
print("PACK ->", fox.pack(db))
listrecords(db, "after PACK")

print("")
print("REINDEX ->", fox.reindex(db))
fox.setordertag(db, "ADULT")
listrecords(db, "after REINDEX, FOR Age >= 18")

fox.close(db)
fox.free(db)
print("done.")

-- ======================================================================
-- 6. ERASE
-- ======================================================================

banner("ERASE - remove table and companions")

clean("SAMPLE5.DBF")

db = fox.new()
if fox.create(db, "SAMPLE5.DBF", "Name C(5), Notes M") ~= 0 then
  fox.indexon(db, "NAME", "Name", nil, 0, 0)
  fox.createidx(db, "SAMPLE5.IDX", "Name")
  print("files created")
  print("ERASE SAMPLE5 ->", fox.erase(db, "SAMPLE5.DBF"))
else
  print("create failed")
end

fox.close(db)
fox.free(db)

-- ======================================================================
-- 7. Navigation, BOF/EOF, deleted, status
-- ======================================================================

banner("Navigation primitives and status")

clean("NAV.DBF")
db = fox.new()
fox.create(db, "NAV.DBF", "Id N(4), Label C(10)")

for i = 1, 5 do
  fox.setlong(db, fox.fieldindex(db, "Id"), i)
  fox.set(db, fox.fieldindex(db, "Label"), "row" .. i)
  fox.insert(db)
end

print("Initial reccount =", tonumber(fox.recordcount(db)))

fox.gotop(db)
print(string.format("gotop   -> recno=%d, bof=%s, eof=%s",
  tonumber(fox.recno(db)), tostring(fox.bof(db) ~= 0), tostring(fox.eof(db) ~= 0)))

fox.gobottom(db)
print(string.format("gobottom -> recno=%d, bof=%s, eof=%s",
  tonumber(fox.recno(db)), tostring(fox.bof(db) ~= 0), tostring(fox.eof(db) ~= 0)))

fox.skip(db, 1)
print(string.format("skip(+1) -> recno=%d, bof=%s, eof=%s",
  tonumber(fox.recno(db)), tostring(fox.bof(db) ~= 0), tostring(fox.eof(db) ~= 0)))

fox.go(db, 3)
print(string.format("go(3)    -> recno=%d, Label=%s",
  tonumber(fox.recno(db)), tostring(fox.getstr(db, fox.fieldindex(db, "Label")))))

fox.skip(db, -10)
print(string.format("skip(-10)-> recno=%d, bof=%s, eof=%s",
  tonumber(fox.recno(db)), tostring(fox.bof(db) ~= 0), tostring(fox.eof(db) ~= 0)))

fox.go(db, 2)
fox.delete(db)
print("deleted record 2 -> deleted=" .. tostring(fox.deleted(db) ~= 0))
fox.recall(db)
print("after recall     -> deleted=" .. tostring(fox.deleted(db) ~= 0))

showstatus(db)
fox.close(db)
fox.free(db)

-- ======================================================================
-- 8. setorderoff, flush, language driver, letterpair
-- ======================================================================

banner("Miscellaneous controls")

clean("MISC.DBF")
db = fox.new()

fox.setlanguagedriver(db, 3)
fox.letterpair(db, string.byte("a"), string.byte("A"))

fox.create(db, "MISC.DBF", "Code C(1), Name C(20)")
fox.set(db, fox.fieldindex(db, "Code"), "A")
fox.set(db, fox.fieldindex(db, "Name"), "Alpha")
fox.insert(db)
fox.set(db, fox.fieldindex(db, "Code"), "B")
fox.set(db, fox.fieldindex(db, "Name"), "Beta")
fox.insert(db)

fox.indexon(db, "CODE", "Code", nil, 0, 0)
fox.setordertag(db, "CODE")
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

-- ======================================================================
-- 9. Binary helpers
-- ======================================================================

banner("Binary file helpers")

db = fox.new()

local data = "\0\1\2FoxPro binary test\255\254"
print("writebinary ->", fox.writebinary(db, "testbin.dat", data, #data))

local readback = fox.readbinfile("testbin.dat")
if readback then
  print("readbinary  -> (" .. #readback .. " bytes)")
  print("round-trip OK:", readback == data)
else
  print("readbinary failed")
end

os.remove("testbin.dat")
fox.free(db)

-- ======================================================================
-- 10. Re-open SAMPLE1 / SAMPLE2
-- ======================================================================

banner("Re-open SAMPLE1 / SAMPLE2 and list contents")

local function listtable(path)
  local d = fox.new()
  if fox.use(d, path) == 0 then
    print("  cannot open " .. path)
    fox.free(d)
    return
  end
  print("")
  print(fox.getalias(d) .. ", " .. tonumber(fox.recordcount(d)) .. " record(s)")
  local names = {}
  for i = 0, fox.fieldcount(d) - 1 do
    names[#names + 1] = fox.getfieldname(d, i)
  end
  print("Fields: " .. table.concat(names, ", "))
  fox.gotop(d)
  while fox.eof(d) == 0 do
    local parts = {}
    for i = 0, fox.fieldcount(d) - 1 do
      local name = fox.getfieldname(d, i)
      parts[#parts + 1] = name .. "=" .. tostring(fox.getstr(d, i))
    end
    print("  {" .. table.concat(parts, ", ") .. "}")
    fox.skip(d, 1)
  end
  fox.close(d)
  fox.free(d)
end

listtable("SAMPLE1.DBF")

db = fox.new()
fox.setdosfox(db, 1)
listtable("SAMPLE2.DBF")
fox.free(db)

-- ======================================================================
-- 11. Clean-up
-- ======================================================================

banner("Clean-up generated files")

local bases = { "SAMPLE1", "SAMPLE2", "SAMPLE3", "SAMPLE4", "SAMPLE5", "I", "NAV", "MISC" }
for i = 1, #bases do
  clean(bases[i] .. ".DBF")
end

print("")
print("All tests finished.")
print([[

Notes from the C library:
- Single-user, no locking.
- MACHINE collation.
- No NULL index keys.
- ASCII-only case maps unless you add pairs with letterpair().
- Deleted records are NOT skipped by skip() / gotop() etc.
- At EOF recno == reccount + 1; at BOF recno == 0.
]])
