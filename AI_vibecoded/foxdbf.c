#include "foxdbf.h"

/* ===================================================================== */
/*  samples                                                              */
/*  gcc foxdbf.c -o foxdbf.exe                                           */
/* ===================================================================== */

static void list_table(Dbf *db, const char *name)
{
    int i;
    if (!dbf_use(db, name)) return;
    printf("\n%s, %lld record(s)\n", db->alias, (long long)db->reccount);
    for (dbf_go_top(db); !db->eof; dbf_skip(db, 1))
        for (i = 0; i < db->fcount; i++)
            printf("  %-8s %c  [%s]\n", db->field[i].name, db->field[i].type, db->field[i].value);
    dbf_close(db);
}

/* all records in the current order */
static void list_people(Dbf *db, const char *title)
{
    printf("\n%s (order %s)\n", title, db->order[0] ? db->order : "none");
    for (dbf_go_top(db); !db->eof; dbf_skip(db, 1))
        printf("  %c rec %lld  [%s] age %s  [%s]\n", db->deleted ? '*' : ' ',
               (long long)db->recno, db->field[0].value, db->field[1].value,
               db->field[2].value);
}

static void add_person(Dbf *db, const char *name, int age, const char *notes)
{
    field_set_str(&db->field[0], name);
    field_set_long(&db->field[1], age);
    field_set_str(&db->field[2], notes);
    dbf_insert(db);
}

/* CDX tags, REINDEX, PACK and ERASE */
static void cdx_samples(Dbf *db)
{
    if (!dbf_create(db, "SAMPLE4.DBF", "Name C(12), Age N(3), Notes M")) return;

    add_person(db, "Mickey", 95, "mouse");
    add_person(db, "donald", 90, "duck");

    /* INDEX ON ... TAG ..., records already there are indexed */
    dbf_index_on(db, "NAME", "UPPER(Name)", NULL, 0, 0);
    dbf_index_on(db, "AGE", "Age", NULL, 0, 1);             /* DESCENDING */
    dbf_index_on(db, "ADULT", "Name", "Age >= 18", 0, 0);   /* FOR */

    /* the tags follow all changes */
    add_person(db, "Huey", 8, "nephew");
    add_person(db, "Goofy", 93, "friend");

    dbf_set_order_tag(db, "NAME");
    list_people(db, "by name");
    dbf_set_order_tag(db, "AGE");
    list_people(db, "by age, descending");

    dbf_set_order_tag(db, "NAME");
    field_set_str(&db->field[0], "Goofy");
    if (dbf_seek(db)) {
        printf("\nSEEK Goofy: record %lld\n", (long long)db->recno);
        field_set_str(&db->field[0], "Pluto");
        dbf_replace(db);
    }
    field_set_str(&db->field[0], "donald");
    if (dbf_seek(db)) dbf_delete(db);
    list_people(db, "after replace and delete");

    dbf_pack(db);                       /* removes deleted, reindexes */
    list_people(db, "after PACK");

    dbf_reindex(db);
    dbf_set_order_tag(db, "ADULT");
    list_people(db, "after REINDEX, FOR Age >= 18");
    dbf_close(db);

    /* ERASE: SAMPLE5.DBF, .CDX, .IDX and .FPT */
    if (dbf_create(db, "SAMPLE5.DBF", "Name C(5), Notes M")) {
        dbf_index_on(db, "NAME", "Name", NULL, 0, 0);
        dbf_create_idx(db, "SAMPLE5.IDX", "Name");
        printf("\nERASE SAMPLE5: %s\n", dbf_erase(db, "SAMPLE5.DBF") ? "done" : "failed");
    }
}

