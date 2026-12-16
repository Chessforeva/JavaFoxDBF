/*
 *
 * foxdbf_py.c -- Python extension for foxdbf.h (FoxPro DBF/FPT/CDX/IDX).
 *
 * gcc foxdbf_py.c -shared -o foxdbf.so -I/usr/include/python3.12 -fPIC 
 *
 *
 *
 * Import:
 *   import foxdbf
 *   db = foxdbf.DBF()
 *   db.use("PEOPLE.DBF")                 # or db.create(path, "Name C(20), Age N(3)")
 *
 * The extension owns one independent Dbf handle per DBF() object.  Methods
 * return Python bool/int/float/str/bytes/dict/list values; failures return
 * False/None (the underlying C implementation also prints diagnostics).
 *
 * Navigation/state:
 *   go(recno), go_top(), go_bottom(), skip(n), seek()
 *   status() -> {alias, order, recno, reccount, bof, eof, deleted, used}
 *   EOF/BOF/DELETED are also available as properties eof, bof, deleted.
 *   Record numbers are 1-based.  go_top()/go_bottom()/skip() honor SET ORDER.
 *   At EOF recno is reccount+1; at BOF recno is 0.  deleted describes the
 *   current record; deleted rows are NOT automatically skipped.
 *
 * Fields:
 *   fields() -> list of {name,type,size,dec,index}; field_index(name)
 *   get(name_or_index) -> current field value; set(name_or_index, value)
 *   record() -> dict of all current field values.
 *   Values are exposed as Latin-1 strings for text fields (one code point per
 *   source byte); binary C/M/G fields are bytes. Numeric/date/logical values
 *   are also available as the DBF's stored text. set() accepts str/bytes,
 *   int/float, and bool; set_long(), set_double(), set_bool() are explicit.
 *   Memo fields use the underlying foxdbf memo support.
 *
 * Records/tables:
 *   insert() inserts current field buffer; append_blank() appends an empty
 *   record; replace() writes all buffered fields; replace_field(field)
 *   writes one field; delete()/recall() toggle the DBF deletion marker.
 *   pack() physically removes deleted rows and reindexes; reindex() rebuilds
 *   indexes; erase(path) removes DBF and companion FPT/IDX/CDX files.
 *
 * Indexes:
 *   index_on(tag, expr, for_expr=None, unique=False, descending=False)
 *   create_idx(path, expr), set_order_tag(tag), set_order_idx(path),
 *   set_order_off(), seek(). Structural CDX and open IDX files are maintained
 *   by the C engine when records change. seek() uses values previously set
 *   in the field buffer and returns FOUND(); on failure it positions at the
 *   nearest key/EOF, matching the C implementation.
 *
 * Other:
 *   set_read_only(bool), set_dos_fox(bool), set_language_driver(byte),
 *   flush(), read_binary(path)->bytes, write_binary(path, bytes)->bool.
 *
 * The implementation retains foxdbfA.c's limitations: single-user/no
 * locking, MACHINE collation, no NULL index keys, and ASCII-only case maps
 * unless the caller adds codepage pairs via letter_pair(lower, upper).
 */

#include <Python.h>

#include "foxdbf.h"


typedef struct {
    PyObject_HEAD
    Dbf db;
    int initialized;
} PyDbf;

