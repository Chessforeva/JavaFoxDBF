/*
 * foxdbf.h - FoxPro DBF / FPT / IDX / CDX files.
 * C version of the Java package com.foxdbf, version BETA.2 (2014.dec),
 * http://chessforeva.blogspot.com
 *
 * Build:   gcc -O2 -Wall -Wextra -o foxdbf foxdbf.c -lm
 *          cl /O2 /W3 foxdbf.c
 *
 * The sample main() writes SAMPLE*.*, I.* into the current directory.
 * Define FOXDBF_NO_MAIN to leave main() out.
 *
 * Tables:   dbf_use dbf_create dbf_close dbf_erase dbf_pack
 * Records:  dbf_insert dbf_append_blank dbf_replace dbf_replace_field
 *           dbf_delete dbf_recall
 * Moving:   dbf_go dbf_go_top dbf_go_bottom dbf_skip dbf_seek
 * Indexes:  dbf_index_on (CDX tag) dbf_create_idx dbf_set_order_tag
 *           dbf_set_order_idx dbf_set_order_off dbf_reindex
 *
 * The structural CDX is opened with its table. It and every IDX opened with
 * dbf_set_order_idx() / dbf_create_idx() are updated on each change.
 *
 * Index expressions and FOR clauses: field names, "text", numbers, .T. .F.,
 *   + - * /  = == <> != # < > <= >=  .AND. .OR. .NOT. !  and the functions
 *   UPPER LOWER ALLTRIM LTRIM RTRIM TRIM LEFT RIGHT SUBSTR PADL PADR STR VAL
 *   DTOS YEAR MONTH DAY EMPTY IIF DELETED RECNO.
 * For anything else set db.custom_expr. A change is refused if an open index
 * can not be maintained.
 *
 * Limits: single user (no locking), MACHINE collation only, no NULL keys.
 * Chars are raw bytes. UPPER/LOWER know ASCII only, see dbf_letter_pair().
 *
 * Documentation:
 *   http://www.clicketyclick.dk/databases/xbase/format/dbf.html
 *   "Index File Structure", "Compact Index File Structure" (Visual FoxPro help)
 */

#ifndef _FOXPRO_H

#define _FOXPRO_H


#define _CRT_SECURE_NO_WARNINGS
#define _FILE_OFFSET_BITS 64
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define FSEEK(f, o, w) _fseeki64((f), (o), (w))
#define FTELL(f)       _ftelli64(f)
#else
#include <sys/types.h>
#define FSEEK(f, o, w) fseeko((f), (off_t)(o), (w))
#define FTELL(f)       ftello(f)
#endif

/* ===================================================================== */
/*  types                                                                */
/* ===================================================================== */

#define MAX_FIELDS  254
#define KEY_MAX     240         /* longest index key                     */
#define IDX_KEY_MAX 100         /* longest key of a not compact IDX      */
#define NODE_MAX    200         /* more than any 512 byte page can hold  */
#define DEPTH_MAX   32          /* levels of an index tree               */
#define MAX_TAGS    64
#define MAX_IDX     16          /* IDX files open at the same time       */
#define NAME_MAX_   10          /* field name / CDX tag name             */
#define PATH_CAP    1100
#define EXPR_CAP    512

/* first byte of the DBF file */
#define SIG_NO_MEMO          0x03
#define SIG_WINFOX_WITH_MEMO 0x30
#define SIG_DOSFOX_WITH_MEMO 0xF5

/* language driver byte */
#define LANG_RUS_WINDOWS      0xC9
#define LANG_RUS_DOS          0x66
#define LANG_WINDOWS_ANSI     0x03
#define LANG_DOS_MULTILINGUAL 0x02

#define CURRENCY_DEC 4
#define CURRENCY_E10 10000.0

typedef struct {
    char    name[NAME_MAX_ + 2];
    char    type;               /* C M N F I L D B G T Y 0               */
    int     size;               /* size (widened for B, Y, T on load)    */
    int     dec;                /* digits after the decimal point        */
    long    pos;                /* offset in record                      */
    int     width;              /* bytes used in the record              */
    int     binflag;            /* binary C or M field                   */
    char   *value;              /* current value as text, 0-terminated   */
    size_t  len;                /* length of value                       */
    unsigned char *bin;         /* binary value (C, M, G)                */
    size_t  binlen;
} Field;

typedef struct IndexFile IndexFile;

/* one index: a CDX tag, the tag list of a CDX, or an IDX */
typedef struct {
    IndexFile *file;
    int64_t  hdr;               /* offset of its header                  */
    int64_t  root;
    int      compact;           /* CDX page format                       */
    int      key_len;
    int      flags;
    int      is_unique, has_for, descending;
    int      trail;             /* pad byte of the keys                  */
    char     name[NAME_MAX_ + 2];
    char     key_expr[EXPR_CAP], for_expr[EXPR_CAP];
} Index;

struct IndexFile {
    FILE    *fp;
    char     path[PATH_CAP];
    int      is_cdx;
    int64_t  free_head;         /* list of unused pages                  */
    Index    dir;               /* CDX: the list of tags                 */
    Index   *tag[MAX_TAGS];     /* CDX: the tags, IDX: only tag[0]       */
    int      ntags;
};

/* one page of an index in memory */
typedef struct {
    int64_t  off, left, right;
    int      attr;              /* 1 root, 2 leaf                        */
    int      n;
    unsigned char key[NODE_MAX][KEY_MAX];
    uint32_t rec[NODE_MAX];
    uint32_t child[NODE_MAX];
} Node;

/* a position in an index: the path from the root to a leaf */
typedef struct {
    int      depth;
    int64_t  off[DEPTH_MAX];
    int      pos[DEPTH_MAX];
} Cursor;

/* the result of an expression */
typedef struct {
    char     type;              /* C N I Y D T L                         */
    int      len, width;        /* C: length now and largest length      */
    double   num;               /* N D T L                               */
    int64_t  i;                 /* I, and Y scaled by 10000              */
    char     s[KEY_MAX + 16];
} Value;

typedef struct Dbf Dbf;

struct Dbf {
    Field    field[MAX_FIELDS];
    int      fcount;

    int64_t  reccount, recno;
    int      bof, eof, deleted;

    /* options, set them before dbf_use() / dbf_create() */
    int      dos_fox;           /* FoxPro 2.6 DOS instead of Visual FoxPro */
    int      binary_chars;      /* load C and M fields as binary           */
    int      read_only;
    int      language_driver;

    /* for expressions this file does not know, returns 1 if evaluated */
    int    (*custom_expr)(const Dbf *db, const char *expr,
                          const unsigned char *record, Value *result);
    unsigned char upper[256], lower[256];

    char     alias[256];        /* same as ALIAS() */
    char     order[32];         /* same as ORDER() */

    FILE    *fdbf, *ffpt;
    IndexFile *cdx;
    IndexFile *idx[MAX_IDX];
    int      nidx;
    Index   *ord;               /* controlling index, NULL = record order  */
    Cursor   cur;
    Index   *cur_of;            /* index the cursor belongs to             */
    int64_t  data_begin, record_size, fpt_block_size;
    int      has_memo;
    int      lower_ext;         /* file extension was given as ".dbf" */
    char     dbfname[PATH_CAP], fptname[PATH_CAP], cdxname[PATH_CAP];
};

/* ===================================================================== */
/*  low level                                                            */
/* ===================================================================== */

static void err_msg(const char *msg, const char *arg)
{
    fprintf(stderr, "foxdbf: %s%s%s\n", msg, arg ? " " : "", arg ? arg : "");
}

static void *xalloc(void *old, size_t n)
{
    void *p = realloc(old, n ? n : 1);
    if (!p) { err_msg("out of memory", NULL); exit(EXIT_FAILURE); }
    return p;
}

static void f_seek(FILE *f, int64_t pos)
{
    if (!f || pos < 0 || FSEEK(f, pos, SEEK_SET) != 0) err_msg("seek failed", NULL);
}

static int64_t f_size(FILE *f)
{
    int64_t here, size;
    if (!f) return 0;
    here = FTELL(f);
    FSEEK(f, 0, SEEK_END);
    size = FTELL(f);
    FSEEK(f, here, SEEK_SET);
    return size;
}

/* C streams need a positioning call between reading and writing */
static void f_read(FILE *f, void *buf, size_t n)
{
    size_t got = 0;
    if (f) { FSEEK(f, 0, SEEK_CUR); got = fread(buf, 1, n, f); }
    if (got < n) memset((char *)buf + got, 0, n - got);
}

static void f_write(FILE *f, const void *buf, size_t n)
{
    if (!f || !n) return;
    FSEEK(f, 0, SEEK_CUR);
    if (fwrite(buf, 1, n, f) != n) err_msg("write failed", NULL);
}

static int rd_byte(FILE *f)
{
    unsigned char c;
    f_read(f, &c, 1);
    return c;
}

/* little-endian number */
static int64_t rd_le(FILE *f, int n)
{
    unsigned char g[8];
    uint64_t r = 0;
    int i;
    f_read(f, g, (size_t)n);
    for (i = n - 1; i >= 0; i--) r = (r << 8) | g[i];
    return (int64_t)r;
}

/* big-endian number */
static int64_t rd_be(FILE *f, int n)
{
    unsigned char g[8];
    uint64_t r = 0;
    int i;
    f_read(f, g, (size_t)n);
    for (i = 0; i < n; i++) r = (r << 8) | g[i];
    return (int64_t)r;
}

/* little-endian index pointer, all 0xFF means -1 */
static int64_t rd_ptr(FILE *f)
{
    int64_t r = rd_le(f, 4);
    return r == (int64_t)0xFFFFFFFFu ? -1 : r;
}

static void wr_le(FILE *f, int n, int64_t numb)
{
    unsigned char g[8];
    uint64_t r = (uint64_t)numb;
    int i;
    for (i = 0; i < n; i++, r >>= 8) g[i] = (unsigned char)(r & 0xFF);
    f_write(f, g, (size_t)n);
}

static void wr_be(FILE *f, int n, int64_t numb)
{
    unsigned char g[8];
    uint64_t r = (uint64_t)numb;
    int i;
    for (i = n - 1; i >= 0; i--, r >>= 8) g[i] = (unsigned char)(r & 0xFF);
    f_write(f, g, (size_t)n);
}

static void wr_fill(FILE *f, int64_t n, int c)
{
    unsigned char block[256];
    memset(block, c, sizeof block);
    while (n > 0) {
        size_t k = n > (int64_t)sizeof block ? sizeof block : (size_t)n;
        f_write(f, block, k);
        n -= (int64_t)k;
    }
}

/* write exactly n bytes: the data, cut or padded with 'pad' */
static void wr_padded(FILE *f, size_t n, const void *data, size_t len, int pad)
{
    size_t k = len < n ? len : n;
    f_write(f, data, k);
    wr_fill(f, (int64_t)(n - k), pad);
}

static void copy_str(char *dst, size_t cap, const char *src)
{
    size_t n = strlen(src);
    if (n >= cap) n = cap - 1;
    memcpy(dst, src, n);
    dst[n] = 0;
}

/* true if the text has nothing but blanks or zero bytes */
static int is_blank(const char *s, size_t len)
{
    size_t i;
    for (i = 0; i < len; i++)
        if ((unsigned char)s[i] > ' ') return 0;
    return 1;
}

static int is_ci(const char *a, const char *b)
{
    for (; *a && *b; a++, b++)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
    return *a == *b;
}

/* ===================================================================== */
/*  dates                                                                */
/* ===================================================================== */

static int digits(const char *s, int n)
{
    int i, r = 0;
    for (i = 0; i < n; i++) {
        if (!isdigit((unsigned char)s[i])) return -1;
        r = r * 10 + (s[i] - '0');
    }
    return r;
}

static long julian_from_ymd(int y, int m, int d)
{
    return (1461L * (y + 4800 + (m - 14) / 12)) / 4 +
           (367L * (m - 2 - 12 * ((m - 14) / 12))) / 12 -
           (3L * ((y + 4900 + (m - 14) / 12) / 100)) / 4 +
           d - 32075;
}

/* "YYYYMMDD" to Julian day number, 0 if not a date */
static long date_to_julian(const char *s)
{
    int y, m, d;
    if (strlen(s) < 8) return 0;
    y = digits(s, 4); m = digits(s + 4, 2); d = digits(s + 6, 2);
    if (y < 0 || m < 0 || d < 0) return 0;
    return julian_from_ymd(y, m, d);
}

static void date_from_julian(long jd, int *y, int *m, int *d)
{
    int64_t l = (int64_t)jd + 68569;
    int64_t n = (4 * l) / 146097;
    int64_t i, j;
    l = l - (146097 * n + 3) / 4;
    i = (4000 * (l + 1)) / 1461001;
    l = l - (1461 * i) / 4 + 31;
    j = (80 * l) / 2447;
    *d = (int)(l - (2447 * j) / 80);
    l = j / 11;
    *m = (int)(j + 2 - 12 * l);
    *y = (int)(100 * (n - 49) + i + l);
}

/* DateTime text is "DD.MM.YYYY hh:mm:ss" */
static void datetime_to_str(long jd, long ms, char *out, size_t cap)
{
    int y, m, d;
    out[0] = 0;
    if (jd <= 0 && ms <= 0) return;
    date_from_julian(jd, &y, &m, &d);
    snprintf(out, cap, "%02d.%02d.%04d %02d:%02d:%02d", d, m, y,
             (int)((ms / 3600000) % 24), (int)((ms / 60000) % 60),
             (int)((ms / 1000) % 60));
}

static int datetime_parse(const char *s, long *jd, long *ms)
{
    int d, m, y, h, mi, se;
    *jd = 0; *ms = 0;
    if (strlen(s) < 19) return 0;
    d = digits(s, 2);       m = digits(s + 3, 2);   y = digits(s + 6, 4);
    h = digits(s + 11, 2);  mi = digits(s + 14, 2); se = digits(s + 17, 2);
    if (d < 0 || m < 0 || y < 0 || h < 0 || mi < 0 || se < 0) return 0;
    *jd = julian_from_ymd(y, m, d);
    *ms = 3600000L * h + 60000L * mi + 1000L * se + 1;
    return 1;
}

/* ===================================================================== */
/*  field values                                                         */
/* ===================================================================== */

static void field_assign(Field *y, const void *data, size_t n)
{
    char *p = (char *)xalloc(NULL, n + 1);
    if (n) memcpy(p, data, n);
    p[n] = 0;
    free(y->value);
    y->value = p;
    y->len = n;
}

