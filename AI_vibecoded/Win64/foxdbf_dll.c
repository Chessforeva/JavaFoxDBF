/*
 * foxdbf_dll.c -- Windows DLL interface for foxdbf.h (FoxPro DBF/FPT/CDX/IDX).
 *
 * Build (put foxdbf.h in the same folder):
 *   MSVC:   cl /O2 /LD /MT foxdbf_dll.c /Fe:foxdbf.dll
 *   MinGW:  gcc -O2 -shared -static -o foxdbf.dll foxdbf_dll.c -Wl,--out-implib,libfoxdbf.a
 *
 * Calling convention is __cdecl. For 32-bit hosts which need __stdcall
 * (VB6, 32-bit VBA) add /DFOXDBF_CALL=__stdcall (gcc: -DFOXDBF_CALL=__stdcall).
 * 32-bit stdcall names are then decorated, use a .def file to rename them.
 *
 * Usage:
 *   void *db = fox_new();
 *   fox_use(db, "PEOPLE.DBF");
 *   ...
 *   fox_free(db);
 *
 * Conventions:
 *   - int results: 1 = ok / true, 0 = failed / false (unless noted).
 *   - Record numbers are 1-based and 64-bit. Field numbers are 0-based.
 *   - Strings are 0-terminated raw bytes in the codepage of the table.
 *   - Text output goes to a caller's buffer. The result is the full length
 *     without the final 0 (-1 = error). If it is >= cap, the text was cut.
 *     Call with buf = NULL, cap = 0 to ask for the length only.
 *   - Diagnostics are printed to stderr by foxdbf.h.
 *   - No locking. Use the DLL from one thread at a time (index building
 *     uses a global variable, so separate handles are not enough).
 */

#include "foxdbf.h"

#ifdef _WIN32
#include <windows.h>
#define FOXDBF_EXPORT __declspec(dllexport)
#else
#define FOXDBF_EXPORT
#define __cdecl
#endif

#ifndef FOXDBF_CALL
#define FOXDBF_CALL __cdecl
#endif

#ifdef __cplusplus
#define FOXDBF_API extern "C" FOXDBF_EXPORT
#else
#define FOXDBF_API FOXDBF_EXPORT
#endif

#ifdef _WIN32
BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(instance);
    return TRUE;
}
#endif

/* ---- internal helpers ------------------------------------------------ */

static Field *field_at(void *h, int n)
{
    Dbf *db = (Dbf *)h;
    return db && n >= 0 && n < db->fcount ? &db->field[n] : NULL;
}

static int copy_out(const void *src, size_t len, char *buf, int cap)
{
    if (buf && cap > 0) {
        size_t n = len < (size_t)cap ? len : (size_t)cap - 1;
        if (n) memcpy(buf, src, n);
        buf[n] = 0;
    }
    return (int)len;
}

static int can_change(void *h)
{
    return h && can_write((Dbf *)h) && has_current_record((Dbf *)h);
}

/* ---- handle, tables -------------------------------------------------- */

/* new independent handle, NULL if out of memory */
FOXDBF_API void * FOXDBF_CALL fox_new(void)
{
    Dbf *db = (Dbf *)malloc(sizeof *db);
    if (db) dbf_init(db);
    return db;
}

/* closes the table and releases the handle */
FOXDBF_API void FOXDBF_CALL fox_free(void *h)
{
    if (!h) return;
    dbf_close((Dbf *)h);
    free(h);
}

FOXDBF_API int FOXDBF_CALL fox_use(void *h, const char *path)
{
    return h && path ? dbf_use((Dbf *)h, path) : 0;
}

/* structure, e.g. "Name C(20), Age N(3), Notes M" */
FOXDBF_API int FOXDBF_CALL fox_create(void *h, const char *path, const char *structure)
{
    return h && path && structure ? dbf_create((Dbf *)h, path, structure) : 0;
}

FOXDBF_API void FOXDBF_CALL fox_close(void *h)
{
    if (h) dbf_close((Dbf *)h);
}

