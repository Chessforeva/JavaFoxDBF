# foxdbf.py - simple ctypes binding for foxdbf.dll
#
# FoxPro DBF/FPT/CDX/IDX Windows DLL (see foxdbf_dll.c).
#
# Usage:
#   from foxdbf import fox
#   db = fox.new()
#   fox.use(db, b"PEOPLE.DBF")
#   ...
#   fox.free(db)
#
# Conventions from C:
#   - int results: 1 = ok/true, 0 = failed/false
#   - Record numbers are 1-based. Field numbers are 0-based.
#   - Strings are 0-terminated raw bytes in the table codepage.
#   - Text get functions fill a buffer; result is full length
#     without the final 0 (-1 = error). If >= cap, text was cut.
#   - No locking. One thread at a time.

from ctypes import (
    CDLL, c_void_p, c_char_p, c_int, c_int64, c_double,
    c_char, POINTER, byref, create_string_buffer
)
import os

# load DLL from current directory or PATH
_dllpath = os.path.join(os.path.dirname(os.path.abspath(__file__)), "foxdbf.dll")
if os.path.isfile(_dllpath):
    foxdll = CDLL(_dllpath)
else:
    foxdll = CDLL("foxdbf.dll")

# ---- signatures -----------------------------------------------------------

foxdll.fox_new.restype = c_void_p
foxdll.fox_new.argtypes = []

foxdll.fox_free.restype = None
foxdll.fox_free.argtypes = [c_void_p]

foxdll.fox_use.restype = c_int
foxdll.fox_use.argtypes = [c_void_p, c_char_p]

foxdll.fox_create.restype = c_int
foxdll.fox_create.argtypes = [c_void_p, c_char_p, c_char_p]

foxdll.fox_close.restype = None
foxdll.fox_close.argtypes = [c_void_p]

foxdll.fox_flush.restype = None
foxdll.fox_flush.argtypes = [c_void_p]

foxdll.fox_pack.restype = c_int
foxdll.fox_pack.argtypes = [c_void_p]

foxdll.fox_reindex.restype = c_int
foxdll.fox_reindex.argtypes = [c_void_p]

foxdll.fox_erase.restype = c_int
foxdll.fox_erase.argtypes = [c_void_p, c_char_p]

foxdll.fox_set_read_only.restype = None
foxdll.fox_set_read_only.argtypes = [c_void_p, c_int]

foxdll.fox_set_dos_fox.restype = None
foxdll.fox_set_dos_fox.argtypes = [c_void_p, c_int]

foxdll.fox_set_language_driver.restype = c_int
foxdll.fox_set_language_driver.argtypes = [c_void_p, c_int]

foxdll.fox_letter_pair.restype = c_int
foxdll.fox_letter_pair.argtypes = [c_void_p, c_int, c_int]

foxdll.fox_used.restype = c_int
foxdll.fox_used.argtypes = [c_void_p]

foxdll.fox_read_only.restype = c_int
foxdll.fox_read_only.argtypes = [c_void_p]

foxdll.fox_alias.restype = c_int
foxdll.fox_alias.argtypes = [c_void_p, c_char_p, c_int]

foxdll.fox_order.restype = c_int
foxdll.fox_order.argtypes = [c_void_p, c_char_p, c_int]

foxdll.fox_record_count.restype = c_int64
foxdll.fox_record_count.argtypes = [c_void_p]

foxdll.fox_recno.restype = c_int64
foxdll.fox_recno.argtypes = [c_void_p]

foxdll.fox_bof.restype = c_int
foxdll.fox_bof.argtypes = [c_void_p]

foxdll.fox_eof.restype = c_int
foxdll.fox_eof.argtypes = [c_void_p]

foxdll.fox_deleted.restype = c_int
foxdll.fox_deleted.argtypes = [c_void_p]

foxdll.fox_field_count.restype = c_int
foxdll.fox_field_count.argtypes = [c_void_p]

foxdll.fox_field_index.restype = c_int
foxdll.fox_field_index.argtypes = [c_void_p, c_char_p]