/* bring the value to the field size */
static void field_fit(Field *y, int align_right, int pad, int stars_on_overflow)
{
    size_t size = (size_t)y->size, n = y->len;
    char *p;
    if (n == size) return;
    if (n > size && !stars_on_overflow) { y->value[size] = 0; y->len = size; return; }
    p = (char *)xalloc(NULL, size + 1);
    if (n > size) memset(p, '*', size);
    else {
        memset(p, pad, size);
        memcpy(p + (align_right ? size - n : 0), y->value, n);
    }
    p[size] = 0;
    free(y->value);
    y->value = p;
    y->len = size;
}

static void field_padl(Field *y)        /* numbers */
{
    size_t i;
    if (!strchr("NFBY", y->type)) return;
    for (i = 0; i < y->len; i++)
        if (y->value[i] == ',') y->value[i] = '.';
    field_fit(y, 1, ' ', 1);
}

static void field_padr(Field *y)
{
    if (strchr("MGI0", y->type)) return;
    if (strchr("NFBY", y->type)) field_padl(y);
    else field_fit(y, 0, strchr("CLD", y->type) ? ' ' : 0, 0);
}

static void field_set_binary(Field *y, const void *data, size_t n)
{
    unsigned char *p = (unsigned char *)xalloc(NULL, n);
    if (n) memcpy(p, data, n);
    free(y->bin);
    y->bin = p;
    y->binlen = n;
}

static void field_set_str(Field *y, const char *s)
{
    field_assign(y, s, strlen(s));
    free(y->bin); y->bin = NULL; y->binlen = 0;
    field_padr(y);
}

static void field_set_long(Field *y, int64_t v)
{
    char buf[320];
    snprintf(buf, sizeof buf, "%*lld", y->size, (long long)v);
    field_assign(y, buf, strlen(buf));
    field_padl(y);
}

static void field_set_double(Field *y, double v)
{
    char buf[512];
    snprintf(buf, sizeof buf, "%*.*f", y->size, y->dec, v);
    field_assign(y, buf, strlen(buf));
    field_padl(y);
}

static void field_set_bool(Field *y, int v) { field_set_str(y, v ? "T" : "F"); }

static int64_t field_long(const Field *y)
{
    if (!y->value || strchr(y->value, '*')) return 0;
    return (int64_t)strtoll(y->value, NULL, 10);
}

static double field_double(const Field *y)
{
    if (!y->value || strchr(y->value, '*')) return 0;
    return strtod(y->value, NULL);
}

static int field_bool(const Field *y) { return y->value && strcmp(y->value, "T") == 0; }

static uint64_t double_bits(double d)
{
    uint64_t b;
    memcpy(&b, &d, sizeof b);
    return b;
}

/* ===================================================================== */
/*  expressions of indexes                                               */
/* ===================================================================== */

typedef struct {
    const Dbf *db;
    const char *p;
    const unsigned char *rec;
    int64_t recno;
    int failed;
} Eval;

static void ev_or(Eval *e, Value *v);

static void ev_space(Eval *e) { while (isspace((unsigned char)*e->p)) e->p++; }

/* takes the token if it is next, letters are compared without case */
static int ev_take(Eval *e, const char *tok)
{
    size_t i;
    ev_space(e);
    for (i = 0; tok[i]; i++)
        if (toupper((unsigned char)e->p[i]) != tok[i]) return 0;
    e->p += i;
    return 1;
}

static void v_clear(Value *v, char type)
{
    v->type = type; v->len = v->width = 0; v->num = 0; v->i = 0; v->s[0] = 0;
}

static void v_str(Value *v, const void *s, int len, int width)
{
    char tmp[sizeof v->s];
    int max = (int)sizeof v->s - 1;
    if (len > max) len = max;
    if (width > max) width = max;
    if (len < 0) len = 0;
    memcpy(tmp, s, (size_t)len);
    v_clear(v, 'C');
    memcpy(v->s, tmp, (size_t)len);
    v->s[len] = 0;
    v->len = len;
    v->width = width < len ? len : width;
}

static void v_num(Value *v, char type, double n) { v_clear(v, type); v->num = n; }

static double v_number(const Value *v)
{
    if (v->type == 'I') return (double)v->i;
    if (v->type == 'Y') return (double)v->i / CURRENCY_E10;
    return v->num;
}

static int v_is_number(const Value *v) { return strchr("NIY", v->type) != NULL; }

static void ev_fail(Eval *e, Value *v) { e->failed = 1; v_num(v, 'N', 0); }

static uint64_t get_le(const unsigned char *p, int n)
{
    uint64_t r = 0;
    int i;
    for (i = n - 1; i >= 0; i--) r = (r << 8) | p[i];
    return r;
}

/* value of a field, taken from the record bytes */
static void ev_field(Eval *e, const Field *y, Value *v)
{
    const unsigned char *p = e->rec + y->pos;
    char buf[260];
    int n = y->width > 255 ? 255 : y->width;

    switch (y->type) {
    case 'C': v_str(v, p, n, n); break;
    case 'N': case 'F':
        memcpy(buf, p, (size_t)n); buf[n] = 0;
        v_num(v, 'N', strchr(buf, '*') ? 0 : strtod(buf, NULL));
        break;
    case 'D':
        memcpy(buf, p, (size_t)n); buf[n] = 0;
        v_num(v, 'D', (double)date_to_julian(buf));
        break;
    case 'T': {
        double jd = (double)get_le(p, 4);
        long secs = (long)((get_le(p + 4, 4) + 500) / 1000);
        v_num(v, 'T', jd + secs / 86400.0);
        break;
    }
    case 'L': v_num(v, 'L', *p == 'T' || *p == 't' || *p == 'Y' || *p == 'y'); break;
    case 'I': v_clear(v, 'I'); v->i = (int32_t)(uint32_t)get_le(p, 4); break;
    case 'Y': v_clear(v, 'Y'); v->i = (int64_t)get_le(p, 8); break;
    case 'B': {
        uint64_t bits = get_le(p, 8);
        double d;
        memcpy(&d, &bits, sizeof d);
        v_num(v, 'N', d);
        break;
    }
    default: ev_fail(e, v); break;          /* memo fields and others */
    }
}

static int v_empty(const Value *v)
{
    int i;
    if (v->type == 'C') {
        for (i = 0; i < v->len; i++)
            if ((unsigned char)v->s[i] > ' ') return 0;
        return 1;
    }
    return v_number(v) == 0;
}

static void ev_call(Eval *e, const char *name, Value *v)
{
    Value *a = (Value *)xalloc(NULL, 3 * sizeof *a);
    int n = 0, i;

    ev_space(e);
    if (*e->p != ')') {
        do {
            if (n == 3) { e->failed = 1; break; }
            ev_or(e, &a[n++]);
        } while (!e->failed && ev_take(e, ","));
    }
    if (!ev_take(e, ")")) e->failed = 1;
    v_num(v, 'N', 0);
    if (e->failed) { free(a); return; }

#define IS(s, lo, hi) (!strcmp(name, s) && n >= (lo) && n <= (hi))

    if ((IS("UPPER", 1, 1) || IS("LOWER", 1, 1)) && a[0].type == 'C') {
        const unsigned char *map = name[0] == 'U' ? e->db->upper : e->db->lower;
        *v = a[0];
        for (i = 0; i < v->len; i++) v->s[i] = (char)map[(unsigned char)v->s[i]];
    } else if ((IS("ALLTRIM", 1, 1) || IS("LTRIM", 1, 1) || IS("RTRIM", 1, 1) || IS("TRIM", 1, 1))
               && a[0].type == 'C') {
        int from = 0, to = a[0].len;
        if (name[0] == 'A' || name[0] == 'L') while (from < to && a[0].s[from] == ' ') from++;
        if (name[0] != 'L') while (to > from && a[0].s[to - 1] == ' ') to--;
        v_str(v, a[0].s + from, to - from, a[0].width);
    } else if ((IS("LEFT", 2, 2) || IS("RIGHT", 2, 2) || IS("SUBSTR", 2, 3))
               && a[0].type == 'C' && v_is_number(&a[1])) {
        int from = 0, want = (int)v_number(&a[1]), len;
        if (name[0] == 'S') {
            from = want - 1;
            want = n == 3 ? (int)v_number(&a[2]) : a[0].width - from;
        }
        if (from < 0) from = 0;
        if (want < 0) want = 0;
        if (name[0] == 'R') from = a[0].len > want ? a[0].len - want : 0;
        len = a[0].len - from;
        if (len > want) len = want;
        if (len < 0) len = 0;
        v_str(v, a[0].s + (len ? from : 0), len, want);
    } else if ((IS("PADL", 2, 3) || IS("PADR", 2, 3)) && a[0].type == 'C' && v_is_number(&a[1])) {
        int want = (int)v_number(&a[1]), len = a[0].len, pad = ' ';
        char out[sizeof a[0].s];
        if (n == 3 && a[2].type == 'C' && a[2].len) pad = (unsigned char)a[2].s[0];
        if (want < 0) want = 0;
        if (want > KEY_MAX) want = KEY_MAX;
        if (len > want) len = want;
        memset(out, pad, (size_t)want);
        memcpy(out + (name[3] == 'L' ? want - len : 0), a[0].s, (size_t)len);
        v_str(v, out, want, want);
    } else if (IS("STR", 1, 3) && v_is_number(&a[0])) {
        int len = n > 1 ? (int)v_number(&a[1]) : 10, dec = n > 2 ? (int)v_number(&a[2]) : 0;
        char out[512];
        if (len < 1) len = 1;
        if (len > KEY_MAX) len = KEY_MAX;
        if (dec < 0 || dec > 18) dec = 0;
        snprintf(out, sizeof out, "%*.*f", len, dec, v_number(&a[0]));
        if ((int)strlen(out) > len) memset(out, '*', (size_t)len);
        v_str(v, out, len, len);
    } else if (IS("VAL", 1, 1) && a[0].type == 'C') {
        v_num(v, 'N', strtod(a[0].s, NULL));
    } else if (IS("DTOS", 1, 1) && (a[0].type == 'D' || a[0].type == 'T')) {
        char out[48] = "        ";
        int y, m, d;
        if (a[0].num > 0) {
            date_from_julian((long)a[0].num, &y, &m, &d);
            snprintf(out, sizeof out, "%04d%02d%02d", y, m, d);
        }
        v_str(v, out, 8, 8);
    } else if ((IS("YEAR", 1, 1) || IS("MONTH", 1, 1) || IS("DAY", 1, 1))
               && (a[0].type == 'D' || a[0].type == 'T')) {
        int y = 0, m = 0, d = 0;
        if (a[0].num > 0) date_from_julian((long)a[0].num, &y, &m, &d);
        v_num(v, 'N', name[0] == 'Y' ? y : name[0] == 'M' ? m : d);
    } else if (IS("EMPTY", 1, 1)) {
        v_num(v, 'L', v_empty(&a[0]));
    } else if (IS("IIF", 3, 3) && a[0].type == 'L' && a[1].type == a[2].type) {
        int w = a[1].width > a[2].width ? a[1].width : a[2].width;
        *v = a[0].num != 0 ? a[1] : a[2];
        v->width = w;
    } else if (IS("DELETED", 0, 0)) {
        v_num(v, 'L', e->rec[0] == '*');
    } else if (IS("RECNO", 0, 0)) {
        v_num(v, 'N', (double)e->recno);
    } else ev_fail(e, v);
#undef IS
    free(a);
}

static void ev_primary(Eval *e, Value *v)
{
    char name[64];
    int n = 0, i;
    char c;

    ev_space(e);
    c = *e->p;

    if (ev_take(e, "(")) {
        ev_or(e, v);
        if (!ev_take(e, ")")) e->failed = 1;
    } else if (c == '"' || c == '\'' || c == '[') {
        char close = c == '[' ? ']' : c;
        const char *s = ++e->p;
        while (*e->p && *e->p != close) e->p++;
        v_str(v, s, (int)(e->p - s), (int)(e->p - s));
        if (*e->p) e->p++; else e->failed = 1;
    } else if (ev_take(e, ".T.")) v_num(v, 'L', 1);
    else if (ev_take(e, ".F.")) v_num(v, 'L', 0);
    else if (isdigit((unsigned char)c) || c == '.') {
        char *end;
        v_num(v, 'N', strtod(e->p, &end));
        if (end == e->p) e->failed = 1;
        e->p = end;
    } else if (isalpha((unsigned char)c) || c == '_') {
        for (;;) {
            n = 0;
            while (isalnum((unsigned char)*e->p) || *e->p == '_') {
                if (n < (int)sizeof name - 1) name[n++] = (char)toupper((unsigned char)*e->p);
                e->p++;
            }
            name[n] = 0;
            /* skip "alias." and "alias->" */
            if (e->p[0] == '.' && (isalpha((unsigned char)e->p[1]) || e->p[1] == '_') &&
                !(e->p[2] == '.' || (e->p[1] && e->p[2] && e->p[3] == '.' ))) { e->p++; continue; }
            if (e->p[0] == '-' && e->p[1] == '>') { e->p += 2; ev_space(e); continue; }
            break;
        }
        if (ev_take(e, "(")) { ev_call(e, name, v); return; }
        for (i = 0; i < e->db->fcount; i++)
            if (is_ci(name, e->db->field[i].name)) { ev_field(e, &e->db->field[i], v); return; }
        ev_fail(e, v);
    } else ev_fail(e, v);
}

static void ev_unary(Eval *e, Value *v)
{
    if (ev_take(e, "-")) {
        ev_unary(e, v);
        if (v_is_number(v)) v_num(v, 'N', -v_number(v)); else e->failed = 1;
    } else ev_primary(e, v);
}

static void ev_mul(Eval *e, Value *v)
{
    Value *b = NULL;
    ev_unary(e, v);
    while (!e->failed) {
        int div;
        if (ev_take(e, "*")) div = 0;
        else if (ev_take(e, "/")) div = 1;
        else break;
        if (!b) b = (Value *)xalloc(NULL, sizeof *b);
        ev_unary(e, b);
        if (!v_is_number(v) || !v_is_number(b)) { e->failed = 1; break; }
        if (div) v_num(v, 'N', v_number(b) != 0 ? v_number(v) / v_number(b) : 0);
        else v_num(v, 'N', v_number(v) * v_number(b));
    }
    free(b);
}