FOXDBF_API void FOXDBF_CALL fox_flush(void *h)
{
    if (h) dbf_flush((Dbf *)h);
}

FOXDBF_API int FOXDBF_CALL fox_pack(void *h)
{
    return h ? dbf_pack((Dbf *)h) : 0;
}

FOXDBF_API int FOXDBF_CALL fox_reindex(void *h)
{
    return h ? dbf_reindex((Dbf *)h) : 0;
}

/* removes the DBF and its FPT/CDX/IDX files */
FOXDBF_API int FOXDBF_CALL fox_erase(void *h, const char *path)
{
    return h && path ? dbf_erase((Dbf *)h, path) : 0;
}

/* ---- options --------------------------------------------------------- */

/* set these before fox_use() / fox_create() */
FOXDBF_API void FOXDBF_CALL fox_set_read_only(void *h, int on)
{
    if (h) ((Dbf *)h)->read_only = on != 0;
}

FOXDBF_API void FOXDBF_CALL fox_set_dos_fox(void *h, int on)
{
    if (h) ((Dbf *)h)->dos_fox = on != 0;
}

FOXDBF_API int FOXDBF_CALL fox_set_language_driver(void *h, int code)
{
    if (!h || code < 0 || code > 255) return 0;
    ((Dbf *)h)->language_driver = code;
    return 1;
}

/* a lower/upper byte pair of the codepage, for UPPER() and LOWER() */
FOXDBF_API int FOXDBF_CALL fox_letter_pair(void *h, int lower, int upper)
{
    if (!h || lower < 0 || lower > 255 || upper < 0 || upper > 255) return 0;
    dbf_letter_pair((Dbf *)h, lower, upper);
    return 1;
}

/* ---- status ---------------------------------------------------------- */

FOXDBF_API int FOXDBF_CALL fox_used(void *h)
{
    return h ? dbf_used((Dbf *)h) : 0;
}

FOXDBF_API int FOXDBF_CALL fox_read_only(void *h)
{
    return h ? ((Dbf *)h)->read_only : 0;
}

FOXDBF_API int FOXDBF_CALL fox_alias(void *h, char *buf, int cap)
{
    Dbf *db = (Dbf *)h;
    return db ? copy_out(db->alias, strlen(db->alias), buf, cap) : -1;
}

/* name of the controlling tag, "[idx]" for an IDX file, "" for none */
FOXDBF_API int FOXDBF_CALL fox_order(void *h, char *buf, int cap)
{
    Dbf *db = (Dbf *)h;
    return db ? copy_out(db->order, strlen(db->order), buf, cap) : -1;
}

FOXDBF_API int64_t FOXDBF_CALL fox_record_count(void *h)
{
    return h ? ((Dbf *)h)->reccount : 0;
}

/* 0 at BOF, record count + 1 at EOF */
FOXDBF_API int64_t FOXDBF_CALL fox_recno(void *h)
{
    return h ? ((Dbf *)h)->recno : 0;
}

FOXDBF_API int FOXDBF_CALL fox_bof(void *h)
{
    return h ? ((Dbf *)h)->bof : 0;
}

FOXDBF_API int FOXDBF_CALL fox_eof(void *h)
{
    return h ? ((Dbf *)h)->eof : 0;
}

FOXDBF_API int FOXDBF_CALL fox_deleted(void *h)
{
    return h ? ((Dbf *)h)->deleted : 0;
}

/* ---- fields ---------------------------------------------------------- */

FOXDBF_API int FOXDBF_CALL fox_field_count(void *h)
{
    return h ? ((Dbf *)h)->fcount : 0;
}

/* field number by name, -1 if there is no such field */
FOXDBF_API int FOXDBF_CALL fox_field_index(void *h, const char *name)
{
    return h && name ? dbf_field_index((Dbf *)h, name) : -1;
}