foxdll.fox_field_info.restype = c_int
foxdll.fox_field_info.argtypes = [
    c_void_p, c_int, c_char_p, c_int,
    c_char_p, POINTER(c_int), POINTER(c_int)
]

foxdll.fox_is_binary.restype = c_int
foxdll.fox_is_binary.argtypes = [c_void_p, c_int]

foxdll.fox_get.restype = c_int
foxdll.fox_get.argtypes = [c_void_p, c_int, c_char_p, c_int]

foxdll.fox_get_bytes.restype = c_int64
foxdll.fox_get_bytes.argtypes = [c_void_p, c_int, c_void_p, c_int64]

foxdll.fox_get_long.restype = c_int64
foxdll.fox_get_long.argtypes = [c_void_p, c_int]

foxdll.fox_get_double.restype = c_double
foxdll.fox_get_double.argtypes = [c_void_p, c_int]

foxdll.fox_get_bool.restype = c_int
foxdll.fox_get_bool.argtypes = [c_void_p, c_int]

foxdll.fox_set.restype = c_int
foxdll.fox_set.argtypes = [c_void_p, c_int, c_char_p]

foxdll.fox_set_bytes.restype = c_int
foxdll.fox_set_bytes.argtypes = [c_void_p, c_int, c_void_p, c_int64]

foxdll.fox_set_long.restype = c_int
foxdll.fox_set_long.argtypes = [c_void_p, c_int, c_int64]

foxdll.fox_set_double.restype = c_int
foxdll.fox_set_double.argtypes = [c_void_p, c_int, c_double]

foxdll.fox_set_bool.restype = c_int
foxdll.fox_set_bool.argtypes = [c_void_p, c_int, c_int]

foxdll.fox_go.restype = None
foxdll.fox_go.argtypes = [c_void_p, c_int64]

foxdll.fox_go_top.restype = None
foxdll.fox_go_top.argtypes = [c_void_p]

foxdll.fox_go_bottom.restype = None
foxdll.fox_go_bottom.argtypes = [c_void_p]

foxdll.fox_skip.restype = None
foxdll.fox_skip.argtypes = [c_void_p, c_int64]

foxdll.fox_seek.restype = c_int
foxdll.fox_seek.argtypes = [c_void_p]

foxdll.fox_insert.restype = c_int
foxdll.fox_insert.argtypes = [c_void_p]

foxdll.fox_append_blank.restype = c_int
foxdll.fox_append_blank.argtypes = [c_void_p]

foxdll.fox_replace.restype = c_int
foxdll.fox_replace.argtypes = [c_void_p]

foxdll.fox_replace_field.restype = c_int
foxdll.fox_replace_field.argtypes = [c_void_p, c_int]

foxdll.fox_delete.restype = c_int
foxdll.fox_delete.argtypes = [c_void_p]

foxdll.fox_recall.restype = c_int
foxdll.fox_recall.argtypes = [c_void_p]

foxdll.fox_index_on.restype = c_int
foxdll.fox_index_on.argtypes = [
    c_void_p, c_char_p, c_char_p, c_char_p, c_int, c_int
]

foxdll.fox_create_idx.restype = c_int
foxdll.fox_create_idx.argtypes = [c_void_p, c_char_p, c_char_p]

foxdll.fox_set_order_tag.restype = c_int
foxdll.fox_set_order_tag.argtypes = [c_void_p, c_char_p]

foxdll.fox_set_order_idx.restype = c_int
foxdll.fox_set_order_idx.argtypes = [c_void_p, c_char_p]

foxdll.fox_set_order_off.restype = None
foxdll.fox_set_order_off.argtypes = [c_void_p]

foxdll.fox_read_binary.restype = c_int64
foxdll.fox_read_binary.argtypes = [c_char_p, c_void_p, c_int64]

foxdll.fox_write_binary.restype = c_int
foxdll.fox_write_binary.argtypes = [c_void_p, c_char_p, c_void_p, c_int64]

# ---- short names ----------------------------------------------------------