static void ev_add(Eval *e, Value *v)
{
    Value *b = NULL;
    ev_mul(e, v);
    while (!e->failed) {
        int minus;
        if (e->p[0] == '-' && e->p[1] == '>') break;
        if (ev_take(e, "+")) minus = 0;
        else if (ev_take(e, "-")) minus = 1;
        else break;
        if (!b) b = (Value *)xalloc(NULL, sizeof *b);
        ev_mul(e, b);
        if (v->type == 'C' && b->type == 'C') {
            char out[2 * sizeof v->s];
            int len = v->len, spaces = 0;
            if (minus)              /* trailing blanks go to the end */
                while (len && v->s[len - 1] == ' ') { len--; spaces++; }
            memcpy(out, v->s, (size_t)len);
            memcpy(out + len, b->s, (size_t)b->len);
            memset(out + len + b->len, ' ', (size_t)spaces);
            v_str(v, out, len + b->len + spaces, v->width + b->width);
        } else if (v_is_number(v) && v_is_number(b)) {
            v_num(v, 'N', minus ? v_number(v) - v_number(b) : v_number(v) + v_number(b));
        } else if ((v->type == 'D' || v->type == 'T') && v_is_number(b)) {
            double days = v->type == 'T' ? v_number(b) / 86400.0 : v_number(b);
            v_num(v, v->type, minus ? v->num - days : v->num + days);
        } else e->failed = 1;
    }
    free(b);
}

static void ev_compare(Eval *e, Value *v)
{
    static const char *ops[] = { "==", "<=", ">=", "<>", "!=", "=", "#", "<", ">" };
    Value *b;
    int op, r, res;

    ev_add(e, v);
    if (e->failed) return;
    for (op = 0; op < 9; op++)
        if (ev_take(e, ops[op])) break;
    if (op == 9) return;

    b = (Value *)xalloc(NULL, sizeof *b);
    ev_add(e, b);
    if (v->type == 'C' && b->type == 'C') {
        /* as SET EXACT OFF: compared up to the length of the right side */
        int n = v->len < b->len ? v->len : b->len;
        r = memcmp(v->s, b->s, (size_t)n);
        if (!r && v->len < b->len) r = -1;
        if (!r && op == 0 && v->len > b->len) r = 1;
    } else {
        double x = v_number(v), y = v_number(b);
        if (v->type == 'C' || b->type == 'C') e->failed = 1;
        r = (x > y) - (x < y);
    }
    free(b);
    switch (op) {
    case 0: case 5: res = r == 0; break;
    case 1: res = r <= 0; break;
    case 2: res = r >= 0; break;
    case 7: res = r < 0; break;
    case 8: res = r > 0; break;
    default: res = r != 0; break;
    }
    v_num(v, 'L', res);
}

static void ev_not(Eval *e, Value *v)
{
    ev_space(e);
    if (ev_take(e, ".NOT.") || (e->p[0] == '!' && e->p[1] != '=' && ev_take(e, "!"))) {
        ev_not(e, v);
        if (v->type != 'L') e->failed = 1;
        v_num(v, 'L', v->num == 0);
    } else ev_compare(e, v);
}

static void ev_and(Eval *e, Value *v)
{
    ev_not(e, v);
    while (!e->failed && ev_take(e, ".AND.")) {
        Value *b = (Value *)xalloc(NULL, sizeof *b);
        ev_not(e, b);
        if (v->type != 'L' || b->type != 'L') e->failed = 1;
        v_num(v, 'L', v->num != 0 && b->num != 0);
        free(b);
    }
}

static void ev_or(Eval *e, Value *v)
{
    ev_and(e, v);
    while (!e->failed && ev_take(e, ".OR.")) {
        Value *b = (Value *)xalloc(NULL, sizeof *b);
        ev_and(e, b);
        if (v->type != 'L' || b->type != 'L') e->failed = 1;
        v_num(v, 'L', v->num != 0 || b->num != 0);
        free(b);
    }
}

static int evaluate(const Dbf *db, const char *expr, const unsigned char *rec,
                    int64_t recno, Value *v)
{
    Eval e;
    e.db = db; e.p = expr; e.rec = rec; e.recno = recno; e.failed = 0;
    ev_or(&e, v);
    ev_space(&e);
    if (!e.failed && !*e.p) return 1;
    if (db->custom_expr) {
        v_clear(v, 'N');
        if (db->custom_expr(db, expr, rec, v)) return 1;
    }
    return 0;
}

/* length of the key which an expression result makes */
static int value_key_len(const Value *v)
{
    switch (v->type) {
    case 'C': return v->width;
    case 'I': return 4;
    case 'L': return 1;
    default:  return 8;
    }
}

static void put_be(unsigned char *p, uint64_t v, int n)
{
    int i;
    for (i = n - 1; i >= 0; i--, v >>= 8) p[i] = (unsigned char)(v & 0xFF);
}

/* doubles are stored so that they compare as bytes, left to right */
static void key_double(unsigned char *key, double d)
{
    uint64_t b;
    if (d == 0) d = 0;                  /* no negative zero */
    b = double_bits(d);
    if (b >> 63) b = ~b; else b |= (uint64_t)1 << 63;
    put_be(key, b, 8);
}

static int value_to_key(const Value *v, int key_len, unsigned char *key)
{
    if (v->type == 'C') {
        if (v->width != key_len) return 0;
        memset(key, ' ', (size_t)key_len);
        memcpy(key, v->s, (size_t)(v->len < key_len ? v->len : key_len));
        return 1;
    }
    if (v->type == 'L') {
        if (key_len != 1) return 0;
        key[0] = v->num != 0 ? 'T' : 'F';
        return 1;
    }
    if (v->type == 'I' && key_len == 4) {
        put_be(key, (uint32_t)v->i ^ 0x80000000u, 4);
        return 1;
    }
    if (key_len != 8) return 0;
    if (v->type == 'Y') put_be(key, (uint64_t)v->i ^ ((uint64_t)1 << 63), 8);
    else key_double(key, v_number(v));
    return 1;
}

/* a record with all fields empty */
static void make_blank(const Dbf *db, unsigned char *rec)
{
    int i;
    memset(rec, 0, (size_t)db->record_size);
    rec[0] = ' ';
    for (i = 0; i < db->fcount; i++) {
        const Field *y = &db->field[i];
        if (strchr("CNFDL", y->type) || (db->dos_fox && strchr("MG", y->type)))
            memset(rec + y->pos, ' ', (size_t)y->width);
    }
}

/* key of a record: 1 = it belongs to the index, 0 = left out by FOR,
   -1 = the expression can not be evaluated */
static int index_entry(const Dbf *db, const Index *x, const unsigned char *rec,
                       int64_t recno, unsigned char *key)
{
    Value *v = (Value *)xalloc(NULL, sizeof *v);
    int r = -1;

    memset(key, 0, KEY_MAX);
    if (evaluate(db, x->key_expr, rec, recno, v) && value_to_key(v, x->key_len, key)) {
        r = 1;
        if (x->has_for && x->for_expr[0]) {
            if (!evaluate(db, x->for_expr, rec, recno, v) || v->type != 'L') r = -1;
            else r = v->num != 0;
        }
    }
    free(v);
    return r;
}

static int index_usable(const Dbf *db, const Index *x)
{
    unsigned char key[KEY_MAX], *rec = (unsigned char *)xalloc(NULL, (size_t)db->record_size);
    int ok;
    make_blank(db, rec);
    ok = index_entry(db, x, rec, 1, key) >= 0;
    free(rec);
    return ok;
}

/* ===================================================================== */
/*  index trees (IDX and CDX)                                            */
/* ===================================================================== */

/*
 * A page has 512 bytes. A branch page holds for every child the largest
 * key (and in CDX its record number) of that child. Leaves of a CDX are
 * compressed, leaves of a not compact IDX are plain.
 */

