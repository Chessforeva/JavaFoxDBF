--[[
  foxdbf.lua - simple LuaJIT FFI binding for foxdbf.dll

  FoxPro DBF/FPT/CDX/IDX Windows DLL (see foxdbf_dll.c).

  Usage:
    require("foxdbf")
    local db = fox.new()
    fox.use(db, "PEOPLE.DBF")
    ...
    fox.free(db)

  Conventions from C:
    - int results: 1 = ok/true, 0 = failed/false
    - Record numbers are 1-based. Field numbers are 0-based.
    - Strings are 0-terminated raw bytes in the table codepage.
    - Text get functions fill a buffer; result is full length
      without the final 0 (-1 = error). If >= cap, text was cut.
    - No locking. One thread at a time.
]]

ffi = package.preload.ffi()

foxdll = ffi.load("foxdbf.dll")

ffi.cdef([[
typedef long long int64_t;

void * fox_new(void);
void   fox_free(void *h);
int    fox_use(void *h, const char *path);
int    fox_create(void *h, const char *path, const char *structure);
void   fox_close(void *h);
void   fox_flush(void *h);
int    fox_pack(void *h);
int    fox_reindex(void *h);
int    fox_erase(void *h, const char *path);

void   fox_set_read_only(void *h, int on);
void   fox_set_dos_fox(void *h, int on);
int    fox_set_language_driver(void *h, int code);
int    fox_letter_pair(void *h, int lower, int upper);

int     fox_used(void *h);
int     fox_read_only(void *h);
int     fox_alias(void *h, char *buf, int cap);
int     fox_order(void *h, char *buf, int cap);
int64_t fox_record_count(void *h);
int64_t fox_recno(void *h);
int     fox_bof(void *h);
int     fox_eof(void *h);
int     fox_deleted(void *h);

int  fox_field_count(void *h);
int  fox_field_index(void *h, const char *name);
int  fox_field_info(void *h, int field, char *name, int namecap,
                    char *type, int *size, int *dec);

int     fox_is_binary(void *h, int field);
int     fox_get(void *h, int field, char *buf, int cap);
int64_t fox_get_bytes(void *h, int field, void *buf, int64_t cap);
int64_t fox_get_long(void *h, int field);
double  fox_get_double(void *h, int field);
int     fox_get_bool(void *h, int field);

int fox_set(void *h, int field, const char *s);
int fox_set_bytes(void *h, int field, const void *data, int64_t len);
int fox_set_long(void *h, int field, int64_t v);
int fox_set_double(void *h, int field, double v);
int fox_set_bool(void *h, int field, int v);

void fox_go(void *h, int64_t recno);
void fox_go_top(void *h);
void fox_go_bottom(void *h);
void fox_skip(void *h, int64_t n);
int  fox_seek(void *h);

int fox_insert(void *h);
int fox_append_blank(void *h);
int fox_replace(void *h);
int fox_replace_field(void *h, int field);
int fox_delete(void *h);
int fox_recall(void *h);

int  fox_index_on(void *h, const char *tag, const char *expr,
                  const char *forexpr, int unique, int descending);
int  fox_create_idx(void *h, const char *path, const char *expr);
int  fox_set_order_tag(void *h, const char *tag);
int  fox_set_order_idx(void *h, const char *path);
void fox_set_order_off(void *h);

int64_t fox_read_binary(const char *path, void *buf, int64_t cap);
int     fox_write_binary(void *h, const char *path, const void *data, int64_t len);
]])

-- short names pointing to the DLL functions
fox = {}

fox.new = foxdll.fox_new
fox.free = foxdll.fox_free
fox.use = foxdll.fox_use
fox.create = foxdll.fox_create
fox.close = foxdll.fox_close
fox.flush = foxdll.fox_flush
fox.pack = foxdll.fox_pack
fox.reindex = foxdll.fox_reindex
fox.erase = foxdll.fox_erase

fox.setreadonly = foxdll.fox_set_read_only
fox.setdosfox = foxdll.fox_set_dos_fox
fox.setlanguagedriver = foxdll.fox_set_language_driver
fox.letterpair = foxdll.fox_letter_pair

fox.used = foxdll.fox_used
fox.readonly = foxdll.fox_read_only
fox.alias = foxdll.fox_alias
fox.order = foxdll.fox_order
fox.recordcount = foxdll.fox_record_count
fox.recno = foxdll.fox_recno
fox.bof = foxdll.fox_bof
fox.eof = foxdll.fox_eof
fox.deleted = foxdll.fox_deleted

fox.fieldcount = foxdll.fox_field_count
fox.fieldindex = foxdll.fox_field_index
fox.fieldinfo = foxdll.fox_field_info

fox.isbinary = foxdll.fox_is_binary
fox.get = foxdll.fox_get
fox.getbytes = foxdll.fox_get_bytes
fox.getlong = foxdll.fox_get_long
fox.getdouble = foxdll.fox_get_double
fox.getbool = foxdll.fox_get_bool

fox.set = foxdll.fox_set
fox.setbytes = foxdll.fox_set_bytes
fox.setlong = foxdll.fox_set_long
fox.setdouble = foxdll.fox_set_double
fox.setbool = foxdll.fox_set_bool

fox.go = foxdll.fox_go
fox.gotop = foxdll.fox_go_top
fox.gobottom = foxdll.fox_go_bottom
fox.skip = foxdll.fox_skip
fox.seek = foxdll.fox_seek

fox.insert = foxdll.fox_insert
fox.appendblank = foxdll.fox_append_blank
fox.replace = foxdll.fox_replace
fox.replacefield = foxdll.fox_replace_field
fox.delete = foxdll.fox_delete
fox.recall = foxdll.fox_recall

fox.indexon = foxdll.fox_index_on
fox.createidx = foxdll.fox_create_idx
fox.setordertag = foxdll.fox_set_order_tag
fox.setorderidx = foxdll.fox_set_order_idx
fox.setorderoff = foxdll.fox_set_order_off

fox.readbinary = foxdll.fox_read_binary
fox.writebinary = foxdll.fox_write_binary

-- helpers for string results

local strbuf = ffi.new("char[4096]")

function fox.getstr(h, field)
  local n = fox.get(h, field, strbuf, 4096)
  if n < 0 then return nil end
  if n >= 4096 then
    local big = ffi.new("char[?]", n + 1)
    fox.get(h, field, big, n + 1)
    return ffi.string(big, n)
  end
  return ffi.string(strbuf, n)
end

function fox.getalias(h)
  local n = fox.alias(h, strbuf, 4096)
  if n < 0 then return "" end
  return ffi.string(strbuf, n)
end

function fox.getorder(h)
  local n = fox.order(h, strbuf, 4096)
  if n < 0 then return "" end
  return ffi.string(strbuf, n)
end

function fox.getfieldname(h, field)
  local namebuf = ffi.new("char[12]")
  local typebuf = ffi.new("char[1]")
  local size = ffi.new("int[1]")
  local dec = ffi.new("int[1]")
  if fox.fieldinfo(h, field, namebuf, 12, typebuf, size, dec) == 0 then
    return nil
  end
  return ffi.string(namebuf), string.char(typebuf[0]), size[0], dec[0]
end

function fox.readbinfile(path)
  local n = fox.readbinary(path, nil, 0)
  if n < 0 then return nil end
  if n == 0 then return "" end
  local buf = ffi.new("uint8_t[?]", n)
  fox.readbinary(path, buf, n)
  return ffi.string(buf, n)
end