class fox:
    new = foxdll.fox_new
    free = foxdll.fox_free
    use = foxdll.fox_use
    create = foxdll.fox_create
    close = foxdll.fox_close
    flush = foxdll.fox_flush
    pack = foxdll.fox_pack
    reindex = foxdll.fox_reindex
    erase = foxdll.fox_erase

    setreadonly = foxdll.fox_set_read_only
    setdosfox = foxdll.fox_set_dos_fox
    setlanguagedriver = foxdll.fox_set_language_driver
    letterpair = foxdll.fox_letter_pair

    used = foxdll.fox_used
    readonly = foxdll.fox_read_only
    alias = foxdll.fox_alias
    order = foxdll.fox_order
    recordcount = foxdll.fox_record_count
    recno = foxdll.fox_recno
    bof = foxdll.fox_bof
    eof = foxdll.fox_eof
    deleted = foxdll.fox_deleted

    fieldcount = foxdll.fox_field_count
    fieldindex = foxdll.fox_field_index
    fieldinfo = foxdll.fox_field_info

    isbinary = foxdll.fox_is_binary
    get = foxdll.fox_get
    getbytes = foxdll.fox_get_bytes
    getlong = foxdll.fox_get_long
    getdouble = foxdll.fox_get_double
    getbool = foxdll.fox_get_bool

    set = foxdll.fox_set
    setbytes = foxdll.fox_set_bytes
    setlong = foxdll.fox_set_long
    setdouble = foxdll.fox_set_double
    setbool = foxdll.fox_set_bool

    go = foxdll.fox_go
    gotop = foxdll.fox_go_top
    gobottom = foxdll.fox_go_bottom
    skip = foxdll.fox_skip
    seek = foxdll.fox_seek

    insert = foxdll.fox_insert
    appendblank = foxdll.fox_append_blank
    replace = foxdll.fox_replace
    replacefield = foxdll.fox_replace_field
    delete = foxdll.fox_delete
    recall = foxdll.fox_recall

    indexon = foxdll.fox_index_on
    createidx = foxdll.fox_create_idx
    setordertag = foxdll.fox_set_order_tag
    setorderidx = foxdll.fox_set_order_idx
    setorderoff = foxdll.fox_set_order_off

    readbinary = foxdll.fox_read_binary
    writebinary = foxdll.fox_write_binary

# ---- string helpers -------------------------------------------------------

_strbuf = create_string_buffer(4096)

def _tobytes(s):
    if s is None:
        return None
    if isinstance(s, bytes):
        return s
    return s.encode("latin-1", errors="replace")

@staticmethod
def getstr(h, field):
    n = fox.get(h, field, _strbuf, 4096)
    if n < 0:
        return None
    if n >= 4096:
        big = create_string_buffer(n + 1)
        fox.get(h, field, big, n + 1)
        return big.raw[:n]
    return _strbuf.raw[:n]

@staticmethod
def getalias(h):
    n = fox.alias(h, _strbuf, 4096)
    if n < 0:
        return b""
    return _strbuf.raw[:n]

@staticmethod
def getorder(h):
    n = fox.order(h, _strbuf, 4096)
    if n < 0:
        return b""
    return _strbuf.raw[:n]

@staticmethod
def getfieldname(h, field):
    namebuf = create_string_buffer(12)
    typebuf = create_string_buffer(1)
    size = c_int(0)
    dec = c_int(0)
    if fox.fieldinfo(h, field, namebuf, 12, typebuf, byref(size), byref(dec)) == 0:
        return None, None, 0, 0
    name = namebuf.value
    typ = typebuf.raw[:1]
    return name, typ, size.value, dec.value

@staticmethod
def readbinfile(path):
    pathb = _tobytes(path)
    n = fox.readbinary(pathb, None, 0)
    if n < 0:
        return None
    if n == 0:
        return b""
    buf = create_string_buffer(n)
    fox.readbinary(pathb, buf, n)
    return buf.raw[:n]

# attach helpers to the fox class
fox.getstr = getstr
fox.getalias = getalias
fox.getorder = getorder
fox.getfieldname = getfieldname
fox.readbinfile = readbinfile
fox.tobytes = staticmethod(_tobytes)