static uint32_t get_be32(const unsigned char *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static void put_le(unsigned char *p, uint64_t v, int n)
{
    int i;
    for (i = 0; i < n; i++, v >>= 8) p[i] = (unsigned char)(v & 0xFF);
}

static int64_t get_ptr(const unsigned char *p)
{
    uint32_t v = (uint32_t)get_le(p, 4);
    return v == 0xFFFFFFFFu ? -1 : (int64_t)v;
}

static Node *node_new(void)
{
    Node *p = (Node *)xalloc(NULL, sizeof *p);
    p->off = 0; p->left = p->right = -1; p->attr = 0; p->n = 0;
    return p;
}

static int is_leaf(const Node *p) { return (p->attr & 2) != 0; }

static int leaf_decode(const Index *x, const unsigned char *b, Node *p)
{
    uint32_t mRN = (uint32_t)get_le(b + 14, 4);
    int mDC = b[18], mTC = b[19], cRN = b[20], cDC = b[21], kBy = b[23];
    const unsigned char *d = b + 24;
    int i, src = 488;

    if (p->n && (kBy < 1 || kBy > 8 || cRN + cDC > 63 || p->n * kBy > 488)) return 0;

    for (i = 0; i < p->n; i++) {
        uint64_t v = get_le(d + i * kBy, kBy);
        int dup = i ? (int)((v >> cRN) & (unsigned)mDC) : 0;
        int trl = (int)((v >> (cRN + cDC)) & (unsigned)mTC);
        int nwb = x->key_len - dup - trl;

        if (nwb < 0 || src - nwb < p->n * kBy) return 0;
        src -= nwb;
        memset(p->key[i], 0, KEY_MAX);
        if (dup) memcpy(p->key[i], p->key[i - 1], (size_t)dup);
        memcpy(p->key[i] + dup, d + src, (size_t)nwb);
        memset(p->key[i] + dup + nwb, x->trail, (size_t)trl);
        p->rec[i] = (uint32_t)v & mRN;
        p->child[i] = 0;
    }
    return 1;
}

static int bit_length(uint32_t v)
{
    int n = 0;
    for (; v; v >>= 1) n++;
    return n ? n : 1;
}

/* compresses keys [from, from+count) into a page, returns 0 if too big */
static int leaf_encode(const Index *x, const Node *p, int from, int count, unsigned char *b)
{
    int dbits = bit_length((uint32_t)x->key_len);
    int rbits, bytes, i, dst = 488, used = 0, prev_core = 0;
    uint32_t top = 1, mRN;

    for (i = from; i < from + count; i++)
        if (p->rec[i] > top) top = p->rec[i];

    bytes = (bit_length(top) + 2 * dbits + 7) / 8;
    if (bytes < 3) bytes = 3;
    rbits = 8 * bytes - 2 * dbits;
    mRN = rbits >= 32 ? 0xFFFFFFFFu : (((uint32_t)1 << rbits) - 1);

    for (i = 0; i < count; i++) {
        const unsigned char *key = p->key[from + i];
        int core = x->key_len, dup = 0, nwb;

        while (core && key[core - 1] == (unsigned char)x->trail) core--;
        if (i)
            while (dup < core && dup < prev_core && key[dup] == p->key[from + i - 1][dup]) dup++;
        nwb = core - dup;
        used += bytes + nwb;
        if (used > 488) return 0;
        prev_core = core;
        if (b) {
            uint64_t v = (uint64_t)p->rec[from + i]
                       | ((uint64_t)dup << rbits)
                       | ((uint64_t)(x->key_len - core) << (rbits + dbits));
            dst -= nwb;
            memcpy(b + 24 + dst, key + dup, (size_t)nwb);
            put_le(b + 24 + i * bytes, v, bytes);
        }
    }
    if (b) {
        put_le(b + 12, (uint64_t)(488 - used), 2);
        put_le(b + 14, mRN, 4);
        b[18] = (unsigned char)((1 << dbits) - 1);
        b[19] = b[18];
        b[20] = (unsigned char)rbits;
        b[21] = (unsigned char)dbits;
        b[22] = (unsigned char)dbits;
        b[23] = (unsigned char)bytes;
    }
    return 1;
}

/* can the page hold the keys [from, from+count) ? */
static int node_fits(const Index *x, const Node *p, int from, int count)
{
    if (x->compact && is_leaf(p)) return leaf_encode(x, p, from, count, NULL);
    return count <= 500 / (x->key_len + (x->compact ? 8 : 4));
}

static int node_read(const Index *x, int64_t off, Node *p)
{
    unsigned char b[512];
    int i, step;

    p->off = off; p->n = 0; p->attr = 2; p->left = p->right = -1;
    if (off <= 0 || off + 512 > f_size(x->file->fp)) { err_msg("bad page pointer in", x->file->path); return 0; }
    f_seek(x->file->fp, off);
    f_read(x->file->fp, b, sizeof b);

    p->attr = (int)get_le(b, 2);
    p->n = (int)get_le(b + 2, 2);
    p->left = get_ptr(b + 4);
    p->right = get_ptr(b + 8);

    if (p->n < 0 || p->n >= NODE_MAX - 2) goto bad;
    if (x->compact && is_leaf(p)) {
        if (!leaf_decode(x, b, p)) goto bad;
        return 1;
    }
    step = x->key_len + (x->compact ? 8 : 4);
    if (p->n * step > 500) goto bad;
    for (i = 0; i < p->n; i++) {
        const unsigned char *e = b + 12 + i * step;
        memset(p->key[i], 0, KEY_MAX);
        memcpy(p->key[i], e, (size_t)x->key_len);
        p->rec[i] = get_be32(e + x->key_len);
        p->child[i] = x->compact ? get_be32(e + x->key_len + 4) : p->rec[i];
    }
    return 1;
bad:
    err_msg("damaged page in", x->file->path);
    p->n = 0; p->attr = 2;
    return 0;
}

static void node_write(const Index *x, const Node *p)
{
    unsigned char b[512];
    int i, step = x->key_len + (x->compact ? 8 : 4);

    memset(b, 0, sizeof b);
    put_le(b, (uint64_t)p->attr, 2);
    put_le(b + 2, (uint64_t)p->n, 2);
    put_le(b + 4, (uint64_t)p->left, 4);
    put_le(b + 8, (uint64_t)p->right, 4);
    if (x->compact && is_leaf(p)) leaf_encode(x, p, 0, p->n, b);
    else for (i = 0; i < p->n; i++) {
        unsigned char *e = b + 12 + i * step;
        memcpy(e, p->key[i], (size_t)x->key_len);
        if (x->compact) {
            put_be(e + x->key_len, p->rec[i], 4);
            put_be(e + x->key_len + 4, p->child[i], 4);
        } else put_be(e + x->key_len, is_leaf(p) ? p->rec[i] : p->child[i], 4);
    }
    f_seek(x->file->fp, p->off);
    f_write(x->file->fp, b, sizeof b);
}

static void write_u32(IndexFile *f, int64_t at, int64_t v)
{
    f_seek(f->fp, at);
    wr_le(f->fp, 4, v);
}

static void set_root(Index *x, int64_t root)
{
    x->root = root;
    write_u32(x->file, x->hdr, root);
}

/* bytes of new zeros at the end of the file, on a 512 border */
static int64_t file_grow(IndexFile *f, int bytes)
{
    int64_t size = f_size(f->fp), off = (size + 511) / 512 * 512;
    f_seek(f->fp, size);
    wr_fill(f->fp, off + bytes - size, 0);
    if (!f->is_cdx && !f->tag[0]->compact) write_u32(f, 8, off + bytes);
    return off;
}

static int64_t page_alloc(IndexFile *f)
{
    int64_t off = f->free_head;
    if (off > 0 && off % 512 == 0 && off + 512 <= f_size(f->fp)) {
        f_seek(f->fp, off);
        f->free_head = rd_ptr(f->fp);
        write_u32(f, 4, f->free_head);
        return off;
    }
    return file_grow(f, 512);
}

static void page_free(IndexFile *f, int64_t off)
{
    f_seek(f->fp, off);
    wr_le(f->fp, 4, f->free_head);
    wr_fill(f->fp, 508, 0);
    f->free_head = off;
    write_u32(f, 4, off);
}

static int entry_cmp(const Index *x, const Node *p, int i, const unsigned char *key, uint32_t rec)
{
    int r = memcmp(p->key[i], key, (size_t)x->key_len);
    if (r) return r < 0 ? -1 : 1;
    return (p->rec[i] > rec) - (p->rec[i] < rec);
}

/* from page 'off' at 'level' down to a leaf, along one edge of the tree */
static int cur_down(const Index *x, Cursor *c, int level, int64_t off, int last, Node *p)
{
    for (; level < DEPTH_MAX; level++) {
        if (!node_read(x, off, p)) return 0;
        c->off[level] = off;
        c->pos[level] = last ? p->n - 1 : 0;
        if (is_leaf(p)) { c->depth = level + 1; return 1; }
        if (!p->n) return 0;
        off = p->child[c->pos[level]];
    }
    return 0;
}

/* the leaf and place where (key, rec) is or would be */
static int cur_locate(const Index *x, const unsigned char *key, uint32_t rec, Cursor *c, Node *p)
{
    int64_t off = x->root;
    int level, i;

    for (level = 0; level < DEPTH_MAX; level++) {
        if (!node_read(x, off, p)) return 0;
        c->off[level] = off;
        if (is_leaf(p)) {
            for (i = 0; i < p->n && entry_cmp(x, p, i, key, rec) < 0; i++) {}
            c->pos[level] = i;
            c->depth = level + 1;
            return 1;
        }
        if (!p->n) return 0;
        for (i = 0; i < p->n - 1; i++) {
            /* branch pages of an IDX have no record numbers */
            int r = x->compact ? entry_cmp(x, p, i, key, rec)
                               : memcmp(p->key[i], key, (size_t)x->key_len);
            if (r >= 0) break;
        }
        c->pos[level] = i;
        off = p->child[i];
    }
    return 0;
}

/* one key forward (d = 1) or back (d = -1), 0 at the end */
static int cur_step(const Index *x, Cursor *c, int d, Node *p)
{
    Cursor t = *c;
    int level = t.depth - 1, hops;

    if (!node_read(x, t.off[level], p)) return 0;
    for (hops = 0; hops < 1000000; hops++) {
        t.pos[level] += d;
        if (t.pos[level] >= 0 && t.pos[level] < p->n) {
            if (level == t.depth - 1) { *c = t; return 1; }
            if (!cur_down(x, &t, level + 1, p->child[t.pos[level]], d < 0, p)) return 0;
            level = t.depth - 1;
            if (p->n) { *c = t; return 1; }
        } else {
            if (level == 0) return 0;
            if (!node_read(x, t.off[--level], p)) return 0;
        }
    }
    return 0;
}

/* first or last key, 0 if the index is empty */
static int cur_edge(const Index *x, Cursor *c, int last, Node *p)
{
    if (!cur_down(x, c, 0, x->root, last, p)) return 0;
    if (p->n) return 1;
    return cur_step(x, c, last ? -1 : 1, p);
}

/* the first key >= (key, rec), 0 if all are smaller */
static int cur_lower(const Index *x, const unsigned char *key, uint32_t rec, Cursor *c, Node *p)
{
    int level;
    if (!cur_locate(x, key, rec, c, p)) return 0;
    level = c->depth - 1;
    if (c->pos[level] < p->n) return 1;
    c->pos[level] = p->n - 1;
    if (cur_step(x, c, 1, p)) return 1;
    if (!node_read(x, c->off[level], p)) return 0;
    c->pos[level] = p->n;           /* behind the last key */
    return 0;
}

static int cur_read(const Index *x, const Cursor *c, Node *p)
{
    if (c->depth < 1 || !node_read(x, c->off[c->depth - 1], p)) return 0;
    return c->pos[c->depth - 1] >= 0 && c->pos[c->depth - 1] < p->n;
}

static void entry_copy(Node *to, int i, const Node *from, int j)
{
    memcpy(to->key[i], from->key[j], KEY_MAX);
    to->rec[i] = from->rec[j];
    to->child[i] = from->child[j];
}

static void entry_insert(Node *p, int at)
{
    int i;
    for (i = p->n; i > at; i--) entry_copy(p, i, p, i - 1);
    p->n++;
}

static void entry_remove(Node *p, int at)
{
    int i;
    for (i = at; i < p->n - 1; i++) entry_copy(p, i, p, i + 1);
    p->n--;
}

/* writes a changed page, splits it if it got too big */
static void tree_store(Index *x, Cursor *c, int level, Node *p)
{
    Node *par, *q, *top;
    int k, i, pi;

    if (node_fits(x, p, 0, p->n)) {
        node_write(x, p);
        if (level == 0 || !p->n) return;
        par = node_new();
        pi = c->pos[level - 1];
        if (node_read(x, c->off[level - 1], par) && pi < par->n &&
            entry_cmp(x, par, pi, p->key[p->n - 1], p->rec[p->n - 1]) != 0) {
            memcpy(par->key[pi], p->key[p->n - 1], KEY_MAX);
            par->rec[pi] = p->rec[p->n - 1];
            tree_store(x, c, level - 1, par);
        }
        free(par);
        return;
    }

    /* keys added at the right edge leave the left page full */
    k = (p->right < 0 && c->pos[level] >= p->n - 2) ? p->n - 1 : p->n / 2;
    while (k > 1 && !node_fits(x, p, 0, k)) k--;
    while (k < p->n - 1 && !node_fits(x, p, k, p->n - k)) k++;

    q = node_new();
    q->off = page_alloc(x->file);
    q->attr = p->attr & ~1;
    for (i = k; i < p->n; i++) entry_copy(q, i - k, p, i);
    q->n = p->n - k;
    q->left = p->off;
    q->right = p->right;
    p->n = k;
    p->right = q->off;
    p->attr &= ~1;
    node_write(x, p);
    node_write(x, q);
    if (q->right > 0) write_u32(x->file, q->right + 4, q->off);

    if (level == 0) {                   /* a new root above both */
        top = node_new();
        top->off = page_alloc(x->file);
        top->attr = 1;
        top->n = 2;
        entry_copy(top, 0, p, p->n - 1); top->child[0] = (uint32_t)p->off;
        entry_copy(top, 1, q, q->n - 1); top->child[1] = (uint32_t)q->off;
        node_write(x, top);
        set_root(x, top->off);
        free(top);
    } else {
        par = node_new();
        pi = c->pos[level - 1];
        if (node_read(x, c->off[level - 1], par)) {
            entry_copy(par, pi, p, p->n - 1); par->child[pi] = (uint32_t)p->off;
            entry_insert(par, pi + 1);
            entry_copy(par, pi + 1, q, q->n - 1); par->child[pi + 1] = (uint32_t)q->off;
            tree_store(x, c, level - 1, par);
        }
        free(par);
    }
    free(q);
}

/* takes an empty page out of the tree */
static void tree_unlink(Index *x, Cursor *c, int level, const Node *p)
{
    Node *par = node_new();
    int pi = c->pos[level - 1];

    if (p->left > 0) write_u32(x->file, p->left + 8, p->right);
    if (p->right > 0) write_u32(x->file, p->right + 4, p->left);
    page_free(x->file, p->off);

    if (node_read(x, c->off[level - 1], par) && pi < par->n) {
        entry_remove(par, pi);
        if (!par->n) {
            if (level == 1) {           /* the tree is empty now */
                par->attr = 3; par->left = par->right = -1;
                node_write(x, par);
            } else tree_unlink(x, c, level - 1, par);
        } else if (pi == par->n) {
            c->pos[level - 1] = pi - 1;
            tree_store(x, c, level - 1, par);
        } else node_write(x, par);
    }
    free(par);
}

static void tree_insert(Index *x, const unsigned char *key, uint32_t rec)
{
    Cursor c;
    Node *p = node_new();
    int level, pos;

    cur_lower(x, key, rec, &c, p);
    level = c.depth - 1;
    if (node_read(x, c.off[level], p)) {
        pos = c.pos[level];
        if (pos > p->n) pos = p->n;
        entry_insert(p, pos);
        memcpy(p->key[pos], key, KEY_MAX);
        p->rec[pos] = rec;
        p->child[pos] = 0;
        c.pos[level] = pos;
        tree_store(x, &c, level, p);
    }
    free(p);
}

static int tree_delete(Index *x, const unsigned char *key, uint32_t rec)
{
    Cursor c;
    Node *p = node_new(), *q;
    int level, pos, found = 0;

    if (cur_lower(x, key, rec, &c, p) && cur_read(x, &c, p) &&
        entry_cmp(x, p, c.pos[c.depth - 1], key, rec) == 0) {
        found = 1;
        level = c.depth - 1;
        pos = c.pos[level];
        entry_remove(p, pos);
        if (!p->n && level > 0) tree_unlink(x, &c, level, p);
        else {
            if (pos == p->n && pos > 0) c.pos[level] = pos - 1;
            tree_store(x, &c, level, p);
        }
        /* a root with one child is not needed */
        q = node_new();
        while (node_read(x, x->root, p) && !is_leaf(p) && p->n == 1 &&
               node_read(x, p->child[0], q)) {
            q->attr |= 1;
            node_write(x, q);
            set_root(x, q->off);
            page_free(x->file, p->off);
        }
        free(q);
    }
    free(p);
    return found;
}

/* is there any record with this key? */
static int tree_has_key(const Index *x, const unsigned char *key)
{
    Cursor c;
    Node *p = node_new();
    int r = cur_lower(x, key, 0, &c, p) && cur_read(x, &c, p) &&
            memcmp(p->key[c.pos[c.depth - 1]], key, (size_t)x->key_len) == 0;
    free(p);
    return r;
}

/* finds the key of a record number by reading all of the index */
static int cur_scan(const Index *x, uint32_t rec, Cursor *c, Node *p)
{
    int ok;
    for (ok = cur_edge(x, c, 0, p); ok; ok = cur_step(x, c, 1, p))
        if (cur_read(x, c, p) && p->rec[c->pos[c->depth - 1]] == rec) return 1;
    return 0;
}

/*
 * Builds the tree of a new index from sorted entries. An entry is the key
 * followed by the record number (4 bytes, big-endian).
 */
static void tree_build(Index *x, const unsigned char *entries, size_t count)
{
    size_t stride = (size_t)x->key_len + 4, i, nup;
    unsigned char *up = NULL, *next;
    uint32_t *child = NULL, *next_child;
    Node *p = node_new();
    int leaf = 1;

    for (;;) {
        size_t cap = count ? count : 1;
        next = (unsigned char *)xalloc(NULL, cap * stride);
        next_child = (uint32_t *)xalloc(NULL, cap * sizeof *next_child);
        nup = 0; i = 0;
        p->off = page_alloc(x->file);
        p->left = -1;

        for (;;) {
            p->attr = leaf ? 2 : 0;
            p->right = -1;
            p->n = 0;
            while (i < count && p->n < NODE_MAX - 2) {
                const unsigned char *e = entries + i * stride;
                memset(p->key[p->n], 0, KEY_MAX);
                memcpy(p->key[p->n], e, (size_t)x->key_len);
                p->rec[p->n] = get_be32(e + x->key_len);
                p->child[p->n] = child ? child[i] : 0;
                if (p->n && !node_fits(x, p, 0, p->n + 1)) break;
                p->n++; i++;
            }
            if (i < count) p->right = page_alloc(x->file);
            else if (!nup) p->attr |= 1;
            node_write(x, p);
            if (p->n) {
                memcpy(next + nup * stride, p->key[p->n - 1], (size_t)x->key_len);
                put_be(next + nup * stride + x->key_len, p->rec[p->n - 1], 4);
            }
            next_child[nup++] = (uint32_t)p->off;
            if (i >= count) break;
            p->left = p->off;
            p->off = p->right;
        }

        free(up); free(child);
        up = next; child = next_child;
        entries = up; count = nup;
        leaf = 0;
        if (nup == 1) break;
    }
    set_root(x, child[0]);
    free(up); free(child);
    free(p);
}

/* ===================================================================== */
/*  index files                                                          */
/* ===================================================================== */

static void index_write_header(Index *x)
{
    unsigned char b[1024];
    int size = x->compact ? 1024 : 512;
    size_t k = strlen(x->key_expr), f = x->has_for ? strlen(x->for_expr) : 0;

    memset(b, 0, sizeof b);
    put_le(b, (uint64_t)x->root, 4);
    put_le(b + 4, (uint64_t)x->file->free_head, 4);
    put_le(b + 12, (uint64_t)x->key_len, 2);
    b[14] = (unsigned char)x->flags;
    b[15] = 1;
    if (x->compact) {
        if (k > 510) k = 510;
        if (k + f > 510) f = 510 - k;
        put_le(b + 502, x->descending ? 1 : 0, 2);
        put_le(b + 504, k + 1, 2);          /* FOR position    */
        put_le(b + 506, f + 1, 2);          /* FOR length      */
        put_le(b + 510, k + 1, 2);          /* key length      */
        memcpy(b + 512, x->key_expr, k);
        memcpy(b + 512 + k + 1, x->for_expr, f);
    } else {
        put_le(b + 8, (uint64_t)f_size(x->file->fp), 4);
        memcpy(b + 16, x->key_expr, k > 219 ? 219 : k);
        memcpy(b + 236, x->for_expr, f > 219 ? 219 : f);
    }
    f_seek(x->file->fp, x->hdr);
    f_write(x->file->fp, b, (size_t)size);
}

static void trimmed_copy(char *out, size_t cap, const unsigned char *src, size_t n)
{
    size_t i;
    if (n >= cap) n = cap - 1;
    for (i = 0; i < n && src[i]; i++) out[i] = (char)src[i];
    while (i && out[i - 1] == ' ') i--;
    out[i] = 0;
}

static int index_read_header(Index *x)
{
    unsigned char b[1024];

    memset(b, 0, sizeof b);
    f_seek(x->file->fp, x->hdr);
    f_read(x->file->fp, b, sizeof b);
    x->root = get_ptr(b);
    x->key_len = (int)get_le(b + 12, 2);
    x->flags = b[14];
    x->compact = (x->flags & 0x20) != 0;
    x->is_unique = (x->flags & 1) != 0;
    x->has_for = (x->flags & 8) != 0;
    if (x->compact) {
        unsigned fpos = (unsigned)get_le(b + 504, 2), flen = (unsigned)get_le(b + 506, 2);
        unsigned kpos = (unsigned)get_le(b + 508, 2), klen = (unsigned)get_le(b + 510, 2);
        x->descending = get_le(b + 502, 2) != 0;
        if (kpos + klen <= 512) trimmed_copy(x->key_expr, EXPR_CAP, b + 512 + kpos, klen);
        if (fpos + flen <= 512) trimmed_copy(x->for_expr, EXPR_CAP, b + 512 + fpos, flen);
    } else {
        trimmed_copy(x->key_expr, EXPR_CAP, b + 16, 220);
        trimmed_copy(x->for_expr, EXPR_CAP, b + 236, 220);
    }
    return x->root > 0 && x->key_len > 0 &&
           x->key_len <= (x->compact ? KEY_MAX : IDX_KEY_MAX);
}

/* pad byte and the usual key type, from the expression */
static void index_set_trail(const Dbf *db, Index *x)
{
    unsigned char *rec = (unsigned char *)xalloc(NULL, (size_t)db->record_size);
    Value *v = (Value *)xalloc(NULL, sizeof *v);
    make_blank(db, rec);
    if (evaluate(db, x->key_expr, rec, 1, v)) x->trail = v->type == 'C' ? ' ' : 0;
    else x->trail = (x->key_len == 1 || x->key_len == 4 || x->key_len == 8) ? 0 : ' ';
    free(v);
    free(rec);
}

static void file_close(IndexFile *f)
{
    int i;
    if (!f) return;
    for (i = 0; i < f->ntags; i++) free(f->tag[i]);
    if (f->fp) fclose(f->fp);
    free(f);
}

static IndexFile *file_new(const char *path, const char *mode, int is_cdx)
{
    IndexFile *f;
    FILE *fp = fopen(path, mode);
    if (!fp) return NULL;
    f = (IndexFile *)xalloc(NULL, sizeof *f);
    memset(f, 0, sizeof *f);
    f->fp = fp;
    f->is_cdx = is_cdx;
    f->free_head = -1;
    copy_str(f->path, sizeof f->path, path);
    f->dir.file = f;
    f->dir.compact = 1;
    f->dir.key_len = NAME_MAX_;
    f->dir.flags = 0xE0;
    return f;
}

static Index *file_add_index(IndexFile *f)
{
    Index *x = (Index *)xalloc(NULL, sizeof *x);
    memset(x, 0, sizeof *x);
    x->file = f;
    f->tag[f->ntags++] = x;
    return x;
}

static IndexFile *idx_open(const Dbf *db, const char *path, const char *mode)
{
    IndexFile *f = file_new(path, mode, 0);
    Index *x;
    const char *p;

    if (!f) return NULL;
    x = file_add_index(f);
    if (!index_read_header(x)) { err_msg("not an IDX file", path); file_close(f); return NULL; }
    f_seek(f->fp, 4);
    f->free_head = rd_ptr(f->fp);
    for (p = path + strlen(path); p > path && p[-1] != '/' && p[-1] != '\\'; p--) {}
    copy_str(x->name, sizeof x->name, p);
    index_set_trail(db, x);
    return f;
}

static IndexFile *cdx_open(const Dbf *db, const char *path, const char *mode)
{
    IndexFile *f = file_new(path, mode, 1);
    Cursor c;
    Node *p;
    int ok, i, k;

    if (!f) return NULL;
    if (!index_read_header(&f->dir) || !f->dir.compact) goto bad;
    f_seek(f->fp, 4);
    f->free_head = rd_ptr(f->fp);

    p = node_new();
    for (ok = cur_edge(&f->dir, &c, 0, p); ok; ok = cur_step(&f->dir, &c, 1, p)) {
        Index *x;
        unsigned char name[KEY_MAX];
        if (!cur_read(&f->dir, &c, p) || f->ntags >= MAX_TAGS) break;
        i = c.pos[c.depth - 1];
        memcpy(name, p->key[i], KEY_MAX);
        x = file_add_index(f);
        x->hdr = p->rec[i];
        for (k = 0; k < NAME_MAX_ && name[k]; k++) x->name[k] = (char)name[k];
        while (k && x->name[k - 1] == ' ') x->name[--k] = 0;
        if (!index_read_header(x) || !x->compact) { free(p); goto bad; }
        index_set_trail(db, x);
    }
    free(p);
    return f;
bad:
    err_msg("damaged CDX file", path);
    file_close(f);
    return NULL;
}

/* ---- creating index files from the records of the table ------------- */

typedef struct {
    char name[NAME_MAX_ + 2];
    char key_expr[EXPR_CAP], for_expr[EXPR_CAP];
    int  key_len, is_unique, has_for, descending, compact;
} IndexDef;

static void def_of(IndexDef *d, const Index *x)
{
    memset(d, 0, sizeof *d);
    copy_str(d->name, sizeof d->name, x->name);
    copy_str(d->key_expr, EXPR_CAP, x->key_expr);
    copy_str(d->for_expr, EXPR_CAP, x->for_expr);
    d->key_len = x->key_len;
    d->is_unique = x->is_unique;
    d->has_for = x->has_for;
    d->descending = x->descending;
    d->compact = x->compact;
}

static size_t sort_size;

static int sort_entries(const void *a, const void *b) { return memcmp(a, b, sort_size); }

/* keys of all records, in index order */
static int collect_entries(const Dbf *db, const Index *x, unsigned char **out, size_t *count)
{
    size_t stride = (size_t)x->key_len + 4, n = 0, cap = 0, i, kept;
    unsigned char *a = NULL, key[KEY_MAX];
    unsigned char *rec = (unsigned char *)xalloc(NULL, (size_t)db->record_size);
    int64_t r;

    for (r = 1; r <= db->reccount; r++) {
        int in;
        f_seek(db->fdbf, db->data_begin + (r - 1) * db->record_size);
        f_read(db->fdbf, rec, (size_t)db->record_size);
        in = index_entry(db, x, rec, r, key);
        if (in < 0) { err_msg("can not evaluate", x->key_expr); free(a); free(rec); return 0; }
        if (!in) continue;
        if (n == cap) {
            cap = cap ? cap * 2 : 1024;
            a = (unsigned char *)xalloc(a, cap * stride);
        }
        memcpy(a + n * stride, key, (size_t)x->key_len);
        put_be(a + n * stride + x->key_len, (uint64_t)r, 4);
        n++;
    }
    free(rec);

    sort_size = stride;
    if (n > 1) qsort(a, n, stride, sort_entries);
    if (x->is_unique && n > 1) {        /* the first record of each key */
        for (i = 1, kept = 1; i < n; i++)
            if (memcmp(a + i * stride, a + (kept - 1) * stride, (size_t)x->key_len) != 0)
                memmove(a + kept++ * stride, a + i * stride, stride);
        n = kept;
    }
    *out = a;
    *count = n;
    return 1;
}

static int fill_index(const Dbf *db, Index *x, const IndexDef *d)
{
    unsigned char *entries = NULL;
    size_t count = 0;

    copy_str(x->name, sizeof x->name, d->name);
    copy_str(x->key_expr, EXPR_CAP, d->key_expr);
    copy_str(x->for_expr, EXPR_CAP, d->for_expr);
    x->key_len = d->key_len;
    x->is_unique = d->is_unique;
    x->has_for = d->has_for;
    x->descending = d->descending;
    x->compact = d->compact;
    x->flags = (d->is_unique ? 1 : 0) | (d->has_for ? 8 : 0) |
               (x->file->is_cdx ? 0x60 : d->compact ? 0x20 : 0);
    index_set_trail(db, x);
    if (!collect_entries(db, x, &entries, &count)) return 0;
    tree_build(x, entries, count);
    index_write_header(x);
    free(entries);
    return 1;
}

static int write_idx_file(const Dbf *db, const char *path, const IndexDef *d)
{
    IndexFile *f = file_new(path, "w+b", 0);
    Index *x;
    int ok;

    if (!f) { err_msg("can not create", path); return 0; }
    x = file_add_index(f);
    x->compact = d->compact;
    wr_fill(f->fp, d->compact ? 1024 : 512, 0);
    ok = fill_index(db, x, d);
    if (ferror(f->fp)) ok = 0;
    if (ok && fflush(f->fp) != 0) ok = 0;
    file_close(f);
    if (!ok) remove(path);
    return ok;
}

static int def_by_name(const void *a, const void *b)
{
    return strcmp(((const IndexDef *)a)->name, ((const IndexDef *)b)->name);
}

static int write_cdx_file(const Dbf *db, const char *path, IndexDef *defs, int n)
{
    IndexFile *f = file_new(path, "w+b", 1);
    unsigned char *names;
    int i, ok = 1;
    size_t stride = NAME_MAX_ + 4;

    if (!f) { err_msg("can not create", path); return 0; }
    wr_fill(f->fp, 1024, 0);
    if (n > 1) qsort(defs, (size_t)n, sizeof *defs, def_by_name);
    names = (unsigned char *)xalloc(NULL, (size_t)(n ? n : 1) * stride);
    memset(names, 0, (size_t)(n ? n : 1) * stride);

    for (i = 0; ok && i < n; i++) {
        Index *x = file_add_index(f);
        x->hdr = file_grow(f, 1024);
        ok = fill_index(db, x, &defs[i]);
        memcpy(names + i * stride, defs[i].name, strlen(defs[i].name));
        put_be(names + i * stride + NAME_MAX_, (uint64_t)x->hdr, 4);
    }
    if (ok) {
        tree_build(&f->dir, names, (size_t)n);
        index_write_header(&f->dir);
    }
    free(names);
    if (ferror(f->fp)) ok = 0;
    if (ok && fflush(f->fp) != 0) ok = 0;
    file_close(f);
    if (!ok) remove(path);
    return ok;
}

/* ===================================================================== */
/*  DBF                                                                  */
/* ===================================================================== */

/* teaches UPPER() and LOWER() a letter of the table's codepage */
static void dbf_letter_pair(Dbf *db, int lower_case, int upper_case)
{
    db->upper[lower_case & 0xFF] = (unsigned char)upper_case;
    db->lower[upper_case & 0xFF] = (unsigned char)lower_case;
}

static void dbf_init(Dbf *db)
{
    int i;
    memset(db, 0, sizeof *db);
    db->language_driver = LANG_WINDOWS_ANSI;
    for (i = 0; i < 256; i++) db->upper[i] = db->lower[i] = (unsigned char)i;
    for (i = 'a'; i <= 'z'; i++) dbf_letter_pair(db, i, i - 'a' + 'A');
}

static int dbf_used(const Dbf *db) { return db->fdbf != NULL; }

static const char *open_mode(const Dbf *db) { return db->read_only ? "rb" : "r+b"; }

static void dbf_set_order_off(Dbf *db)
{
    db->ord = NULL;
    db->cur_of = NULL;
    db->order[0] = 0;
}

/* closes the IDX files */
static void dbf_close_indexes(Dbf *db)
{
    if (db->ord && !db->ord->file->is_cdx) dbf_set_order_off(db);
    while (db->nidx) file_close(db->idx[--db->nidx]);
    db->cur_of = NULL;
}

static void dbf_close(Dbf *db)
{
    int i;
    dbf_set_order_off(db);
    dbf_close_indexes(db);
    file_close(db->cdx); db->cdx = NULL;
    if (db->ffpt) { fclose(db->ffpt); db->ffpt = NULL; }
    if (db->fdbf) { fclose(db->fdbf); db->fdbf = NULL; }
    for (i = 0; i < MAX_FIELDS; i++) {
        free(db->field[i].value);
        free(db->field[i].bin);
        memset(&db->field[i], 0, sizeof db->field[i]);
    }
    db->fcount = 0;
    db->recno = db->reccount = 0;
    db->bof = 1; db->eof = 0; db->deleted = 0;
    db->has_memo = 0;
    db->alias[0] = 0;
}

static void dbf_flush(Dbf *db)
{
    int i;
    if (db->fdbf) fflush(db->fdbf);
    if (db->ffpt) fflush(db->ffpt);
    if (db->cdx) fflush(db->cdx->fp);
    for (i = 0; i < db->nidx; i++) fflush(db->idx[i]->fp);
}

/* splits "path/name[.dbf]" into the base name and the extension */
static const char *split_name(const char *filename, char *base, size_t cap)
{
    size_t l = strlen(filename);
    copy_str(base, cap, filename);
    if (l > 4 && l < cap && is_ci(filename + l - 4, ".dbf")) {
        base[l - 4] = 0;
        return filename + l - 3;
    }
    return "DBF";
}

static void file_names(Dbf *db, const char *filename)
{
    char base[1024];
    const char *ext = split_name(filename, base, sizeof base), *p;
    int i;

    db->lower_ext = strcmp(ext, "dbf") == 0;
    snprintf(db->dbfname, PATH_CAP, "%s.%s", base, ext);
    snprintf(db->fptname, PATH_CAP, "%s.%s", base, db->lower_ext ? "fpt" : "FPT");
    snprintf(db->cdxname, PATH_CAP, "%s.%s", base, db->lower_ext ? "cdx" : "CDX");

    for (p = base + strlen(base); p > base && p[-1] != '/' && p[-1] != '\\'; p--) {}
    copy_str(db->alias, sizeof db->alias, p);
    for (i = 0; db->alias[i]; i++) db->alias[i] = (char)toupper((unsigned char)db->alias[i]);
}

static void read_reccount(Dbf *db)
{
    f_seek(db->fdbf, 4);
    db->reccount = rd_le(db->fdbf, 4);
}

static void write_reccount(Dbf *db)
{
    f_seek(db->fdbf, 4);
    wr_le(db->fdbf, 4, db->reccount);
}

static int valid_type(const Dbf *db, char t)
{
    if (t && strchr("CNFDLMG", t)) return 1;
    return t && !db->dos_fox && strchr("IBTY0", t);
}

static int read_structure(Dbf *db)
{
    long k, end = 1;
    int i;

    f_seek(db->fdbf, 8);
    db->data_begin = rd_le(db->fdbf, 2);
    db->record_size = rd_le(db->fdbf, 2);
    db->fcount = 0;
    db->has_memo = 0;

    for (k = 32; db->fcount < MAX_FIELDS; k += 32) {
        char raw[11];
        Field *y;
        int n = 0;
        char t;

        f_seek(db->fdbf, k);
        f_read(db->fdbf, raw, 11);
        if (raw[0] == 0x0D || raw[0] == 0) break;

        y = &db->field[db->fcount++];
        for (i = 0; i < 11 && raw[i]; i++) y->name[n++] = raw[i];
        while (n && y->name[n - 1] == ' ') n--;
        y->name[n] = 0;

        t = (char)rd_byte(db->fdbf);
        y->type = t;
        if (!valid_type(db, t)) err_msg("unknown field type in", y->name);
        if (t == 'M' || t == 'G') db->has_memo = 1;
        y->pos = (long)rd_le(db->fdbf, 4);
        y->size = rd_byte(db->fdbf);
        y->width = y->size;
        if (t == 'B' || t == 'Y') y->size = 30;     /* enough to see */
        if (t == 'T') y->size = 22;
        y->dec = rd_byte(db->fdbf);
        if (t == 'Y') y->dec = CURRENCY_DEC;
        y->binflag = rd_byte(db->fdbf) == 4;
        field_assign(y, "", 0);
    }

    /* old DOS tables may leave the field positions empty */
    for (i = 0; i < db->fcount; i++) {
        Field *y = &db->field[i];
        if (y->pos <= 0) y->pos = end;
        end = y->pos + y->width;
    }
    return db->data_begin > 32 && db->record_size > 0 && end <= db->record_size;
}

static int64_t record_offset(const Dbf *db, int64_t recno)
{
    return db->data_begin + (recno - 1) * db->record_size;
}

static unsigned char *record_new(const Dbf *db)
{
    return (unsigned char *)xalloc(NULL, (size_t)db->record_size);
}

static void record_read(const Dbf *db, int64_t recno, unsigned char *rec)
{
    f_seek(db->fdbf, record_offset(db, recno));
    f_read(db->fdbf, rec, (size_t)db->record_size);
}

static void record_write(Dbf *db, int64_t recno, const unsigned char *rec)
{
    f_seek(db->fdbf, record_offset(db, recno));
    f_write(db->fdbf, rec, (size_t)db->record_size);
}

/* ---- memo ----------------------------------------------------------- */

static int64_t memo_pointer(const Dbf *db, const unsigned char *p)
{
    char buf[11];
    if (!db->dos_fox) return (int64_t)get_le(p, 4);
    memcpy(buf, p, 10);
    buf[10] = 0;
    return (int64_t)strtoll(buf, NULL, 10);
}

static void memo_set_pointer(const Dbf *db, unsigned char *p, int64_t block)
{
    if (db->dos_fox) {
        char num[24];
        if (block) snprintf(num, sizeof num, "%10lld", (long long)block);
        else num[0] = 0;
        memset(p, ' ', 10);
        memcpy(p, num, strlen(num));
    } else put_le(p, (uint64_t)block, 4);
}

/* malloc'ed contents of a memo block, NULL if empty or damaged */
static unsigned char *memo_read(const Dbf *db, int64_t block, int64_t *len, int64_t *type)
{
    unsigned char *b;
    int64_t n, t, at = block * db->fpt_block_size;

    *len = 0;
    if (block <= 0 || !db->ffpt || at + 8 > f_size(db->ffpt)) return NULL;
    f_seek(db->ffpt, at);
    t = rd_be(db->ffpt, 4);             /* 0 template, 1 text */
    n = rd_be(db->ffpt, 4);
    if (n <= 0 || at + 8 + n > f_size(db->ffpt)) return NULL;
    b = (unsigned char *)xalloc(NULL, (size_t)n);
    f_read(db->ffpt, b, (size_t)n);
    *len = n;
    if (type) *type = t;
    return b;
}

/* appends a block, returns its number */
static int64_t memo_append(Dbf *db, FILE *f, const void *data, int64_t len, int64_t type)
{
    int64_t block, used = 8 + len, blocks, at;

    f_seek(f, 0);
    block = rd_be(f, 4);
    at = block * db->fpt_block_size;
    if (at > f_size(f)) { f_seek(f, f_size(f)); wr_fill(f, at - f_size(f), 0); }
    f_seek(f, at);
    wr_be(f, 4, type);
    wr_be(f, 4, len);
    f_write(f, data, (size_t)len);
    blocks = (used + db->fpt_block_size - 1) / db->fpt_block_size;
    wr_fill(f, blocks * db->fpt_block_size - used, 0);
    f_seek(f, 0);
    wr_be(f, 4, block + blocks);        /* new free block */
    return block;
}

/* ---- records to field values and back ------------------------------- */

static void decode_record(Dbf *db, const unsigned char *rec)
{
    int i;

    for (i = 0; i < db->fcount; i++) {
        Field *y = &db->field[i];
        const unsigned char *p = rec + y->pos;
        char buf[64];

        field_set_str(y, "");

        switch (y->type) {
        case '0': field_set_long(y, (int64_t)get_le(p, y->width > 8 ? 8 : y->width)); break;
        case 'I': field_set_long(y, (int32_t)(uint32_t)get_le(p, 4)); break;
        case 'B': {
            uint64_t bits = get_le(p, 8);
            double d;
            memcpy(&d, &bits, sizeof d);
            field_set_double(y, d);
            break;
        }
        case 'Y': field_set_double(y, (double)(int64_t)get_le(p, 8) / CURRENCY_E10); break;
        case 'T':
            datetime_to_str((long)get_le(p, 4), (long)get_le(p + 4, 4), buf, sizeof buf);
            field_set_str(y, buf);
            break;
        case 'M': case 'G': {
            int64_t len;
            unsigned char *memo = memo_read(db, memo_pointer(db, p), &len, NULL);
            if (!memo) break;
            if (db->binary_chars || y->type == 'G' || y->binflag)
                field_set_binary(y, memo, (size_t)len);
            else
                field_assign(y, memo, (size_t)len);
            free(memo);
            break;
        }
        default:
            if (y->type == 'C' && (db->binary_chars || y->binflag))
                field_set_binary(y, p, (size_t)y->width);
            else
                field_assign(y, p, (size_t)y->width);
            break;
        }
    }
}

static void put_padded(unsigned char *p, size_t n, const void *data, size_t len)
{
    if (len > n) len = n;
    memcpy(p, data, len);
    memset(p + len, ' ', n - len);
}

/* writes field value into the record, memo blocks only if 'memos' */
static void encode_field(Dbf *db, const Field *y, unsigned char *rec, int memos)
{
    unsigned char *p = rec + y->pos;

    switch (y->type) {
    case '0': put_le(p, (uint64_t)field_long(y), y->width > 8 ? 8 : y->width); break;
    case 'I': put_le(p, (uint64_t)field_long(y), 4); break;
    case 'B':
        put_le(p, is_blank(y->value, y->len) || strchr(y->value, '*')
                  ? 0 : double_bits(field_double(y)), 8);
        break;
    case 'Y': put_le(p, (uint64_t)llround(field_double(y) * CURRENCY_E10), 8); break;
    case 'T': {
        long jd = 0, ms = 0;
        if (!is_blank(y->value, y->len) && !datetime_parse(y->value, &jd, &ms))
            err_msg("bad DateTime", y->value);
        put_le(p, (uint64_t)jd, 4);
        put_le(p + 4, (uint64_t)ms, 4);
        break;
    }
    case 'C':
        if ((db->binary_chars || y->binflag) && y->bin)
            put_padded(p, (size_t)y->width, y->bin, y->binlen);
        else
            put_padded(p, (size_t)y->width, y->value, y->len);
        break;
    case 'M': case 'G': {
        int use_bin = (db->binary_chars || y->type == 'G' || y->binflag) && y->bin;
        const void *data = use_bin ? (const void *)y->bin : (const void *)y->value;
        int64_t len = (int64_t)(use_bin ? y->binlen : y->len), oldlen;
        unsigned char *old;
        int same;

        if (!memos || !db->ffpt) break;
        if (len <= 0) { memo_set_pointer(db, p, 0); break; }
        old = memo_read(db, memo_pointer(db, p), &oldlen, NULL);
        same = old && oldlen == len && memcmp(old, data, (size_t)len) == 0;
        free(old);
        if (!same) memo_set_pointer(db, p, memo_append(db, db->ffpt, data, len, 1));
        break;
    }
    default:
        put_padded(p, (size_t)y->width, y->value, y->len);
        break;
    }
}

/* ---- keeping the indexes up to date --------------------------------- */

static int index_count(const Dbf *db) { return (db->cdx ? db->cdx->ntags : 0) + db->nidx; }

static Index *index_at(const Dbf *db, int i)
{
    int tags = db->cdx ? db->cdx->ntags : 0;
    return i < tags ? db->cdx->tag[i] : db->idx[i - tags]->tag[0];
}

/* may the table be changed? every open index must be maintainable */
static int can_write(const Dbf *db)
{
    int i;
    if (!dbf_used(db)) { err_msg("no table in use", NULL); return 0; }
    if (db->read_only) { err_msg("read only mode", NULL); return 0; }
    for (i = 0; i < index_count(db); i++) {
        const Index *x = index_at(db, i);
        if (!index_usable(db, x)) {
            err_msg("not changed, can not maintain the index on", x->key_expr);
            return 0;
        }
    }
    return 1;
}

/* a record changed from 'before' (NULL = new record) to 'after' */
static void update_indexes(Dbf *db, int64_t recno, const unsigned char *before,
                           const unsigned char *after)
{
    int i;
    for (i = 0; i < index_count(db); i++) {
        Index *x = index_at(db, i);
        unsigned char was[KEY_MAX], now[KEY_MAX];
        int had = before ? index_entry(db, x, before, recno, was) : 0;
        int has = index_entry(db, x, after, recno, now);

        if (had == 1 && has == 1 && memcmp(was, now, (size_t)x->key_len) == 0) continue;
        if (had == 1 && !tree_delete(x, was, (uint32_t)recno) && !x->is_unique)
            err_msg("key was missing, REINDEX is needed for", x->key_expr);
        if (has == 1 && !(x->is_unique && tree_has_key(x, now)))
            tree_insert(x, now, (uint32_t)recno);
    }
    db->cur_of = NULL;                  /* the pages have changed */
}

/* ---- moving --------------------------------------------------------- */

static void clamp_position(Dbf *db)
{
    if (db->recno > db->reccount) db->recno = db->reccount + 1;
    if (db->recno < 0) db->recno = 0;
    db->eof = db->recno > db->reccount;
    db->bof = db->recno < 1;
}

static void load_record(Dbf *db)
{
    unsigned char *rec;
    if (!db->fdbf || db->recno <= 0 || db->recno > db->reccount) return;
    rec = record_new(db);
    record_read(db, db->recno, rec);
    db->deleted = rec[0] == '*';
    decode_record(db, rec);
    free(rec);
}

/* GO recno */
static void dbf_go(Dbf *db, int64_t recno)
{
    db->recno = recno;
    clamp_position(db);
    load_record(db);
}

/* record of the cursor, 0 if the cursor is on nothing */
static int64_t cursor_record(const Dbf *db, Node *p)
{
    if (!db->cur_of || !cur_read(db->cur_of, &db->cur, p)) return 0;
    return p->rec[db->cur.pos[db->cur.depth - 1]];
}

static void go_edge(Dbf *db, int last)
{
    Node *p;
    int64_t r = 0;

    if (!db->ord) { dbf_go(db, last ? db->reccount : 1); return; }
    p = node_new();
    db->cur_of = NULL;
    if (cur_edge(db->ord, &db->cur, last ^ db->ord->descending, p)) {
        db->cur_of = db->ord;
        r = cursor_record(db, p);
    }
    free(p);
    dbf_go(db, r ? r : db->reccount + 1);
}

static void dbf_go_top(Dbf *db) { go_edge(db, 0); }

static void dbf_go_bottom(Dbf *db) { go_edge(db, 1); }

/* sets the cursor on the current record: 1 = there, 0 = the record is not
   in the index and the cursor is on the next key or behind the last one */
static int cursor_sync(Dbf *db, Node *p)
{
    Index *x = db->ord;
    unsigned char key[KEY_MAX], *rec;
    int in;

    if (db->cur_of == x && cursor_record(db, p) == db->recno) return 1;

    rec = record_new(db);
    record_read(db, db->recno, rec);
    in = index_entry(db, x, rec, db->recno, key);
    free(rec);
    db->cur_of = x;
    if (in >= 0 && cur_lower(x, key, (uint32_t)db->recno, &db->cur, p) &&
        cursor_record(db, p) == db->recno) return 1;
    if (in == 1 && !x->is_unique) err_msg("index doesn't match the table", x->key_expr);
    if (cur_scan(x, (uint32_t)db->recno, &db->cur, p)) return 1;
    if (in >= 0) cur_lower(x, key, (uint32_t)db->recno, &db->cur, p);
    else db->cur_of = NULL;
    return 0;
}

static void dbf_skip(Dbf *db, int64_t n)
{
    Node *p;
    int d, exact, forward;
    int64_t r;

    if (n == 0) n = 1;
    if (!db->ord) { dbf_go(db, db->recno + n); return; }

    if (db->eof || db->recno < 1) {
        if ((db->eof && n > 0) || (!db->eof && n < 0)) return;
        go_edge(db, n < 0);
        n += n < 0 ? 1 : -1;
        if (!n || db->eof) return;
    }

    p = node_new();
    forward = n > 0;
    d = forward != db->ord->descending ? 1 : -1;    /* direction in the tree */
    if (n < 0) n = -n;

    exact = cursor_sync(db, p);
    if (!exact && db->cur_of && d > 0 && cursor_record(db, p)) n--;  /* already on the next */

    while (n > 0 && db->cur_of && cur_step(db->ord, &db->cur, d, p)) n--;
    r = n > 0 ? 0 : cursor_record(db, p);
    free(p);
    if (r) dbf_go(db, r);
    else dbf_go(db, forward ? db->reccount + 1 : 0);
}

/* SEEK the key made of the values in memory, returns FOUND() */
static int dbf_seek(Dbf *db)
{
    Index *x = db->ord;
    unsigned char key[KEY_MAX], *rec;
    Node *p;
    int i, ok, found = 0;
    int64_t r = 0;

    if (!x || !db->fdbf) return 0;
    rec = record_new(db);
    make_blank(db, rec);
    for (i = 0; i < db->fcount; i++)
        if (!strchr("MG", db->field[i].type)) encode_field(db, &db->field[i], rec, 0);
    ok = index_entry(db, x, rec, db->recno, key) >= 0;
    free(rec);
    if (!ok) { err_msg("don't know the key of expression", x->key_expr); return 0; }

    p = node_new();
    db->cur_of = x;
    if (!x->descending) {
        if (!cur_lower(x, key, 0, &db->cur, p) && !cur_edge(x, &db->cur, 1, p)) db->cur_of = NULL;
    } else {        /* the first in descending order is the last of the key */
        if (cur_lower(x, key, 0xFFFFFFFFu, &db->cur, p)) {
            if (!cur_step(x, &db->cur, -1, p)) cur_edge(x, &db->cur, 0, p);
        } else if (!cur_edge(x, &db->cur, 1, p)) db->cur_of = NULL;
    }
    r = cursor_record(db, p);
    if (r) found = memcmp(p->key[db->cur.pos[db->cur.depth - 1]], key, (size_t)x->key_len) == 0;
    free(p);
    dbf_go(db, r ? r : db->reccount + 1);
    return found;                       /* else positioned on the nearest */
}

/* ---- orders --------------------------------------------------------- */

static void set_order(Dbf *db, Index *x)
{
    db->ord = x;
    db->cur_of = NULL;
    copy_str(db->order, sizeof db->order, x->file->is_cdx ? x->name : "[idx]");
}

/* SET ORDER TO TAG <tag> */
static int dbf_set_order_tag(Dbf *db, const char *tag)
{
    int i;
    for (i = 0; db->cdx && i < db->cdx->ntags; i++)
        if (is_ci(tag, db->cdx->tag[i]->name)) { set_order(db, db->cdx->tag[i]); return 1; }
    err_msg("no such tag", tag);
    dbf_set_order_off(db);
    return 0;
}

static void idx_file_name(const Dbf *db, const char *name, char *out, size_t cap)
{
    size_t l = strlen(name);
    if (l > 4 && is_ci(name + l - 4, ".idx")) copy_str(out, cap, name);
    else snprintf(out, cap, "%s.%s", name, db->lower_ext ? "idx" : "IDX");
}

static IndexFile *open_idx_file(Dbf *db, const char *path)
{
    IndexFile *f;
    int i;

    for (i = 0; i < db->nidx; i++)
        if (strcmp(db->idx[i]->path, path) == 0) return db->idx[i];
    if (db->nidx >= MAX_IDX) { err_msg("too many IDX files", NULL); return NULL; }
    f = idx_open(db, path, open_mode(db));
    if (!f) { err_msg("can not use index", path); return NULL; }
    db->idx[db->nidx++] = f;
    return f;
}

/* SET ORDER TO <idx file>, the file stays open and up to date */
static int dbf_set_order_idx(Dbf *db, const char *idxname)
{
    char path[PATH_CAP];
    IndexFile *f;

    if (!dbf_used(db)) return 0;
    idx_file_name(db, idxname, path, sizeof path);
    f = open_idx_file(db, path);
    if (!f) return 0;
    set_order(db, f->tag[0]);
    return 1;
}

/* ---- opening and creating tables ------------------------------------ */

/* opens the table and its structural CDX, returns 0 on failure */
static int dbf_use(Dbf *db, const char *filename)
{
    int cdx_flag;

    dbf_close(db);
    file_names(db, filename);

    db->fdbf = fopen(db->dbfname, open_mode(db));
    if (!db->fdbf) { err_msg("can not open", db->dbfname); return 0; }
    if (!read_structure(db)) { err_msg("not a FoxPro table", db->dbfname); dbf_close(db); return 0; }
    read_reccount(db);

    if (db->has_memo) {
        db->ffpt = fopen(db->fptname, open_mode(db));
        if (!db->ffpt) { err_msg("can not open", db->fptname); dbf_close(db); return 0; }
        f_seek(db->ffpt, 6);
        db->fpt_block_size = rd_be(db->ffpt, 2);
        if (db->fpt_block_size <= 0) db->fpt_block_size = 1;
    }
    f_seek(db->fdbf, 28);
    cdx_flag = rd_byte(db->fdbf) & 0x01;    /* 0x02 is the memo flag */
    if (cdx_flag) {
        FILE *probe = fopen(db->cdxname, "rb");
        if (!probe) err_msg("CDX is missing, its tags will not be updated:", db->cdxname);
        else {
            fclose(probe);
            db->cdx = cdx_open(db, db->cdxname, open_mode(db));
            if (!db->cdx) { dbf_close(db); return 0; }
        }
    }
    dbf_go(db, 1);
    return 1;
}

/* parses one "NAME T(size,dec)" of the structure, returns the next one */
static const char *parse_field(const char *s, char *name, char *type, int *size, int *dec)
{
    int n = 0;
    *type = 0; *size = 0; *dec = 0;

    while (isspace((unsigned char)*s)) s++;
    for (; *s && !isspace((unsigned char)*s) && *s != ','; s++)
        if (n < NAME_MAX_) name[n++] = (char)toupper((unsigned char)*s);
    name[n] = 0;
    while (isspace((unsigned char)*s)) s++;
    if (*s && *s != ',') *type = (char)toupper((unsigned char)*s++);
    while (isspace((unsigned char)*s)) s++;
    if (*s == '(') {
        char *end;
        *size = (int)strtol(s + 1, &end, 10);
        s = end;
        while (isspace((unsigned char)*s)) s++;
        if (*s == ',') { *dec = (int)strtol(s + 1, &end, 10); s = end; }
        while (*s && *s != ')') s++;
    }
    while (*s && *s != ',') s++;
    return *s ? s + 1 : s;
}

/* CREATE TABLE, e.g. "Npk N(10), Name C(20)". Returns 0 on failure */
static int dbf_create(Dbf *db, const char *filename, const char *structure)
{
    const char *s = structure;
    int fcount = 0, memo = 0;
    long fpos = 1;
    const int emp_spc = 512;            /* some empty bytes */

    if (db->read_only) { err_msg("read only mode", NULL); return 0; }
    dbf_close(db);
    file_names(db, filename);

    db->fdbf = fopen(db->dbfname, "w+b");
    if (!db->fdbf) { err_msg("can not create", db->dbfname); return 0; }
    wr_fill(db->fdbf, 32, 0);

    while (*s && fcount < MAX_FIELDS) {
        char name[NAME_MAX_ + 1], type;
        int size, dec, d1, d2;

        s = parse_field(s, name, &type, &size, &dec);
        if (!valid_type(db, type)) { err_msg("unknown field type of", name); dbf_close(db); return 0; }

        if (type == 'M' || type == 'G') { size = db->dos_fox ? 10 : 4; memo = 1; }
        else if (type == 'I') size = 4;
        else if (type == 'L') size = 1;
        else if (strchr("DBTY", type) && (size == 0 || type != 'D')) size = 8;
        if (type == 'Y') dec = CURRENCY_DEC;
        if (size <= 0 || size > 254) { err_msg("bad size of field", name); dbf_close(db); return 0; }

        d1 = (type == 'B' || type == 'Y') ? 4 : dec;
        d2 = (type == 'B' || type == 'Y' || type == 'I') ? 4 : 0;

        wr_padded(db->fdbf, 11, name, strlen(name), 0);
        wr_le(db->fdbf, 1, type);
        wr_le(db->fdbf, 4, fpos);
        wr_le(db->fdbf, 1, size);
        wr_le(db->fdbf, 1, d1);
        wr_le(db->fdbf, 1, d2);
        wr_fill(db->fdbf, 13, 0);

        fpos += size;
        fcount++;
    }
    wr_le(db->fdbf, 1, 0x0D);           /* end of structure */
    wr_fill(db->fdbf, emp_spc, 0);

    f_seek(db->fdbf, 0);
    wr_le(db->fdbf, 1, memo ? (db->dos_fox ? SIG_DOSFOX_WITH_MEMO : SIG_WINFOX_WITH_MEMO)
                            : SIG_NO_MEMO);
    f_seek(db->fdbf, 8);
    wr_le(db->fdbf, 2, ((fcount + 1) << 5) + emp_spc + 1);  /* data begin  */
    wr_le(db->fdbf, 2, fpos);                               /* record size */

    if (!db->dos_fox) {
        f_seek(db->fdbf, 29);
        wr_le(db->fdbf, 1, db->language_driver);
    }

    if (!read_structure(db)) { err_msg("bad structure", structure); dbf_close(db); return 0; }
    db->reccount = 0;

    if (db->has_memo) {
        if (!db->dos_fox) {
            f_seek(db->fdbf, 28);
            wr_le(db->fdbf, 1, 0x02);   /* memo flag */
        }
        db->ffpt = fopen(db->fptname, "w+b");
        if (!db->ffpt) { err_msg("can not create", db->fptname); dbf_close(db); return 0; }
        db->fpt_block_size = 64;
        wr_be(db->ffpt, 4, 512 / db->fpt_block_size);   /* next free block */
        wr_be(db->ffpt, 2, 0);
        wr_be(db->ffpt, 2, db->fpt_block_size);
        wr_fill(db->ffpt, 504, 0);
    }
    dbf_flush(db);
    dbf_go(db, 1);
    return 1;
}

static int dbf_field_index(const Dbf *db, const char *name)
{
    int i;
    for (i = 0; i < db->fcount; i++)
        if (is_ci(name, db->field[i].name)) return i;
    return -1;
}

/* ---- changing records ------------------------------------------------ */

static int has_current_record(const Dbf *db)
{
    return db->recno > 0 && db->recno <= db->reccount;
}

/* writes the field values (one field, or all with only = -1) */
static void change_record(Dbf *db, int only)
{
    unsigned char *before, *after;
    int i;

    if (!can_write(db) || !has_current_record(db)) return;
    before = record_new(db);
    after = record_new(db);
    record_read(db, db->recno, before);
    memcpy(after, before, (size_t)db->record_size);
    for (i = 0; i < db->fcount; i++)
        if (only < 0 || i == only) encode_field(db, &db->field[i], after, 1);
    record_write(db, db->recno, after);
    update_indexes(db, db->recno, before, after);
    free(before);
    free(after);
    dbf_flush(db);
    load_record(db);
}

/* REPLACE all fields by the values in memory */
static void dbf_replace(Dbf *db) { change_record(db, -1); }

static void dbf_replace_field(Dbf *db, int i)
{
    if (i >= 0 && i < db->fcount) change_record(db, i);
}

static void add_record(Dbf *db, int from_memory)
{
    unsigned char *rec;
    int i;

    if (!can_write(db)) return;
    read_reccount(db);
    rec = record_new(db);
    make_blank(db, rec);
    if (from_memory)
        for (i = 0; i < db->fcount; i++) encode_field(db, &db->field[i], rec, 1);
    db->recno = db->reccount + 1;
    record_write(db, db->recno, rec);
    db->reccount = db->recno;
    write_reccount(db);
    update_indexes(db, db->recno, NULL, rec);
    free(rec);
    dbf_flush(db);
    db->eof = 0; db->bof = 0; db->deleted = 0;
    load_record(db);
}

/* INSERT INTO ... FROM MEMVAR */
static void dbf_insert(Dbf *db) { add_record(db, 1); }

static void dbf_append_blank(Dbf *db) { add_record(db, 0); }

static void set_deleted(Dbf *db, int del)
{
    unsigned char *before, *after;

    if (!can_write(db) || !has_current_record(db)) return;
    before = record_new(db);
    after = record_new(db);
    record_read(db, db->recno, before);
    memcpy(after, before, (size_t)db->record_size);
    after[0] = del ? '*' : ' ';
    record_write(db, db->recno, after);
    update_indexes(db, db->recno, before, after);
    free(before);
    free(after);
    dbf_flush(db);
    db->deleted = del;
}

static void dbf_delete(Dbf *db) { set_deleted(db, 1); }
static void dbf_recall(Dbf *db) { set_deleted(db, 0); }

/* ===================================================================== */
/*  INDEX ON, REINDEX, PACK, ERASE                                       */
/* ===================================================================== */

static int file_exists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
    return f != NULL;
}