static int pydbf_init(PyDbf *self, PyObject *args, PyObject *kw)
{
    (void)args; (void)kw;
    dbf_init(&self->db);
    self->initialized = 1;
    return 0;
}
static void pydbf_dealloc(PyDbf *self)
{
    if (self->initialized) dbf_close(&self->db);
    Py_TYPE(self)->tp_free((PyObject *)self);
}
static int get_field_no(PyDbf *self, PyObject *obj)
{
    if (PyLong_Check(obj)) {
        long n = PyLong_AsLong(obj);
        if (PyErr_Occurred()) return -1;
        if (n < 0 || n >= self->db.fcount) {
            PyErr_SetString(PyExc_IndexError, "field index out of range"); return -1;
        }
        return (int)n;
    } else {
        const char *s = PyUnicode_Check(obj) ? PyUnicode_AsUTF8(obj) : NULL;
        if (!s) { PyErr_SetString(PyExc_TypeError, "field must be a name or zero-based index"); return -1; }
        int n = dbf_field_index(&self->db, s);
        if (n < 0) { PyErr_Format(PyExc_KeyError, "no such field: %s", s); return -1; }
        return n;
    }
}
static PyObject *latin1(const char *s, size_t n) { return PyUnicode_DecodeLatin1(s, (Py_ssize_t)n, "strict"); }
static PyObject *field_value(Field *f)
{
    if (f->bin) return PyBytes_FromStringAndSize((const char *)f->bin, (Py_ssize_t)f->binlen);
    return latin1(f->value ? f->value : "", f->len);
}
static PyObject *pydbf_use(PyDbf *self, PyObject *args)
{
    const char *path;
    if (!PyArg_ParseTuple(args, "s", &path)) return NULL;
    return PyBool_FromLong(dbf_use(&self->db, path));
}
static PyObject *pydbf_create(PyDbf *self, PyObject *args)
{
    const char *path, *structure;
    if (!PyArg_ParseTuple(args, "ss", &path, &structure)) return NULL;
    return PyBool_FromLong(dbf_create(&self->db, path, structure));
}
static PyObject *pydbf_close(PyDbf *self, PyObject *Py_UNUSED(ignored))
{ dbf_close(&self->db); Py_RETURN_NONE; }
static PyObject *pydbf_status(PyDbf *self, PyObject *Py_UNUSED(ignored))
{
    Dbf *d=&self->db;
    return Py_BuildValue("{s:s,s:s,s:L,s:L,s:i,s:i,s:i,s:i,s:i}",
      "alias",d->alias,"order",d->order,"recno",(long long)d->recno,
      "reccount",(long long)d->reccount,"bof",d->bof,"eof",d->eof,
      "deleted",d->deleted,"used",dbf_used(d),"read_only",d->read_only);
}
static PyObject *pydbf_fields(PyDbf *self, PyObject *Py_UNUSED(ignored))
{
    PyObject *list=PyList_New(self->db.fcount);
    if (!list) return NULL;
    for(int i=0;i<self->db.fcount;i++){
        Field *f=&self->db.field[i];
        PyObject *v=Py_BuildValue("{s:s,s:c,s:i,s:i,s:i}",
          "name",f->name,"type",f->type,"size",f->size,"dec",f->dec,"index",i);
        if(!v){Py_DECREF(list);return NULL;}
        PyList_SET_ITEM(list,i,v);
    }
    return list;
}
static PyObject *pydbf_field_index(PyDbf *self, PyObject *args)
{
    const char *name; if(!PyArg_ParseTuple(args,"s",&name)) return NULL;
    int n=dbf_field_index(&self->db,name);
    if(n<0) Py_RETURN_NONE;
    return PyLong_FromLong(n);
}
static PyObject *pydbf_get(PyDbf *self, PyObject *args)
{
    PyObject *key; if(!PyArg_ParseTuple(args,"O",&key)) return NULL;
    int n=get_field_no(self,key); if(n<0)return NULL;
    return field_value(&self->db.field[n]);
}
static int set_field_object(Field *f, PyObject *v)
{
    if (PyBool_Check(v)) { field_set_bool(f, v==Py_True); return 1; }
    if (PyLong_Check(v)) { long long x=PyLong_AsLongLong(v); if(PyErr_Occurred())return 0; field_set_long(f,(int64_t)x); return 1; }
    if (PyFloat_Check(v)) { double x=PyFloat_AsDouble(v); if(PyErr_Occurred())return 0; field_set_double(f,x); return 1; }
    if (PyBytes_Check(v)) { char *p; Py_ssize_t n; if(PyBytes_AsStringAndSize(v,&p,&n)<0)return 0; field_assign(f,p,(size_t)n); free(f->bin);f->bin=NULL;f->binlen=0; field_padr(f); return 1; }
    if (PyUnicode_Check(v)) { PyObject *b=PyUnicode_AsEncodedString(v,"latin-1","strict"); if(!b)return 0; char *p;Py_ssize_t n;PyBytes_AsStringAndSize(b,&p,&n);field_set_str(f,p);Py_DECREF(b);return 1; }
    PyErr_SetString(PyExc_TypeError,"value must be str, bytes, int, float or bool"); return 0;
}
static PyObject *pydbf_set(PyDbf *self, PyObject *args)
{
    PyObject *key,*value; if(!PyArg_ParseTuple(args,"OO",&key,&value))return NULL;
    int n=get_field_no(self,key); if(n<0)return NULL;
    if(!set_field_object(&self->db.field[n],value))return NULL;
    Py_RETURN_NONE;
}
static PyObject *pydbf_record(PyDbf *self, PyObject *Py_UNUSED(ignored))
{
    PyObject *d=PyDict_New(); if(!d)return NULL;
    for(int i=0;i<self->db.fcount;i++){
        Field *f=&self->db.field[i]; PyObject *v=field_value(f);
        if(!v || PyDict_SetItemString(d,f->name,v)<0){Py_XDECREF(v);Py_DECREF(d);return NULL;}
        Py_DECREF(v);
    } return d;
}
static PyObject *pydbf_go(PyDbf *self, PyObject *args)
{ long long n; if(!PyArg_ParseTuple(args,"L",&n))return NULL; dbf_go(&self->db,n);Py_RETURN_NONE; }
static PyObject *pydbf_go_top(PyDbf *s,PyObject *x){(void)x;dbf_go_top(&s->db);Py_RETURN_NONE;}
static PyObject *pydbf_go_bottom(PyDbf *s,PyObject *x){(void)x;dbf_go_bottom(&s->db);Py_RETURN_NONE;}
static PyObject *pydbf_skip(PyDbf *s,PyObject *args){long long n=1;if(!PyArg_ParseTuple(args,"|L",&n))return NULL;dbf_skip(&s->db,n);Py_RETURN_NONE;}
static PyObject *pydbf_seek(PyDbf *s,PyObject *x){(void)x;return PyBool_FromLong(dbf_seek(&s->db));}
static PyObject *pydbf_insert(PyDbf *s,PyObject *x){(void)x;dbf_insert(&s->db);Py_RETURN_NONE;}
static PyObject *pydbf_append_blank(PyDbf *s,PyObject *x){(void)x;dbf_append_blank(&s->db);Py_RETURN_NONE;}
static PyObject *pydbf_replace(PyDbf *s,PyObject *x){(void)x;dbf_replace(&s->db);Py_RETURN_NONE;}
static PyObject *pydbf_replace_field(PyDbf *s,PyObject *args){PyObject *k;if(!PyArg_ParseTuple(args,"O",&k))return NULL;int n=get_field_no(s,k);if(n<0)return NULL;dbf_replace_field(&s->db,n);Py_RETURN_NONE;}
static PyObject *pydbf_delete(PyDbf *s,PyObject *x){(void)x;dbf_delete(&s->db);Py_RETURN_NONE;}
static PyObject *pydbf_recall(PyDbf *s,PyObject *x){(void)x;dbf_recall(&s->db);Py_RETURN_NONE;}
static PyObject *pydbf_pack(PyDbf *s,PyObject *x){(void)x;return PyBool_FromLong(dbf_pack(&s->db));}
static PyObject *pydbf_reindex(PyDbf *s,PyObject *x){(void)x;return PyBool_FromLong(dbf_reindex(&s->db));}
static PyObject *pydbf_erase(PyDbf *s,PyObject *args){const char*p;if(!PyArg_ParseTuple(args,"s",&p))return NULL;return PyBool_FromLong(dbf_erase(&s->db,p));}
static PyObject *pydbf_index_on(PyDbf *s,PyObject *args,PyObject *kw)
{
    const char *tag,*expr,*for_expr=NULL;int unique=0,desc=0;
    static char *names[]={"tag","expr","for_expr","unique","descending",NULL};
    if(!PyArg_ParseTupleAndKeywords(args,kw,"ss|zpp",names,&tag,&expr,&for_expr,&unique,&desc))return NULL;
    return PyBool_FromLong(dbf_index_on(&s->db,tag,expr,for_expr,unique,desc));
}
static PyObject *pydbf_create_idx(PyDbf*s,PyObject*args){const char*p,*e;if(!PyArg_ParseTuple(args,"ss",&p,&e))return NULL;return PyBool_FromLong(dbf_create_idx(&s->db,p,e));}
static PyObject *pydbf_set_order_tag(PyDbf*s,PyObject*args){const char*p;if(!PyArg_ParseTuple(args,"s",&p))return NULL;return PyBool_FromLong(dbf_set_order_tag(&s->db,p));}
static PyObject *pydbf_set_order_idx(PyDbf*s,PyObject*args){const char*p;if(!PyArg_ParseTuple(args,"s",&p))return NULL;return PyBool_FromLong(dbf_set_order_idx(&s->db,p));}
static PyObject *pydbf_set_order_off(PyDbf*s,PyObject*x){(void)x;dbf_set_order_off(&s->db);Py_RETURN_NONE;}
static PyObject *pydbf_flush(PyDbf*s,PyObject*x){(void)x;dbf_flush(&s->db);Py_RETURN_NONE;}
static PyObject *pydbf_set_read_only(PyDbf*s,PyObject*args){int v;if(!PyArg_ParseTuple(args,"p",&v))return NULL;s->db.read_only=v;Py_RETURN_NONE;}
static PyObject *pydbf_set_dos_fox(PyDbf*s,PyObject*args){int v;if(!PyArg_ParseTuple(args,"p",&v))return NULL;s->db.dos_fox=v;Py_RETURN_NONE;}
static PyObject *pydbf_set_language_driver(PyDbf*s,PyObject*args){int v;if(!PyArg_ParseTuple(args,"i",&v))return NULL;if(v<0||v>255){PyErr_SetString(PyExc_ValueError,"language driver must be 0..255");return NULL;}s->db.language_driver=v;Py_RETURN_NONE;}
static PyObject *pydbf_letter_pair(PyDbf*s,PyObject*args){int lo,up;if(!PyArg_ParseTuple(args,"ii",&lo,&up))return NULL;if(lo<0||lo>255||up<0||up>255){PyErr_SetString(PyExc_ValueError,"bytes must be 0..255");return NULL;}dbf_letter_pair(&s->db,lo,up);Py_RETURN_NONE;}
static PyObject *pydbf_read_binary(PyDbf*s,PyObject*args){const char*p;if(!PyArg_ParseTuple(args,"s",&p))return NULL;size_t n=0;unsigned char*b=dbf_read_binary_file(p,&n);if(!b)Py_RETURN_NONE;PyObject*r=PyBytes_FromStringAndSize((char*)b,(Py_ssize_t)n);free(b);return r;}
static PyObject *pydbf_write_binary(PyDbf*s,PyObject*args){const char*p;Py_buffer v;if(!PyArg_ParseTuple(args,"sy*",&p,&v))return NULL;int ok=dbf_write_binary_file(&s->db,p,v.buf,(size_t)v.len);PyBuffer_Release(&v);return PyBool_FromLong(ok);}
static PyObject *pydbf_field_count(PyDbf*s,PyObject*x){(void)x;return PyLong_FromLong(s->db.fcount);}
static PyObject *pydbf_record_count(PyDbf*s,PyObject*x){(void)x;return PyLong_FromLongLong(s->db.reccount);}
static PyObject *pydbf_recno(PyDbf*s,PyObject*x){(void)x;return PyLong_FromLongLong(s->db.recno);}
static PyObject *pydbf_is_eof(PyDbf*s,PyObject*x){(void)x;return PyBool_FromLong(s->db.eof);}
static PyObject *pydbf_is_bof(PyDbf*s,PyObject*x){(void)x;return PyBool_FromLong(s->db.bof);}
static PyObject *pydbf_is_deleted(PyDbf*s,PyObject*x){(void)x;return PyBool_FromLong(s->db.deleted);}