/* a few other functions, on a table of their own */
static void more_samples(Dbf *db)
{
    int name, born, ok;

    if (!dbf_create(db, "SAMPLE3.DBF", "Name C(10), Born T, Active L")) return;
    name = dbf_field_index(db, "Name");
    born = dbf_field_index(db, "Born");
    ok = dbf_field_index(db, "Active");

    dbf_append_blank(db);
    field_set_str(&db->field[name], "Donald");
    field_set_str(&db->field[born], "09.06.1934 12:30:00");
    field_set_bool(&db->field[ok], 1);
    dbf_replace(db);

    dbf_append_blank(db);
    field_set_str(&db->field[name], "Goofy");
    dbf_replace_field(db, name);
    dbf_delete(db);

    printf("\n%s\n", db->alias);
    for (dbf_go_top(db); !db->eof; dbf_skip(db, 1))
        printf("  %c [%s] [%s] %s\n", db->deleted ? '*' : ' ', db->field[name].value,
               db->field[born].value, field_bool(&db->field[ok]) ? ".T." : ".F.");
    dbf_close(db);
}

int main(void)
{
    static Dbf db;
    int k;

    dbf_init(&db);

    if (!dbf_create(&db, "SAMPLE1.DBF",
            "Npk N(10), Name C(20), Rating F(5,2), Birth D, Notes M, ieee B(8,4), Id I, Salary Y"))
        return 1;

    field_set_long(&db.field[0], 1);
    field_set_str(&db.field[1], "Mickey");
    field_set_double(&db.field[2], 3.15);
    field_set_str(&db.field[3], "20050328");
    field_set_str(&db.field[4], "Some notes about.");
    field_set_double(&db.field[5], -9.1678);
    field_set_long(&db.field[6], -2999999);
    field_set_double(&db.field[7], 3000.25);
    dbf_insert(&db);                    /* replace all fields in database */

    db.dos_fox = 1;
    if (!dbf_create(&db, "SAMPLE2.DBF", "Npk N(10), Name C(20), Rating F(5,2), Birth D, Notes M"))
        return 1;

    field_set_long(&db.field[0], 1);
    field_set_str(&db.field[1], "Billy");
    field_set_double(&db.field[2], 8.15);
    field_set_str(&db.field[3], "20150101");
    field_set_str(&db.field[4], "This is for DOS FOXPRO 2.6x");
    dbf_insert(&db);

    dbf_close(&db);
    db.dos_fox = 0;

    if (!dbf_create(&db, "I.DBF", "Numb N(10)")) return 1;
    if (!dbf_create_idx(&db, "I.IDX", "Numb")) return 1;  /* INDEX ON Numb */

    for (k = 0; k < 100; k++) {         /* append 100 indexed records */
        field_set_long(&db.field[0], k);
        dbf_insert(&db);
    }
    for (k = 99; k >= 0; k--) {         /* find all by key, replace with 5000-value */
        field_set_long(&db.field[0], k);
        if (dbf_seek(&db)) {
            field_set_long(&db.field[0], 5000 - k);
            dbf_replace(&db);
        } else
            printf("Not found?! Should be.\n");
    }
    for (k = 4901; k <= 5000; k++) {    /* find new values to verify the index */
        field_set_long(&db.field[0], k);
        if (dbf_seek(&db)) printf("Seek %d, record %lld\n", k, (long long)db.recno);
        else printf("Not found?! Should be.\n");
    }
    dbf_close(&db);

    db.read_only = 1;                   /* to be sure for reading only */
    if (!dbf_use(&db, "I.DBF")) return 1;
    dbf_set_order_idx(&db, "I.IDX");
    dbf_go_top(&db);                    /* scan all in index order */
    while (!db.eof) {                   /* values ascend, record numbers descend */
        long long v = (long long)field_long(&db.field[dbf_field_index(&db, "Numb")]);
        printf("Numb = %lld, record %lld\n", v, (long long)db.recno);
        dbf_skip(&db, 1);
    }
    dbf_close(&db);
    db.read_only = 0;                   /* set writing mode on */

    /* Verify in FoxPro by commands
     *   USE I
     *   SET INDEX TO I.IDX
     *   BROW
     */

    list_table(&db, "SAMPLE1.DBF");     /* read the samples back */
    db.dos_fox = 1;
    list_table(&db, "SAMPLE2.DBF");
    db.dos_fox = 0;
    more_samples(&db);
    cdx_samples(&db);

    /* functions not used above */
    (void)dbf_go_bottom; (void)dbf_recall;
    (void)dbf_read_binary_file; (void)dbf_write_binary_file;
    return 0;
}