/* name needs 12 bytes. Any output pointer may be NULL. */
FOXDBF_API int FOXDBF_CALL fox_field_info(void *h, int field, char *name, int name_cap,
                                          char *type, int *size, int *dec)
{
    const Field *y = field_at(h, field);
    if (!y) return 0;
    copy_out(y->name, strlen(y->name), name, name_cap);
    if (type) *type = y->type;
    if (size) *size = y->size;
    if (dec) *dec = y->dec;
    return 1;
}

/* ---- field values ---------------------------------------------------- */

/* 1 if the value is binary (G, binary C or M): read it with fox_get_bytes() */
FOXDBF_API int FOXDBF_CALL fox_is_binary(void *h, int field)
{
    const Field *y = field_at(h, field);
    return y && y->bin ? 1 : 0;
}

/* value as text. DateTime is "DD.MM.YYYY hh:mm:ss", Date is "YYYYMMDD" */
FOXDBF_API int FOXDBF_CALL fox_get(void *h, int field, char *buf, int cap)
{
    const Field *y = field_at(h, field);
    if (!y) return -1;
    if (y->bin) return copy_out(y->bin, y->binlen, buf, cap);
    return copy_out(y->value ? y->value : "", y->len, buf, cap);
}

/* exact bytes, no final 0 added. Returns the full length, -1 = error */
FOXDBF_API int64_t FOXDBF_CALL fox_get_bytes(void *h, int field, void *buf, int64_t cap)
{
    const Field *y = field_at(h, field);
    const void *src;
    size_t len;

    if (!y) return -1;
    src = y->bin ? (const void *)y->bin : (const void *)y->value;
    len = y->bin ? y->binlen : y->len;
    if (buf && cap > 0 && len)
        memcpy(buf, src, len < (size_t)cap ? len : (size_t)cap);
    return (int64_t)len;
}

FOXDBF_API int64_t FOXDBF_CALL fox_get_long(void *h, int field)
{
    const Field *y = field_at(h, field);
    return y ? field_long(y) : 0;
}

FOXDBF_API double FOXDBF_CALL fox_get_double(void *h, int field)
{
    const Field *y = field_at(h, field);
    return y ? field_double(y) : 0;
}

FOXDBF_API int FOXDBF_CALL fox_get_bool(void *h, int field)
{
    const Field *y = field_at(h, field);
    return y ? field_bool(y) : 0;
}

/* the setters change the field buffer only, not the file */
FOXDBF_API int FOXDBF_CALL fox_set(void *h, int field, const char *s)
{
    Field *y = field_at(h, field);
    if (!y || !s) return 0;
    field_set_str(y, s);
    return 1;
}

/* for memo and binary data which may hold zero bytes */
FOXDBF_API int FOXDBF_CALL fox_set_bytes(void *h, int field, const void *data, int64_t len)
{
    Field *y = field_at(h, field);
    if (!y || len < 0 || (!data && len)) return 0;
    field_assign(y, data, (size_t)len);
    free(y->bin); y->bin = NULL; y->binlen = 0;
    field_padr(y);
    return 1;
}

FOXDBF_API int FOXDBF_CALL fox_set_long(void *h, int field, int64_t v)
{
    Field *y = field_at(h, field);
    if (!y) return 0;
    field_set_long(y, v);
    return 1;
}

FOXDBF_API int FOXDBF_CALL fox_set_double(void *h, int field, double v)
{
    Field *y = field_at(h, field);
    if (!y) return 0;
    field_set_double(y, v);
    return 1;
}

FOXDBF_API int FOXDBF_CALL fox_set_bool(void *h, int field, int v)
{
    Field *y = field_at(h, field);
    if (!y) return 0;
    field_set_bool(y, v);
    return 1;
}

/* ---- moving ---------------------------------------------------------- */

FOXDBF_API void FOXDBF_CALL fox_go(void *h, int64_t recno)
{
    if (h) dbf_go((Dbf *)h, recno);
}

FOXDBF_API void FOXDBF_CALL fox_go_top(void *h)
{
    if (h) dbf_go_top((Dbf *)h);
}