/* puts new files in place of old ones, all of them or none */
static int swap_in(char (*fresh)[PATH_CAP], char (*target)[PATH_CAP], int n)
{
    char old[PATH_CAP + 8];
    int i, done;

    for (done = 0; done < n; done++) {
        snprintf(old, sizeof old, "%s.old~", target[done]);
        remove(old);
        if (rename(target[done], old) != 0 && file_exists(target[done])) break;
        if (rename(fresh[done], target[done]) != 0) { rename(old, target[done]); break; }
    }
    for (i = 0; i < done; i++) {
        snprintf(old, sizeof old, "%s.old~", target[i]);
        if (done == n) remove(old);
        else { remove(target[i]); rename(old, target[i]); }
    }
    for (i = done; i < n; i++) remove(fresh[i]);
    if (done < n) err_msg("can not replace", target[done]);
    return done == n;
}

/* fills a definition for a new index, checks the expressions */
static int new_def(const Dbf *db, IndexDef *d, const char *name, const char *expr,
                   const char *for_expr, int unique, int descending, int compact)
{
    unsigned char *rec = record_new(db);
    Value *v = (Value *)xalloc(NULL, sizeof *v);
    size_t n;
    int i, ok;

    memset(d, 0, sizeof *d);
    for (i = 0; i < NAME_MAX_ && name[i]; i++) d->name[i] = (char)toupper((unsigned char)name[i]);
    while (isspace((unsigned char)*expr)) expr++;
    copy_str(d->key_expr, EXPR_CAP, expr);
    for (n = strlen(d->key_expr); n && isspace((unsigned char)d->key_expr[n - 1]); n--)
        d->key_expr[n - 1] = 0;
    if (for_expr && *for_expr) { copy_str(d->for_expr, EXPR_CAP, for_expr); d->has_for = 1; }
    d->is_unique = unique;
    d->descending = descending;
    d->compact = compact;

    make_blank(db, rec);
    ok = evaluate(db, d->key_expr, rec, 1, v);
    if (ok) d->key_len = value_key_len(v);
    ok = ok && d->key_len > 0 && d->key_len <= (compact ? KEY_MAX : IDX_KEY_MAX)
         && strlen(d->key_expr) <= (compact ? 250u : 219u)
         && strlen(d->for_expr) <= (compact ? 250u : 219u);
    if (ok && d->has_for) ok = evaluate(db, d->for_expr, rec, 1, v) && v->type == 'L';
    if (!ok) err_msg("can not create index on", expr);
    free(v);
    free(rec);
    return ok;
}

