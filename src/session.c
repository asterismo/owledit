/* session.c - OwlEdit: los documentos de la vez anterior y los recientes
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 *
 * Este programa es software libre: podés redistribuirlo y/o modificarlo
 * bajo los términos de la Licencia Pública General GNU publicada por la
 * Free Software Foundation, versión 3 o (a tu elección) cualquier
 * versión posterior. Se distribuye SIN NINGUNA GARANTÍA. Ver COPYING.
 *
 * ~/.config/owledit/recent.conf: los últimos archivos abiertos, el más
 * nuevo primero, cada uno con dónde estaba el cursor, la primera línea
 * que se veía y los marcadores. Al volver a abrir uno (de cualquier
 * forma), queda como se lo dejó.
 *
 * ~/.config/owledit/session.conf: los documentos abiertos al salir y cuál
 * era el actual, para abrirlos de nuevo al arrancar (Preferencias →
 * Archivos). */
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <glib/gstdio.h>
#include "owledit.h"

#define RECENT_KEEP 30     /* se recuerda la posición de estos */
#define RECENT_SHOW 10     /* y estos van al menú */

typedef struct {
    char   *path;
    gint64  caret, first;
    char   *marks;      /* «3;17;120» (líneas, desde 0) */
} Recent;

static GList *recent;           /* Recent*, el más nuevo primero */
static gboolean loaded;

static char *
conf_file(const char *name)
{
    return g_build_filename(g_get_user_config_dir(), "owledit", name, NULL);
}

static void
recent_free(Recent *r)
{
    g_free(r->path);
    g_free(r->marks);
    g_free(r);
}

static void
load(void)
{
    GKeyFile *kf;
    char     *p, **groups;
    int       i;

    if (loaded)
        return;
    loaded = TRUE;
    kf = g_key_file_new();
    p  = conf_file("recent.conf");
    if (g_key_file_load_from_file(kf, p, 0, NULL)) {
        groups = g_key_file_get_groups(kf, NULL);
        for (i = 0; groups[i]; i++) {
            char   *uri = g_key_file_get_string(kf, groups[i], "uri", NULL);
            char   *path = uri ? g_filename_from_uri(uri, NULL, NULL) : NULL;
            Recent *r;
            g_free(uri);
            if (!path)
                continue;
            r = g_new0(Recent, 1);
            r->path  = path;
            r->caret = g_key_file_get_int64(kf, groups[i], "caret", NULL);
            r->first = g_key_file_get_int64(kf, groups[i], "first_line", NULL);
            r->marks = g_key_file_get_string(kf, groups[i], "markers", NULL);
            recent = g_list_append(recent, r);
        }
        g_strfreev(groups);
    }
    g_free(p);
    g_key_file_free(kf);
}

static void
save(void)
{
    GKeyFile *kf = g_key_file_new();
    GList    *l;
    char     *p = conf_file("recent.conf"), *dir = g_path_get_dirname(p), *data;
    gsize     len;
    int       i = 0;

    for (l = recent; l; l = l->next, i++) {
        Recent *r = l->data;
        char    g[16], *uri = g_filename_to_uri(r->path, NULL, NULL);
        if (!uri)
            continue;
        g_snprintf(g, sizeof g, "File%02d", i);
        g_key_file_set_string(kf, g, "uri", uri);
        g_key_file_set_int64(kf, g, "caret", r->caret);
        g_key_file_set_int64(kf, g, "first_line", r->first);
        if (r->marks && *r->marks)
            g_key_file_set_string(kf, g, "markers", r->marks);
        g_free(uri);
    }
    data = g_key_file_to_data(kf, &len, NULL);
    g_mkdir_with_parents(dir, 0700);
    util_write_atomic(p, data, len, NULL);
    g_free(data);
    g_free(dir);
    g_free(p);
    g_key_file_free(kf);
}

static Recent *
find(const char *path, gboolean create)
{
    GList  *l;
    Recent *r;

    load();
    for (l = recent; l; l = l->next) {
        r = l->data;
        if (g_str_equal(r->path, path)) {
            /* al frente: es el más nuevo */
            recent = g_list_delete_link(recent, l);
            recent = g_list_prepend(recent, r);
            return r;
        }
    }
    if (!create)
        return NULL;
    r = g_new0(Recent, 1);
    r->path = g_strdup(path);
    recent = g_list_prepend(recent, r);
    while (g_list_length(recent) > RECENT_KEEP) {
        GList *last = g_list_last(recent);
        recent_free(last->data);
        recent = g_list_delete_link(recent, last);
    }
    return r;
}

/* Se cierra (o se sale con) un documento: dónde estaba. */
void
recent_add(OwlDoc *d)
{
    Recent  *r;
    GString *m;
    sptr_t   line = 0;

    if (!d->path)
        return;
    r = find(d->path, TRUE);
    r->caret = SSM(d, SCI_GETCURRENTPOS, 0, 0);
    r->first = SSM(d, SCI_DOCLINEFROMVISIBLE, SSM(d, SCI_GETFIRSTVISIBLELINE, 0, 0), 0);
    m = g_string_new(NULL);
    while ((line = SSM(d, SCI_MARKERNEXT, line, 1 << OWL_MARK)) >= 0) {
        g_string_append_printf(m, "%s%ld", m->len ? ";" : "", (long)line);
        line++;
    }
    g_free(r->marks);
    r->marks = g_string_free(m, FALSE);
    save();
}