FOXDBF_API void FOXDBF_CALL fox_go_bottom(void *h)
{
    if (h) dbf_go_bottom((Dbf *)h);
}

/* n = 0 is taken as 1 */
FOXDBF_API void FOXDBF_CALL fox_skip(void *h, int64_t n)
{
    if (h) dbf_skip((Dbf *)h, n);
}

/* seeks the key made of the field buffer values, returns FOUND() */
FOXDBF_API int FOXDBF_CALL fox_seek(void *h)
{
    return h ? dbf_seek((Dbf *)h) : 0;
}

/* ---- changing records ------------------------------------------------ */

/* these return 0 if the change is refused */
FOXDBF_API int FOXDBF_CALL fox_insert(void *h)
{
    if (!h || !can_write((Dbf *)h)) return 0;
    dbf_insert((Dbf *)h);
    return 1;
}

FOXDBF_API int FOXDBF_CALL fox_append_blank(void *h)
{
    if (!h || !can_write((Dbf *)h)) return 0;
    dbf_append_blank((Dbf *)h);
    return 1;
}

FOXDBF_API int FOXDBF_CALL fox_replace(void *h)
{
    if (!can_change(h)) return 0;
    dbf_replace((Dbf *)h);
    return 1;
}

FOXDBF_API int FOXDBF_CALL fox_replace_field(void *h, int field)
{
    if (!field_at(h, field) || !can_change(h)) return 0;
    dbf_replace_field((Dbf *)h, field);
    return 1;
}

FOXDBF_API int FOXDBF_CALL fox_delete(void *h)
{
    if (!can_change(h)) return 0;
    dbf_delete((Dbf *)h);
    return 1;
}

FOXDBF_API int FOXDBF_CALL fox_recall(void *h)
{
    if (!can_change(h)) return 0;
    dbf_recall((Dbf *)h);
    return 1;
}

/* ---- indexes --------------------------------------------------------- */

/* CDX tag. for_expr may be NULL */
FOXDBF_API int FOXDBF_CALL fox_index_on(void *h, const char *tag, const char *expr,
                                        const char *for_expr, int unique, int descending)
{
    return h && tag && expr
           ? dbf_index_on((Dbf *)h, tag, expr, for_expr, unique != 0, descending != 0) : 0;
}

FOXDBF_API int FOXDBF_CALL fox_create_idx(void *h, const char *path, const char *expr)
{
    return h && path && expr ? dbf_create_idx((Dbf *)h, path, expr) : 0;
}

FOXDBF_API int FOXDBF_CALL fox_set_order_tag(void *h, const char *tag)
{
    return h && tag ? dbf_set_order_tag((Dbf *)h, tag) : 0;
}

FOXDBF_API int FOXDBF_CALL fox_set_order_idx(void *h, const char *path)
{
    return h && path ? dbf_set_order_idx((Dbf *)h, path) : 0;
}

FOXDBF_API void FOXDBF_CALL fox_set_order_off(void *h)
{
    if (h) dbf_set_order_off((Dbf *)h);
}

/* ---- binary files ---------------------------------------------------- */

/* Returns the file size, -1 = error. The data is copied only if it fits
   in cap: call with buf = NULL first to get the size. */
FOXDBF_API int64_t FOXDBF_CALL fox_read_binary(const char *path, void *buf, int64_t cap)
{
    size_t n = 0;
    unsigned char *b;

    if (!path) return -1;
    b = dbf_read_binary_file(path, &n);
    if (!b) return -1;
    if (buf && cap >= 0 && n <= (size_t)cap && n) memcpy(buf, b, n);
    free(b);
    return (int64_t)n;
}

FOXDBF_API int FOXDBF_CALL fox_write_binary(void *h, const char *path,
                                            const void *data, int64_t len)
{
    if (!h || !path || len < 0 || (!data && len)) return 0;
    return dbf_write_binary_file((Dbf *)h, path, data, (size_t)len);
}