/*
 * INDEX ON <expr> TAG <tag> [FOR <for_expr>] [UNIQUE] [DESCENDING]
 * into the structural CDX. A tag of the same name is replaced.
 */
static int dbf_index_on(Dbf *db, const char *tag, const char *expr,
                        const char *for_expr, int unique, int descending)
{
    IndexDef *defs;
    char (*paths)[PATH_CAP];
    int i, n = 0, ok;

    if (!can_write(db)) return 0;
    if (!tag || !*tag || strlen(tag) > NAME_MAX_) { err_msg("bad tag name", tag); return 0; }

    defs = (IndexDef *)xalloc(NULL, (MAX_TAGS + 1) * sizeof *defs);
    for (i = 0; db->cdx && i < db->cdx->ntags; i++)
        if (!is_ci(tag, db->cdx->tag[i]->name)) def_of(&defs[n++], db->cdx->tag[i]);
    ok = n < MAX_TAGS && new_def(db, &defs[n], tag, expr, for_expr, unique, descending, 1);

    paths = (char (*)[PATH_CAP])xalloc(NULL, 2 * PATH_CAP);
    snprintf(paths[0], PATH_CAP, "%.*s.new~", PATH_CAP - 8, db->cdxname);
    copy_str(paths[1], PATH_CAP, db->cdxname);
    ok = ok && write_cdx_file(db, paths[0], defs, n + 1);
    if (ok) {
        dbf_set_order_off(db);
        file_close(db->cdx); db->cdx = NULL;
        ok = swap_in(&paths[0], &paths[1], 1);
        if (file_exists(db->cdxname)) db->cdx = cdx_open(db, db->cdxname, "r+b");
    }
    if (ok && db->cdx) {
        int flag;
        f_seek(db->fdbf, 28);
        flag = rd_byte(db->fdbf) | 0x01;    /* the table has a CDX */
        f_seek(db->fdbf, 28);
        wr_le(db->fdbf, 1, flag);
        dbf_flush(db);
        dbf_set_order_tag(db, tag);
    }
    free(paths);
    free(defs);
    return ok;
}