static PyMethodDef pydbf_methods[] = {
 {"use",(PyCFunction)pydbf_use,METH_VARARGS,"Open a DBF table."},
 {"create",(PyCFunction)pydbf_create,METH_VARARGS,"Create a DBF table from a FoxPro structure string."},
 {"close",(PyCFunction)pydbf_close,METH_NOARGS,"Close table and indexes."},
 {"status",(PyCFunction)pydbf_status,METH_NOARGS,"Return BOF/EOF/DELETED and cursor/table state."},
 {"fields",(PyCFunction)pydbf_fields,METH_NOARGS,"Return field definitions."},
 {"field_index",(PyCFunction)pydbf_field_index,METH_VARARGS,"Find field index by name."},
 {"get",(PyCFunction)pydbf_get,METH_VARARGS,"Get current field value by name/index."},
 {"set",(PyCFunction)pydbf_set,METH_VARARGS,"Set current field buffer by name/index."},
 {"record",(PyCFunction)pydbf_record,METH_NOARGS,"Return current record as a dict."},
 {"go",(PyCFunction)pydbf_go,METH_VARARGS,"Go to 1-based record number."},
 {"go_top",(PyCFunction)pydbf_go_top,METH_NOARGS,"Go to first record in current order."},
 {"go_bottom",(PyCFunction)pydbf_go_bottom,METH_NOARGS,"Go to last record in current order."},
 {"skip",(PyCFunction)pydbf_skip,METH_VARARGS,"Skip records in current order."},
 {"seek",(PyCFunction)pydbf_seek,METH_NOARGS,"Seek using current field buffer."},
 {"insert",(PyCFunction)pydbf_insert,METH_NOARGS,"Insert current field buffer as a record."},
 {"append_blank",(PyCFunction)pydbf_append_blank,METH_NOARGS,"Append a blank record."},
 {"replace",(PyCFunction)pydbf_replace,METH_NOARGS,"Replace all fields in current record."},
 {"replace_field",(PyCFunction)pydbf_replace_field,METH_VARARGS,"Replace one field."},
 {"delete",(PyCFunction)pydbf_delete,METH_NOARGS,"Mark current record deleted."},
 {"recall",(PyCFunction)pydbf_recall,METH_NOARGS,"Recall current record."},
 {"pack",(PyCFunction)pydbf_pack,METH_NOARGS,"Pack table and rebuild indexes."},
 {"reindex",(PyCFunction)pydbf_reindex,METH_NOARGS,"Rebuild indexes."},
 {"erase",(PyCFunction)pydbf_erase,METH_VARARGS,"Erase table and companions."},
 {"index_on",(PyCFunction)pydbf_index_on,METH_VARARGS|METH_KEYWORDS,"Create/replace a structural CDX tag."},
 {"create_idx",(PyCFunction)pydbf_create_idx,METH_VARARGS,"Create an IDX index."},
 {"set_order_tag",(PyCFunction)pydbf_set_order_tag,METH_VARARGS,"Select a CDX tag."},
 {"set_order_idx",(PyCFunction)pydbf_set_order_idx,METH_VARARGS,"Select an IDX file."},
 {"set_order_off",(PyCFunction)pydbf_set_order_off,METH_NOARGS,"Use natural record order."},
 {"flush",(PyCFunction)pydbf_flush,METH_NOARGS,"Flush DBF/FPT/index files."},
 {"set_read_only",(PyCFunction)pydbf_set_read_only,METH_VARARGS,"Set read-only mode (before use/create)."},
 {"set_dos_fox",(PyCFunction)pydbf_set_dos_fox,METH_VARARGS,"Select DOS FoxPro 2.6 DBF/FPT format."},
 {"set_language_driver",(PyCFunction)pydbf_set_language_driver,METH_VARARGS,"Set DBF language driver byte."},
 {"letter_pair",(PyCFunction)pydbf_letter_pair,METH_VARARGS,"Add a codepage lower/upper byte pair."},
 {"read_binary",(PyCFunction)pydbf_read_binary,METH_VARARGS,"Read a whole binary file."},
 {"write_binary",(PyCFunction)pydbf_write_binary,METH_VARARGS,"Write a whole binary file."},
 {"field_count",(PyCFunction)pydbf_field_count,METH_NOARGS,"Number of fields."},
 {"record_count",(PyCFunction)pydbf_record_count,METH_NOARGS,"Number of records."},
 {"recno",(PyCFunction)pydbf_recno,METH_NOARGS,"Current 1-based record number, 0 at BOF."},
 {"is_eof",(PyCFunction)pydbf_is_eof,METH_NOARGS,"EOF() state."},
 {"is_bof",(PyCFunction)pydbf_is_bof,METH_NOARGS,"BOF() state."},
 {"is_deleted",(PyCFunction)pydbf_is_deleted,METH_NOARGS,"DELETED() state."},
 {NULL,NULL,0,NULL}
};
static PyTypeObject PyDbfType = {
 PyVarObject_HEAD_INIT(NULL,0)
 .tp_name="foxdbf.DBF",
 .tp_basicsize=sizeof(PyDbf),
 .tp_flags=Py_TPFLAGS_DEFAULT,
 .tp_doc="FoxPro DBF/FPT/CDX/IDX table handle",
 .tp_new=PyType_GenericNew,
 .tp_init=(initproc)pydbf_init,
 .tp_dealloc=(destructor)pydbf_dealloc,
 .tp_methods=pydbf_methods
};
static PyModuleDef moduledef = {
 PyModuleDef_HEAD_INIT, "foxdbf",
 "FoxPro DBF/FPT/CDX/IDX Python extension.", -1, NULL
};
PyMODINIT_FUNC PyInit_foxdbf(void)
{
 PyObject *m;
 if(PyType_Ready(&PyDbfType)<0)return NULL;
 m=PyModule_Create(&moduledef); if(!m)return NULL;
 Py_INCREF(&PyDbfType);
 if(PyModule_AddObject(m,"DBF",(PyObject*)&PyDbfType)<0){Py_DECREF(&PyDbfType);Py_DECREF(m);return NULL;}
 return m;
}