/* Se abrió un archivo: si ya se lo conocía, a donde estaba. */
gboolean
recent_apply(OwlDoc *d)
{
    Recent *r;
    sptr_t  len, lines;

    if (!d->path)
        return FALSE;
    r = find(d->path, TRUE);
    save();
    if (!r->caret && !r->first && !r->marks)
        return FALSE;
    len = SSM(d, SCI_GETLENGTH, 0, 0);
    lines = SSM(d, SCI_GETLINECOUNT, 0, 0);
    if (r->marks) {
        char **v = g_strsplit(r->marks, ";", -1);
        int    i;
        for (i = 0; v[i]; i++) {
            long l = strtol(v[i], NULL, 10);
            if (*v[i] && l >= 0 && l < lines)
                SSM(d, SCI_MARKERADD, l, OWL_MARK);
        }
        g_strfreev(v);
    }
    SSM(d, SCI_SETEMPTYSELECTION, MIN(r->caret, len), 0);
    SSM(d, SCI_SETFIRSTVISIBLELINE, SSM(d, SCI_VISIBLEFROMDOCLINE, MIN(r->first, lines - 1), 0), 0);
    return TRUE;
}

/* Las rutas para el menú (las que todavía existen), la más nueva primero. */
char **
recent_list(int *n)
{
    GPtrArray *a = g_ptr_array_new();
    GList     *l;

    load();
    for (l = recent; l && a->len < RECENT_SHOW; l = l->next) {
        Recent *r = l->data;
        if (g_file_test(r->path, G_FILE_TEST_IS_REGULAR))
            g_ptr_array_add(a, g_strdup(r->path));
    }
    if (n)
        *n = (int)a->len;
    g_ptr_array_add(a, NULL);
    return (char **)g_ptr_array_free(a, FALSE);
}

void
recent_forget(const char *path)
{
    GList *l;
    load();
    for (l = recent; l; l = l->next) {
        Recent *r = l->data;
        if (g_str_equal(r->path, path)) {
            recent_free(r);
            recent = g_list_delete_link(recent, l);
            save();
            return;
        }
    }
}

void
recent_clear(void)
{
    load();
    g_list_free_full(recent, (GDestroyNotify)recent_free);
    recent = NULL;
    save();
}

/* ---- la sesión --------------------------------------------------------- */

void
session_save(OwlWindow *w)
{
    GKeyFile  *kf = g_key_file_new();
    GList     *docs = owl_window_docs(w), *l;
    GPtrArray *uris = g_ptr_array_new_with_free_func(g_free);
    OwlDoc    *cur = owl_window_current(w);
    int        current = 0;
    char      *p = conf_file("session.conf"), *dir = g_path_get_dirname(p), *data;
    gsize      len;

    for (l = docs; l; l = l->next) {
        OwlDoc *d = l->data;
        char   *uri;
        if (!d->path)
            continue;    /* los «sin título» no se pueden volver a abrir */
        recent_add(d);
        if (!(uri = g_filename_to_uri(d->path, NULL, NULL)))
            continue;
        if (d == cur)
            current = (int)uris->len;
        g_ptr_array_add(uris, uri);
    }
    g_list_free(docs);
    g_key_file_set_string_list(kf, "Session", "files", (const char * const *)uris->pdata, uris->len);
    g_key_file_set_integer(kf, "Session", "current", current);
    data = g_key_file_to_data(kf, &len, NULL);
    g_mkdir_with_parents(dir, 0700);
    util_write_atomic(p, data, len, NULL);
    g_free(data);
    g_free(dir);
    g_free(p);
    g_ptr_array_free(uris, TRUE);
    g_key_file_free(kf);
}

/* Abre los documentos de la vez anterior. Los archivos grandes no (abrir
 * un log de cientos de MB sin pedirlo sería pesado): quedan en Recientes. */
int
session_restore(OwlWindow *w)
{
    GKeyFile *kf = g_key_file_new();
    char     *p = conf_file("session.conf"), **uris;
    gsize     n = 0, i;
    int       opened = 0, current;
    OwlDoc   *cur = NULL;

    if (!g_key_file_load_from_file(kf, p, 0, NULL)) {
        g_free(p);
        g_key_file_free(kf);
        return 0;
    }
    uris = g_key_file_get_string_list(kf, "Session", "files", &n, NULL);
    current = g_key_file_get_integer(kf, "Session", "current", NULL);
    for (i = 0; i < n; i++) {
        char      *path = g_filename_from_uri(uris[i], NULL, NULL);
        GStatBuf   st;
        OwlDoc    *d;
        if (path && g_stat(path, &st) == 0 && S_ISREG(st.st_mode) && st.st_size < OWL_LARGE_FILE &&
            (d = owl_window_open(w, path, FALSE))) {
            opened++;
            /* cada uno a la derecha del anterior: el mismo orden */
            gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook),
                gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), d->page));
            if ((int)i == current)
                cur = d;
        }
        g_free(path);
    }
    if (cur)
        gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook),
            gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), cur->page));
    g_strfreev(uris);
    g_free(p);
    g_key_file_free(kf);
    return opened;
}