/* INDEX ON <expr> TO <idx file> */
static int dbf_create_idx(Dbf *db, const char *idxname, const char *expr)
{
    char path[PATH_CAP], tmp[PATH_CAP + 8];
    IndexDef d;
    int i;

    if (!can_write(db)) return 0;
    idx_file_name(db, idxname, path, sizeof path);
    if (!new_def(db, &d, "", expr, NULL, 0, 0, 0)) return 0;

    for (i = 0; i < db->nidx; i++)          /* close it if it is open */
        if (strcmp(db->idx[i]->path, path) == 0) {
            if (db->ord == db->idx[i]->tag[0]) dbf_set_order_off(db);
            file_close(db->idx[i]);
            db->idx[i] = db->idx[--db->nidx];
            break;
        }
    snprintf(tmp, sizeof tmp, "%s.new~", path);
    if (!write_idx_file(db, tmp, &d)) return 0;
    remove(path);
    if (rename(tmp, path) != 0) { err_msg("can not create", path); return 0; }
    return dbf_set_order_idx(db, path);
}

/* what is open, to restore it after the files were replaced */
typedef struct {
    char idx[MAX_IDX][PATH_CAP];
    int  nidx;
    int  order;                     /* -1 none, else IDX number */
    char tag[32];
} Opened;

static void remember_orders(const Dbf *db, Opened *o)
{
    int i;
    o->nidx = db->nidx;
    o->order = -1;
    o->tag[0] = 0;
    for (i = 0; i < db->nidx; i++) {
        copy_str(o->idx[i], PATH_CAP, db->idx[i]->path);
        if (db->ord == db->idx[i]->tag[0]) o->order = i;
    }
    if (db->ord && db->ord->file->is_cdx) copy_str(o->tag, sizeof o->tag, db->ord->name);
}

static void restore_orders(Dbf *db, const Opened *o)
{
    int i;
    for (i = 0; i < o->nidx; i++) open_idx_file(db, o->idx[i]);
    if (o->order >= 0) dbf_set_order_idx(db, o->idx[o->order]);
    else if (o->tag[0]) dbf_set_order_tag(db, o->tag);
}

/* <table>.idx belongs to the table if it exists: opens it for REINDEX */
static int open_own_idx(Dbf *db)
{
    char base[1024], path[PATH_CAP];
    split_name(db->dbfname, base, sizeof base);
    idx_file_name(db, base, path, sizeof path);
    if (!file_exists(path)) return 1;
    return open_idx_file(db, path) != NULL;
}

/* rebuilds the CDX and all open IDX */
static int rebuild_indexes(Dbf *db)
{
    char (*fresh)[PATH_CAP], (*target)[PATH_CAP];
    IndexDef *defs;
    int i, n = 0, ok = 1, tags = db->cdx ? db->cdx->ntags : 0;
    int had_cdx = db->cdx != NULL;

    fresh = (char (*)[PATH_CAP])xalloc(NULL, (MAX_IDX + 1) * PATH_CAP);
    target = (char (*)[PATH_CAP])xalloc(NULL, (MAX_IDX + 1) * PATH_CAP);
    defs = (IndexDef *)xalloc(NULL, MAX_TAGS * sizeof *defs);

    if (db->cdx) {
        for (i = 0; i < tags; i++) def_of(&defs[i], db->cdx->tag[i]);
        copy_str(target[n], PATH_CAP, db->cdxname);
        snprintf(fresh[n], PATH_CAP, "%.*s.new~", PATH_CAP - 8, target[n]);
        ok = write_cdx_file(db, fresh[n], defs, tags);
        if (ok) n++;
    }
    for (i = 0; ok && i < db->nidx; i++) {
        def_of(&defs[0], db->idx[i]->tag[0]);
        copy_str(target[n], PATH_CAP, db->idx[i]->path);
        snprintf(fresh[n], PATH_CAP, "%.*s.new~", PATH_CAP - 8, target[n]);
        ok = write_idx_file(db, fresh[n], &defs[0]);
        if (ok) n++;
    }

    if (!ok) {
        while (n) remove(fresh[--n]);
    } else {
        dbf_set_order_off(db);
        dbf_close_indexes(db);
        file_close(db->cdx); db->cdx = NULL;
        ok = swap_in(fresh, target, n);
        if (had_cdx) db->cdx = cdx_open(db, db->cdxname, "r+b");
    }
    free(defs);
    free(target);
    free(fresh);
    return ok;
}

/* REINDEX: the CDX tags, the open IDX files and <table>.idx */
static int dbf_reindex(Dbf *db)
{
    Opened *o;
    int ok;

    if (!dbf_used(db) || db->read_only) { err_msg("can not reindex", NULL); return 0; }
    o = (Opened *)xalloc(NULL, sizeof *o);
    remember_orders(db, o);
    ok = open_own_idx(db) && can_write(db) && rebuild_indexes(db);
    dbf_set_order_off(db);
    dbf_close_indexes(db);              /* open again what was open before */
    restore_orders(db, o);
    free(o);
    dbf_go_top(db);
    return ok;
}

/* copies the records which are not deleted, with their memos */
static int pack_copy(Dbf *db, FILE *out, FILE *memo, int64_t *kept)
{
    unsigned char *head = (unsigned char *)xalloc(NULL, (size_t)db->data_begin);
    unsigned char *rec = record_new(db);
    int64_t r, n = 0;
    int i, ok = 1;

    f_seek(db->fdbf, 0);
    f_read(db->fdbf, head, (size_t)db->data_begin);
    f_write(out, head, (size_t)db->data_begin);

    if (memo) {
        unsigned char mh[512];
        int64_t first = (512 + db->fpt_block_size - 1) / db->fpt_block_size;
        f_seek(db->ffpt, 0);
        f_read(db->ffpt, mh, sizeof mh);
        put_be(mh, (uint64_t)first, 4);
        f_write(memo, mh, sizeof mh);
    }

    for (r = 1; ok && r <= db->reccount; r++) {
        record_read(db, r, rec);
        if (rec[0] == '*') continue;
        for (i = 0; ok && memo && i < db->fcount; i++) {
            const Field *y = &db->field[i];
            unsigned char *data;
            int64_t block, len, type = 1;
            if (y->type != 'M' && y->type != 'G') continue;
            block = memo_pointer(db, rec + y->pos);
            if (block <= 0) continue;
            data = memo_read(db, block, &len, &type);
            if (!data) {
                int64_t at = block * db->fpt_block_size;
                if (at + 8 <= f_size(db->ffpt)) {       /* an empty memo */
                    f_seek(db->ffpt, at + 4);
                    if (rd_be(db->ffpt, 4) == 0) { memo_set_pointer(db, rec + y->pos, 0); continue; }
                }
                err_msg("damaged memo in", db->fptname);
                ok = 0;
                break;
            }
            memo_set_pointer(db, rec + y->pos, memo_append(db, memo, data, len, type));
            free(data);
        }
        if (ok) {
            f_seek(out, db->data_begin + n * db->record_size);
            f_write(out, rec, (size_t)db->record_size);
            n++;
        }
    }
    f_seek(out, db->data_begin + n * db->record_size);
    wr_le(out, 1, 0x1A);                /* end of file */
    f_seek(out, 4);
    wr_le(out, 4, n);
    *kept = n;
    free(rec);
    free(head);
    return ok;
}

/* PACK: writes the table without deleted records, then reindexes */
static int dbf_pack(Dbf *db)
{
    char (*paths)[PATH_CAP];            /* 0,1 new files, 2,3 targets */
    char name[PATH_CAP];
    Opened *o;
    FILE *out = NULL, *memo = NULL;
    int64_t kept = 0;
    int i, n = 1, ok;

    o = (Opened *)xalloc(NULL, sizeof *o);
    remember_orders(db, o);
    ok = dbf_used(db) && open_own_idx(db) && can_write(db);
    for (i = 0; ok && i < db->fcount; i++)
        if (!valid_type(db, db->field[i].type)) {
            err_msg("can not pack, unknown type of field", db->field[i].name);
            ok = 0;
        }

    paths = (char (*)[PATH_CAP])xalloc(NULL, 4 * PATH_CAP);
    if (ok) {
        copy_str(name, sizeof name, db->dbfname);
        read_reccount(db);
        snprintf(paths[0], PATH_CAP, "%.*s.new~", PATH_CAP - 8, db->dbfname);
        copy_str(paths[2], PATH_CAP, db->dbfname);
        out = fopen(paths[0], "w+b");
        if (db->has_memo) {
            snprintf(paths[1], PATH_CAP, "%.*s.new~", PATH_CAP - 8, db->fptname);
            copy_str(paths[3], PATH_CAP, db->fptname);
            memo = fopen(paths[1], "w+b");
            n = 2;
        }
        ok = out && (!db->has_memo || memo) && pack_copy(db, out, memo, &kept);
        if (out) { if (ferror(out)) ok = 0; if (fclose(out) != 0) ok = 0; }
        if (memo) { if (ferror(memo)) ok = 0; if (fclose(memo) != 0) ok = 0; }
        if (!ok) {
            remove(paths[0]);
            if (db->has_memo) remove(paths[1]);
            err_msg("PACK failed, table not changed:", name);
        }
    }

    if (ok) {
        Opened *all = (Opened *)xalloc(NULL, sizeof *all);
        remember_orders(db, all);           /* includes <table>.idx */
        dbf_close(db);
        ok = swap_in(&paths[0], &paths[2], n);
        if (dbf_use(db, name)) {
            restore_orders(db, all);
            if (ok) ok = rebuild_indexes(db);
            dbf_set_order_off(db);
            dbf_close_indexes(db);
            restore_orders(db, o);
            dbf_go_top(db);
        } else ok = 0;
        free(all);
    } else {
        dbf_set_order_off(db);
        dbf_close_indexes(db);
        restore_orders(db, o);
    }
    free(paths);
    free(o);
    return ok;
}

/* removes a companion file of a table */
static void erase_companion(const char *base, const char *ext, int other_case_too)
{
    char path[PATH_CAP], alt[4];
    int i;

    snprintf(path, sizeof path, "%s.%s", base, ext);
    remove(path);
    if (!other_case_too) return;
    for (i = 0; i < 3; i++)
        alt[i] = (char)(islower((unsigned char)ext[i]) ? toupper((unsigned char)ext[i])
                                                       : tolower((unsigned char)ext[i]));
    alt[3] = 0;
    snprintf(path, sizeof path, "%s.%s", base, alt);
    remove(path);
}

/*
 * ERASE a table: DBF, FPT, IDX, CDX of the same name, and if the table is
 * in use also the IDX files opened for it. Other IDX files are not touched.
 */
static int dbf_erase(Dbf *db, const char *filename)
{
    char base[1024], name[PATH_CAP], other[PATH_CAP];
    const char *ext = split_name(filename, base, sizeof base);
    int lower = strcmp(ext, "dbf") == 0, alone, i, n = 0;
    Opened *o;

    if (db->read_only) { err_msg("read only mode", NULL); return 0; }
    snprintf(name, sizeof name, "%s.%s", base, ext);
    if (!file_exists(name)) { err_msg("no such table", name); return 0; }

    o = (Opened *)xalloc(NULL, sizeof *o);
    o->nidx = 0;
    if (db->fdbf && strcmp(db->dbfname, name) == 0) {
        remember_orders(db, o);
        n = o->nidx;
        dbf_close(db);
    }
    if (remove(name) != 0) { err_msg("can not remove", name); free(o); return 0; }

    /* on case sensitive systems name.DBF and name.dbf are two tables */
    snprintf(other, sizeof other, "%s.%s", base, lower ? "DBF" : "dbf");
    alone = !file_exists(other);
    erase_companion(base, lower ? "fpt" : "FPT", alone);
    erase_companion(base, lower ? "idx" : "IDX", alone);
    erase_companion(base, lower ? "cdx" : "CDX", alone);
    for (i = 0; i < n; i++) remove(o->idx[i]);
    free(o);
    return 1;
}

/* ---- binary files --------------------------------------------------- */

/* returns a malloc'ed buffer with the whole file, or NULL */
static unsigned char *dbf_read_binary_file(const char *filename, size_t *len)
{
    FILE *f = fopen(filename, "rb");
    unsigned char *b;
    int64_t n;

    *len = 0;
    if (!f) { err_msg("can not open", filename); return NULL; }
    n = f_size(f);
    b = (unsigned char *)xalloc(NULL, (size_t)n);
    f_read(f, b, (size_t)n);
    fclose(f);
    *len = (size_t)n;
    return b;
}

static int dbf_write_binary_file(const Dbf *db, const char *filename, const void *b, size_t len)
{
    FILE *f;
    if (db->read_only) { err_msg("read only mode", NULL); return 0; }
    f = fopen(filename, "wb");
    if (!f) { err_msg("can not create", filename); return 0; }
    f_write(f, b, len);
    return fclose(f) == 0;
}

#endif /*_FOXPRO_H */