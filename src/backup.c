/* backup.c - OwlEdit: copias de seguridad y recuperación
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 *
 * Este programa es software libre: podés redistribuirlo y/o modificarlo
 * bajo los términos de la Licencia Pública General GNU publicada por la
 * Free Software Foundation, versión 3 o (a tu elección) cualquier
 * versión posterior. Se distribuye SIN NINGUNA GARANTÍA. Ver COPYING.
 *
 * Cada OwlEdit abierto tiene su carpeta en ~/.cache/owledit/session-XXXXXX
 * con un archivo «lock» bloqueado con flock(): si el programa se cuelga o
 * lo matan, el sistema suelta el bloqueo solo, y el próximo OwlEdit sabe
 * que esa sesión quedó huérfana y ofrece recuperar sus documentos.
 *
 * Por cada documento con cambios sin guardar, unos segundos después de la
 * última tecla (y como mucho el triple, aunque se siga escribiendo):
 *   doc-N.info     qué archivo era, codificación, fin de línea, cursor…
 *   doc-N.text     el texto entero, como está en el editor (UTF-8)
 * o, para los archivos grandes (copiar cientos de MB cada pocos segundos
 * sería mucho para una PC de 4 GB):
 *   doc-N.journal  la lista de cambios (insertar o borrar en tal posición)
 *                  que, aplicada al archivo del disco, da el texto editado.
 * Todo se escribe con temporal + fsync + rename, o agregando al final con
 * fdatasync; al guardar o cerrar el documento, su copia se borra. */
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <glib/gstdio.h>
#include "owledit.h"

#define JOURNAL_MAGIC "OWLJ1\n"

static char *cache_dir;     /* ~/.cache/owledit */
static char *session;       /* la carpeta de esta sesión; NULL: sin copias */
static int   session_lock = -1;
static int   next_n;

/* ---------------------------------------------------------------------
 * la sesión
 * ------------------------------------------------------------------ */

/* abre y bloquea el «lock» de una sesión; -1 si otro OwlEdit la tiene */
static int
lock_session(const char *dir)
{
    char *p  = g_build_filename(dir, "lock", NULL);
    int   fd = g_open(p, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    g_free(p);
    if (fd < 0)
        return -1;
    if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

void
backup_init(void)
{
    char *tmpl;

    cache_dir = g_build_filename(g_get_user_cache_dir(), "owledit", NULL);
    if (g_mkdir_with_parents(cache_dir, 0700) != 0)
        goto fail;
    g_chmod(cache_dir, 0700);    /* las copias pueden tener cualquier cosa */
    tmpl = g_build_filename(cache_dir, "session-XXXXXX", NULL);
    if (!g_mkdtemp_full(tmpl, 0700)) {
        g_free(tmpl);
        goto fail;
    }
    session = tmpl;
    session_lock = lock_session(session);
    if (session_lock < 0)
        goto fail;
    {
        char pid[32];
        int  n = g_snprintf(pid, sizeof pid, "%ld\n", (long)getpid());
        /* el número es solo para mirarlo a mano; si no se escribe, da igual */
        if (write(session_lock, pid, (size_t)n) < 0) {
        }
    }
    return;
fail:
    g_warning("OwlEdit: %s: %s", _("no backup copies"), g_strerror(errno));
    g_free(session);
    session = NULL;
}

/* borra una carpeta de sesión (solo tiene archivos, sin subcarpetas) */
static void
remove_dir(const char *dir)
{
    GDir       *gd = g_dir_open(dir, 0, NULL);
    const char *f;
    if (gd) {
        while ((f = g_dir_read_name(gd))) {
            char *p = g_build_filename(dir, f, NULL);
            g_unlink(p);
            g_free(p);
        }
        g_dir_close(gd);
    }
    g_rmdir(dir);
}

void
backup_end(void)
{
    if (!session)
        return;
    remove_dir(session);
    close(session_lock);
    session_lock = -1;
    g_free(session);
    session = NULL;
}

/* ---------------------------------------------------------------------
 * la copia de cada documento
 * ------------------------------------------------------------------ */

static char *
doc_file(const char *dir, int n, const char *ext)
{
    char  name[48];
    g_snprintf(name, sizeof name, "doc-%d.%s", n, ext);
    return g_build_filename(dir, name, NULL);
}

static void
unlink_doc(const char *dir, int n)
{
    static const char *ext[] = { "info", "text", "journal" };
    unsigned i;
    for (i = 0; i < G_N_ELEMENTS(ext); i++) {
        char *p = doc_file(dir, n, ext[i]);
        g_unlink(p);
        g_free(p);
    }
}

static void
remove_files(OwlDoc *d)
{
    if (session && d->backup_n && d->backup_on_disk)
        unlink_doc(session, d->backup_n);
    d->backup_on_disk = FALSE;
    d->journal_open = FALSE;
}

static gboolean
write_info(OwlDoc *d, GError **err)
{
    GKeyFile *kf = g_key_file_new();
    char     *data, *p;
    gsize     len;
    gboolean  ok;
    const char *g = "Backup";

    g_key_file_set_integer(kf, g, "version", 1);
    g_key_file_set_string(kf, g, "kind", d->large ? "journal" : "text");
    if (d->path) {
        char *uri = g_filename_to_uri(d->path, NULL, NULL);
        if (uri)
            g_key_file_set_string(kf, g, "uri", uri);
        g_free(uri);
    }
    if (d->name)
        g_key_file_set_string(kf, g, "name", d->name);
    g_key_file_set_string(kf, g, "encoding", d->encoding);
    g_key_file_set_boolean(kf, g, "bom", d->bom);
    g_key_file_set_integer(kf, g, "eol", (int)SSM(d, SCI_GETEOLMODE, 0, 0));
    if (d->ft)
        g_key_file_set_string(kf, g, "filetype", d->ft->id);
    g_key_file_set_int64(kf, g, "caret", SSM(d, SCI_GETCURRENTPOS, 0, 0));
    g_key_file_set_int64(kf, g, "first_line", SSM(d, SCI_GETFIRSTVISIBLELINE, 0, 0));
    g_key_file_set_int64(kf, g, "time", g_get_real_time() / G_USEC_PER_SEC);
    /* cómo estaba el archivo: para el diario, sobre cuál se aplica; para
     * el texto, para avisar si después de la copia lo cambió otro */
    if (d->large) {
        g_key_file_set_uint64(kf, g, "disk_ino", d->jbase_ino);
        g_key_file_set_uint64(kf, g, "disk_size", d->jbase_size);
        g_key_file_set_int64(kf, g, "disk_mtime", d->jbase_mtime);
    } else if (d->disk_known) {
        g_key_file_set_uint64(kf, g, "disk_ino", d->disk_ino);
        g_key_file_set_uint64(kf, g, "disk_size", d->disk_size);
        g_key_file_set_int64(kf, g, "disk_mtime", d->disk_mtime);
    }
    data = g_key_file_to_data(kf, &len, NULL);
    p = doc_file(session, d->backup_n, "info");
    ok = util_write_atomic(p, data, len, err);
    g_free(p);
    g_free(data);
    g_key_file_free(kf);
    return ok;
}

/* agrega al diario los cambios que estaban en memoria */
static gboolean
write_journal(OwlDoc *d, GError **err)
{
    char    *p = doc_file(session, d->backup_n, "journal");
    int      fd;
    gboolean ok;

    if (!d->journal_open)
        fd = g_open(p, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    else
        fd = g_open(p, O_WRONLY | O_APPEND | O_CLOEXEC, 0600);
    if (fd < 0) {
        int e = errno;
        g_set_error(err, G_FILE_ERROR, g_file_error_from_errno(e), "%s", g_strerror(e));
        g_free(p);
        return FALSE;
    }
    ok = (d->journal_open || util_write_all(fd, JOURNAL_MAGIC, strlen(JOURNAL_MAGIC))) &&
         (!d->journal || util_write_all(fd, d->journal->str, d->journal->len)) &&
         fdatasync(fd) == 0;
    if (!ok) {
        int e = errno;
        g_set_error(err, G_FILE_ERROR, g_file_error_from_errno(e), "%s", g_strerror(e));
        /* lo que quedó a medias no sirve: la próxima vez, de nuevo entero no
         * se puede (no está más en memoria), así que se avisa y se sigue */
    } else {
        d->journal_open = TRUE;
        if (d->journal)
            g_string_truncate(d->journal, 0);
    }
    close(fd);
    g_free(p);
    return ok;
}

static gboolean
write_backup(OwlDoc *d, GError **err)
{
    d->backup_first = 0;
    if (!session)
        return TRUE;
    if (!d->modified) {
        /* volvió a estar como en el disco: no hace falta copia, y el
         * diario puede empezar de cero */
        remove_files(d);
        if (d->journal)
            g_string_truncate(d->journal, 0);
        return TRUE;
    }
    if (!d->backup_n)
        d->backup_n = ++next_n;
    if (d->large) {
        if (!write_journal(d, err))
            return FALSE;
    } else {
        const char *text = (const char *)SSM(d, SCI_GETCHARACTERPOINTER, 0, 0);
        gsize       len  = (gsize)SSM(d, SCI_GETLENGTH, 0, 0);
        char       *p    = doc_file(session, d->backup_n, "text");
        gboolean    ok   = util_write_atomic(p, text, len, err);
        g_free(p);
        if (!ok)
            return FALSE;
    }
    if (!write_info(d, err))
        return FALSE;
    d->backup_on_disk = TRUE;
    return TRUE;
}

static gboolean
backup_timeout(gpointer data)
{
    OwlDoc *d = data;
    GError *err = NULL;

    d->backup_timer = 0;
    if (!write_backup(d, &err)) {
        char *msg = g_strdup_printf(_("Could not write the backup copy: %s"),
                                    err ? err->message : g_strerror(errno));
        owl_window_flash(d->win, msg);
        g_free(msg);
        g_clear_error(&err);
    }
    return FALSE;
}

void
backup_schedule(OwlDoc *d)
{
    gint64 now, wait;

    if (!session || prefs.backup_delay <= 0)
        return;
    now = g_get_monotonic_time();
    if (!d->backup_first)
        d->backup_first = now;
    /* unos segundos después de la última tecla, pero si se sigue
     * escribiendo sin parar, igual como mucho el triple */
    wait = (gint64)prefs.backup_delay * G_USEC_PER_SEC;
    wait = MIN(wait, d->backup_first + 3 * wait - now);
    if (wait < 0)
        wait = 0;
    if (d->backup_timer)
        g_source_remove(d->backup_timer);
    d->backup_timer = g_timeout_add((guint)(wait / 1000), backup_timeout, d);
}

static void
journal_add(OwlDoc *d, char op, sptr_t pos, sptr_t len, const char *text)
{
    guint64 v;
    if (!d->journal)
        d->journal = g_string_new(NULL);
    g_string_append_c(d->journal, op);
    v = (guint64)pos;
    g_string_append_len(d->journal, (const char *)&v, sizeof v);
    v = (guint64)len;
    g_string_append_len(d->journal, (const char *)&v, sizeof v);
    if (text)
        g_string_append_len(d->journal, text, len);
}

void
backup_doc_modified(OwlDoc *d, const SCNotification *n)
{
    if (!session || prefs.backup_delay <= 0)
        return;
    if (!(n->modificationType & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT)))
        return;
    if (d->large) {
        if (n->modificationType & SC_MOD_INSERTTEXT)
            journal_add(d, 'I', n->position, n->length, n->text);
        else
            journal_add(d, 'D', n->position, n->length, NULL);
    }
    backup_schedule(d);
}

void
backup_doc_reset(OwlDoc *d)
{
    if (d->backup_timer) {
        g_source_remove(d->backup_timer);
        d->backup_timer = 0;
    }
    d->backup_first = 0;
    remove_files(d);
    if (d->journal)
        g_string_truncate(d->journal, 0);
    /* el diario que empiece ahora se aplica sobre el archivo tal como está */
    d->jbase_ino   = d->disk_ino;
    d->jbase_size  = d->disk_size;
    d->jbase_mtime = d->disk_mtime;
}

void
backup_doc_forget(OwlDoc *d)
{
    if (d->backup_timer)
        g_source_remove(d->backup_timer);
    d->backup_timer = 0;
    remove_files(d);
    if (d->journal)
        g_string_free(d->journal, TRUE);
    d->journal = NULL;
}

void
backup_flush_all(OwlWindow *w)
{
    GList *docs = owl_window_docs(w), *l;
    for (l = docs; l; l = l->next) {
        OwlDoc *d = l->data;
        if (d->backup_timer) {
            g_source_remove(d->backup_timer);
            d->backup_timer = 0;
        }
        if (d->modified)
            write_backup(d, NULL);
    }
    g_list_free(docs);
}

/* ---------------------------------------------------------------------
 * recuperar: lo que dejaron las sesiones que no terminaron bien
 * ------------------------------------------------------------------ */

enum { ST_OK, ST_NEVER_SAVED, ST_CHANGED, ST_GONE, ST_CANNOT };

typedef struct {
    char     *dir;           /* la carpeta de la sesión huérfana */
    int       n;
    GKeyFile *kf;
    char     *path;          /* NULL: nunca se guardó */
    char     *name;
    gboolean  journal;
    gint64    time;
    int       state;
} Entry;

static void
entry_free(Entry *e)
{
    g_free(e->dir);
    g_key_file_free(e->kf);
    g_free(e->path);
    g_free(e->name);
    g_free(e);
}

/* ¿el archivo está como cuando se hizo la copia? */
static int
disk_state(Entry *e)
{
    struct stat st;
    GError *x = NULL;
    guint64 ino, size;
    gint64  mt;

    if (!e->path)
        return ST_NEVER_SAVED;
    if (g_stat(e->path, &st) != 0)
        return e->journal ? ST_CANNOT : ST_GONE;
    ino  = g_key_file_get_uint64(e->kf, "Backup", "disk_ino", &x);
    size = g_key_file_get_uint64(e->kf, "Backup", "disk_size", x ? NULL : &x);
    mt   = g_key_file_get_int64(e->kf, "Backup", "disk_mtime", x ? NULL : &x);
    if (x) {
        g_error_free(x);
        return e->journal ? ST_CANNOT : ST_CHANGED;
    }
    if ((guint64)st.st_ino != ino || (guint64)st.st_size != size ||
        (gint64)st.st_mtim.tv_sec * 1000000000 + st.st_mtim.tv_nsec != mt)
        return e->journal ? ST_CANNOT : ST_CHANGED;
    return ST_OK;
}

/* por sesión, y adentro en el orden en que se abrieron los documentos */
static gint
entry_cmp(gconstpointer a, gconstpointer b)
{
    const Entry *x = a, *y = b;
    int c = strcmp(x->dir, y->dir);
    return c ? c : x->n - y->n;
}

/* las copias de las sesiones huérfanas; las bloquea (locks) para que otro
 * OwlEdit que arranque al mismo tiempo no las ofrezca también */
static GList *
scan(GArray *locks)
{
    GList      *entries = NULL;
    GDir       *gd;
    const char *f;

    if (!cache_dir || !(gd = g_dir_open(cache_dir, 0, NULL)))
        return NULL;
    while ((f = g_dir_read_name(gd))) {
        char       *dir;
        GDir       *sd;
        const char *g;
        int         fd, found = 0;

        if (!g_str_has_prefix(f, "session-"))
            continue;
        dir = g_build_filename(cache_dir, f, NULL);
        if ((session && g_str_equal(dir, session)) || !g_file_test(dir, G_FILE_TEST_IS_DIR) ||
            (fd = lock_session(dir)) < 0) {
            g_free(dir);   /* la nuestra, o la de un OwlEdit abierto */
            continue;
        }
        if ((sd = g_dir_open(dir, 0, NULL))) {
            while ((g = g_dir_read_name(sd))) {
                int       n;
                char     *p, *uri;
                GKeyFile *kf;
                Entry    *e;
                char     *kind;

                if (sscanf(g, "doc-%d.info", &n) != 1 || !g_str_has_suffix(g, ".info"))
                    continue;
                kf = g_key_file_new();
                p  = g_build_filename(dir, g, NULL);
                if (!g_key_file_load_from_file(kf, p, 0, NULL)) {
                    g_free(p);
                    g_key_file_free(kf);
                    continue;
                }
                g_free(p);
                kind = g_key_file_get_string(kf, "Backup", "kind", NULL);
                e = g_new0(Entry, 1);
                e->dir  = g_strdup(dir);
                e->n    = n;
                e->kf   = kf;
                e->journal = g_strcmp0(kind, "journal") == 0;
                g_free(kind);
                uri = g_key_file_get_string(kf, "Backup", "uri", NULL);
                if (uri)
                    e->path = g_filename_from_uri(uri, NULL, NULL);
                g_free(uri);
                e->name = g_key_file_get_string(kf, "Backup", "name", NULL);
                if (!e->name)
                    e->name = e->path ? util_display_name(e->path) : g_strdup(_("untitled"));
                e->time = g_key_file_get_int64(kf, "Backup", "time", NULL);
                /* sin el texto o el diario, la copia no sirve */
                p = doc_file(dir, n, e->journal ? "journal" : "text");
                if (!g_file_test(p, G_FILE_TEST_IS_REGULAR) || (e->journal && !e->path)) {
                    g_free(p);
                    entry_free(e);
                    unlink_doc(dir, n);
                    continue;
                }
                g_free(p);
                e->state = disk_state(e);
                entries = g_list_prepend(entries, e);
                found++;
            }
            g_dir_close(sd);
        }
        if (found) {
            g_array_append_val(locks, fd);
        } else {
            remove_dir(dir);    /* una sesión que terminó mal sin nada para recuperar */
            close(fd);
        }
        g_free(dir);
    }
    g_dir_close(gd);
    return g_list_sort(entries, entry_cmp);
}

static void
entry_delete(Entry *e)
{
    unlink_doc(e->dir, e->n);
}

/* ¿queda algo en esa sesión? si no, se borra la carpeta */
static void
tidy_dir(const char *dir)
{
    GDir       *gd = g_dir_open(dir, 0, NULL);
    const char *f;
    gboolean    docs = FALSE;
    if (!gd)
        return;
    while ((f = g_dir_read_name(gd)))
        if (g_str_has_prefix(f, "doc-"))
            docs = TRUE;
    g_dir_close(gd);
    if (!docs)
        remove_dir(dir);
}

/* el diario: «I» posición largo texto, o «D» posición largo */
static gboolean
apply_journal(OwlDoc *d, const char *file, GError **err)
{
    GMappedFile *mf = g_mapped_file_new(file, FALSE, err);
    const char  *p, *end;
    gboolean     ok = TRUE;

    if (!mf)
        return FALSE;
    p   = g_mapped_file_get_contents(mf);
    end = p + g_mapped_file_get_length(mf);
    if ((gsize)(end - p) < strlen(JOURNAL_MAGIC) || memcmp(p, JOURNAL_MAGIC, strlen(JOURNAL_MAGIC)) != 0) {
        ok = FALSE;
    } else {
        p += strlen(JOURNAL_MAGIC);
        SSM(d, SCI_BEGINUNDOACTION, 0, 0);
        /* si el último cambio quedó a medias (se cortó al escribir), se
         * deja de lado: se pierde solo ese */
        while (ok && end - p >= 17) {
            char    op = p[0];
            guint64 pos, len;
            sptr_t  doclen = SSM(d, SCI_GETLENGTH, 0, 0);
            memcpy(&pos, p + 1, 8);
            memcpy(&len, p + 9, 8);
            p += 17;
            if (op == 'I') {
                if ((guint64)(end - p) < len)
                    break;
                if (pos > (guint64)doclen) {
                    ok = FALSE;
                    break;
                }
                SSM(d, SCI_SETTARGETRANGE, pos, pos);
                SSM(d, SCI_REPLACETARGET, len, p);
                p += len;
            } else if (op == 'D' && pos + len <= (guint64)doclen) {
                SSM(d, SCI_DELETERANGE, pos, len);
            } else {
                ok = FALSE;
            }
        }
        SSM(d, SCI_ENDUNDOACTION, 0, 0);
        if (!ok)
            SSM(d, SCI_UNDO, 0, 0);
    }
    g_mapped_file_unref(mf);
    if (!ok)
        g_set_error(err, OWL_DOC_ERROR, OWL_DOC_ERROR_ENCODING, "%s",
                    _("The list of changes is damaged."));
    return ok;
}

static OwlDoc *
recover_one(OwlWindow *w, Entry *e, GError **err)
{
    OwlDoc  *d;
    char    *file = doc_file(e->dir, e->n, e->journal ? "journal" : "text");
    char    *enc, *ftid;
    gboolean bom;
    gint64   caret, first;

    if (e->journal) {
        if (disk_state(e) != ST_OK) {
            g_set_error(err, OWL_DOC_ERROR, OWL_DOC_ERROR_ENCODING, "%s",
                        _("The file changed on the disk after the copy, so the list of "
                          "changes cannot be applied."));
            g_free(file);
            return NULL;
        }
        d = owl_window_open(w, e->path, FALSE);
        if (!d) {
            g_free(file);
            return NULL;     /* owl_window_open ya avisó */
        }
        if (d->modified) {
            g_set_error(err, OWL_DOC_ERROR, OWL_DOC_ERROR_ENCODING, "%s",
                        _("The file is already open with changes."));
            g_free(file);
            return NULL;
        }
        if (!apply_journal(d, file, err)) {
            g_free(file);
            return NULL;
        }
    } else {
        char *text;
        gsize len;
        if (!g_file_get_contents(file, &text, &len, err)) {
            g_free(file);
            return NULL;
        }
        if (e->path && g_file_test(e->path, G_FILE_TEST_IS_REGULAR)) {
            /* se abre el del disco y se reemplaza todo en un solo paso:
             * con Deshacer se vuelve a cómo está en el disco */
            d = owl_window_open(w, e->path, FALSE);
            if (!d) {
                g_free(text);
                g_free(file);
                return NULL;
            }
            SSM(d, SCI_BEGINUNDOACTION, 0, 0);
            SSM(d, SCI_TARGETWHOLEDOCUMENT, 0, 0);
            SSM(d, SCI_REPLACETARGET, len, text);
            SSM(d, SCI_ENDUNDOACTION, 0, 0);
        } else {
            /* el «sin título» vacío del arranque sirve para el primero */
            GList *docs = owl_window_docs(w), *l;
            d = NULL;
            for (l = docs; l && !d; l = l->next)
                if (doc_is_pristine(l->data) && !((OwlDoc *)l->data)->backup_on_disk)
                    d = l->data;
            g_list_free(docs);
            if (d && !e->path) {
                SSM(d, SCI_APPENDTEXT, len, text);
                g_free(text);
                goto restore;
            }
            d = doc_new(w);
            if (!e->path) {
                /* si no queda ningún «sin título» abierto, este es el primero */
                gboolean any = FALSE;
                docs = owl_window_docs(w);
                for (l = docs; l; l = l->next)
                    any |= ((OwlDoc *)l->data)->untitled > 0;
                g_list_free(docs);
                if (!any)
                    w->next_untitled = 0;
            }
            if (e->path) {
                doc_set_path(d, e->path);
                d->meta_changed = TRUE;   /* el archivo ya no está: hay que guardarlo */
            }
            owl_window_add_doc(w, d, FALSE);
            /* se puede deshacer hasta el documento vacío (y así queda con cambios) */
            SSM(d, SCI_APPENDTEXT, len, text);
            if (e->path)
                doc_detect(d);
        }
        g_free(text);
    }
restore:
    g_free(file);

    /* como estaba: codificación, fin de línea, tipo, cursor */
    enc = g_key_file_get_string(e->kf, "Backup", "encoding", NULL);
    bom = g_key_file_get_boolean(e->kf, "Backup", "bom", NULL);
    if (enc && (g_ascii_strcasecmp(enc, d->encoding) != 0 || bom != d->bom)) {
        g_free(d->encoding);
        d->encoding = enc;
        d->bom = bom;
        d->meta_changed = TRUE;
    } else {
        g_free(enc);
    }
    if (g_key_file_has_key(e->kf, "Backup", "eol", NULL))
        SSM(d, SCI_SETEOLMODE, g_key_file_get_integer(e->kf, "Backup", "eol", NULL), 0);
    ftid = g_key_file_get_string(e->kf, "Backup", "filetype", NULL);
    if (ftid && !d->large && ft_by_id(ftid) && ft_by_id(ftid) != d->ft)
        ft_apply(d, ft_by_id(ftid));
    g_free(ftid);
    caret = g_key_file_get_int64(e->kf, "Backup", "caret", NULL);
    first = g_key_file_get_int64(e->kf, "Backup", "first_line", NULL);
    SSM(d, SCI_GOTOPOS, MIN(caret, SSM(d, SCI_GETLENGTH, 0, 0)), 0);
    SSM(d, SCI_SETFIRSTVISIBLELINE, first, 0);
    d->modified = d->sci_modified || d->meta_changed;
    owl_window_doc_changed(w, d);
    backup_schedule(d);
    return d;
}

/* ---- ver las diferencias con el archivo del disco ------------------- */

static void
show_diff(OwlWindow *w, GtkWindow *parent, Entry *e)
{
    char      *orig = NULL, *conv, *alloc = NULL, *tmp = NULL, *text, *out = NULL, *errs = NULL;
    gsize      len;
    gint       status = 0;
    int        fd;
    char      *enc = g_key_file_get_string(e->kf, "Backup", "encoding", NULL);
    gboolean   bom = g_key_file_get_boolean(e->kf, "Backup", "bom", NULL);
    char      *lab_disk, *lab_copy;
    GtkWidget *dlg, *sw, *tv;
    GtkTextBuffer *buf;
    GError    *err = NULL;

    if (!g_file_get_contents(e->path, &orig, &len, &err)) {
        dialog_error(w, _("Could not compare"), err->message);
        g_error_free(err);
        g_free(enc);
        return;
    }
    /* el del disco, pasado a UTF-8 como la copia */
    conv = orig;
    if (enc && g_ascii_strcasecmp(enc, "UTF-8") != 0) {
        gsize skip = bom ? 2 : 0, n;
        char *c = g_convert(orig + MIN(skip, len), len - MIN(skip, len), "UTF-8", enc, NULL, &n, NULL);
        if (c) {
            conv = alloc = c;
            len = n;
        }
    } else if (bom && len >= 3) {
        conv = orig + 3;
        len -= 3;
    }
    fd = g_file_open_tmp("owledit-diff-XXXXXX", &tmp, NULL);
    if (fd >= 0) {
        util_write_all(fd, conv, len);
        close(fd);
    }
    g_free(alloc);
    g_free(orig);
    g_free(enc);

    text = doc_file(e->dir, e->n, "text");
    lab_disk = g_strdup_printf(_("%s (on the disk)"), e->name);
    lab_copy = g_strdup_printf(_("%s (backup copy)"), e->name);
    {
        char *argv[] = { "diff", "-u", "--label", lab_disk, "--label", lab_copy, tmp, text, NULL };
        if (!tmp || !g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL,
                                  &out, &errs, &status, &err) ||
            (WIFEXITED(status) && WEXITSTATUS(status) > 1)) {
            dialog_error(w, _("Could not compare"),
                         err ? err->message : (errs && *errs ? errs : _("The «diff» program failed.")));
            g_clear_error(&err);
            goto done;
        }
    }

    dlg = gtk_dialog_new_with_buttons(_("Differences"), parent,
                                      GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                      GTK_STOCK_CLOSE, GTK_RESPONSE_CLOSE, NULL);
    gtk_window_set_default_size(GTK_WINDOW(dlg), 720, 480);
    tv = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(tv), FALSE);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(tv), 4);
    {
        PangoFontDescription *fd2 = pango_font_description_from_string(prefs.font ? prefs.font : "Monospace 10");
        gtk_widget_modify_font(tv, fd2);
        pango_font_description_free(fd2);
    }
    buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv));
    gtk_text_buffer_create_tag(buf, "add", "paragraph-background", "#dcf5d6", NULL);
    gtk_text_buffer_create_tag(buf, "del", "paragraph-background", "#f8d7d7", NULL);
    gtk_text_buffer_create_tag(buf, "hunk", "foreground", "#3465a4", "weight", PANGO_WEIGHT_BOLD, NULL);
    if (!out || !*out) {
        gtk_text_buffer_set_text(buf, _("The backup copy is the same as the file on the disk."), -1);
    } else {
        char      **lines = g_strsplit(out, "\n", -1);
        int         i;
        GtkTextIter it;
        for (i = 0; lines[i]; i++) {
            const char *tag = NULL;
            char       *l;
            if (!lines[i + 1] && !*lines[i])
                break;
            l = g_utf8_make_valid(lines[i], -1);
            if (g_str_has_prefix(l, "@@")) tag = "hunk";
            else if (l[0] == '+' && i > 1) tag = "add";
            else if (l[0] == '-' && i > 1) tag = "del";
            gtk_text_buffer_get_end_iter(buf, &it);
            if (tag)
                gtk_text_buffer_insert_with_tags_by_name(buf, &it, l, -1, tag, NULL);
            else
                gtk_text_buffer_insert(buf, &it, l, -1);
            gtk_text_buffer_get_end_iter(buf, &it);
            gtk_text_buffer_insert(buf, &it, "\n", 1);
            g_free(l);
        }
        g_strfreev(lines);
    }
    sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sw), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sw), tv);
    gtk_container_set_border_width(GTK_CONTAINER(sw), 6);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dlg))), sw, TRUE, TRUE, 0);
    gtk_widget_show_all(dlg);
    gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
done:
    if (tmp) {
        g_unlink(tmp);
        g_free(tmp);
    }
    g_free(text);
    g_free(lab_disk);
    g_free(lab_copy);
    g_free(out);
    g_free(errs);
}

/* ---- el diálogo ----------------------------------------------------- */

enum { COL_PICK, COL_CAN, COL_DOC, COL_TIME, COL_NOTE, COL_ENTRY, N_COLS };
enum { RESP_DIFF = 1, RESP_DISCARD = 2 };

static char *
format_time(gint64 t)
{
    GDateTime *dt  = g_date_time_new_from_unix_local(t);
    GDateTime *now = g_date_time_new_now_local();
    char      *s;
    if (!dt)
        s = g_strdup("");
    else if (g_date_time_get_year(dt) == g_date_time_get_year(now) &&
             g_date_time_get_day_of_year(dt) == g_date_time_get_day_of_year(now))
        s = g_date_time_format(dt, _("today %H:%M"));
    else
        s = g_date_time_format(dt, "%x %H:%M");
    if (dt)
        g_date_time_unref(dt);
    g_date_time_unref(now);
    return s;
}

static const char *
state_note(Entry *e)
{
    switch (e->state) {
    case ST_NEVER_SAVED: return _("Never saved");
    case ST_CHANGED:     return _("The file changed after the copy");
    case ST_GONE:        return _("The file is no longer on the disk");
    case ST_CANNOT:      return _("Cannot be applied: the file changed");
    default:             return e->journal ? _("Large file: list of changes") : "";
    }
}

static void
on_pick_toggled(GtkCellRendererToggle *r, char *path, GtkListStore *store)
{
    GtkTreeIter it;
    gboolean    on, can;
    if (!gtk_tree_model_get_iter_from_string(GTK_TREE_MODEL(store), &it, path))
        return;
    gtk_tree_model_get(GTK_TREE_MODEL(store), &it, COL_PICK, &on, COL_CAN, &can, -1);
    if (can)
        gtk_list_store_set(store, &it, COL_PICK, !on, -1);
}

static Entry *
cursor_entry(GtkTreeView *tv)
{
    GtkTreeModel *m;
    GtkTreeIter   it;
    Entry        *e = NULL;
    if (gtk_tree_selection_get_selected(gtk_tree_view_get_selection(tv), &m, &it))
        gtk_tree_model_get(m, &it, COL_ENTRY, &e, -1);
    return e;
}

static void
on_cursor(GtkTreeSelection *sel, GtkWidget *dlg)
{
    Entry *e = cursor_entry(gtk_tree_selection_get_tree_view(sel));
    gtk_dialog_set_response_sensitive(GTK_DIALOG(dlg), RESP_DIFF,
        e && !e->journal && e->path && e->state != ST_GONE);
}

/* Espacio tilda o destilda la fila (además del clic en la casilla) */
static gboolean
on_tv_key(GtkWidget *tv, GdkEventKey *ev, GtkListStore *store)
{
    GtkTreePath *p = NULL;
    if (ev->keyval != GDK_space && ev->keyval != GDK_KP_Space)
        return FALSE;
    gtk_tree_view_get_cursor(GTK_TREE_VIEW(tv), &p, NULL);
    if (p) {
        char *s = gtk_tree_path_to_string(p);
        on_pick_toggled(NULL, s, store);
        g_free(s);
        gtk_tree_path_free(p);
    }
    return TRUE;
}

static GList *
picked(GtkListStore *store)
{
    GList      *l = NULL;
    GtkTreeIter it;
    gboolean    ok = gtk_tree_model_get_iter_first(GTK_TREE_MODEL(store), &it);
    while (ok) {
        gboolean on;
        Entry   *e;
        gtk_tree_model_get(GTK_TREE_MODEL(store), &it, COL_PICK, &on, COL_ENTRY, &e, -1);
        if (on)
            l = g_list_append(l, e);
        ok = gtk_tree_model_iter_next(GTK_TREE_MODEL(store), &it);
    }
    return l;
}

static void
remove_rows(GtkListStore *store, GList *gone)
{
    GtkTreeIter it;
    gboolean    ok = gtk_tree_model_get_iter_first(GTK_TREE_MODEL(store), &it);
    while (ok) {
        Entry *e;
        gtk_tree_model_get(GTK_TREE_MODEL(store), &it, COL_ENTRY, &e, -1);
        if (g_list_find(gone, e))
            ok = gtk_list_store_remove(store, &it);
        else
            ok = gtk_tree_model_iter_next(GTK_TREE_MODEL(store), &it);
    }
}

void
backup_recover(OwlWindow *w, gboolean asked)
{
    GArray            *locks = g_array_new(FALSE, FALSE, sizeof(int));
    GList             *entries = scan(locks), *l;
    GtkWidget         *dlg, *hbox, *vbox, *icon, *label, *sw, *tv;
    GtkListStore      *store;
    GtkCellRenderer   *r;
    GtkTreeViewColumn *col;
    GList             *recovered = NULL;
    char              *m;
    guint              i;
    int                resp;

    if (!entries) {
        if (asked)
            owl_window_flash(w, _("There are no backup copies to recover"));
        g_array_free(locks, TRUE);
        return;
    }

    dlg = gtk_dialog_new_with_buttons(_("Recover Documents"), GTK_WINDOW(w->win),
                                      GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                      _("Show Di_fferences"), RESP_DIFF,
                                      _("Decide _Later"), GTK_RESPONSE_CANCEL,
                                      _("_Discard"), RESP_DISCARD,
                                      _("_Recover"), GTK_RESPONSE_OK, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(dlg), GTK_RESPONSE_OK);
    gtk_window_set_default_size(GTK_WINDOW(dlg), 620, 340);
    gtk_container_set_border_width(GTK_CONTAINER(dlg), 6);

    hbox = gtk_hbox_new(FALSE, 12);
    gtk_container_set_border_width(GTK_CONTAINER(hbox), 6);
    icon = gtk_image_new_from_stock(GTK_STOCK_DIALOG_WARNING, GTK_ICON_SIZE_DIALOG);
    gtk_misc_set_alignment(GTK_MISC(icon), 0.5, 0.0);
    gtk_box_pack_start(GTK_BOX(hbox), icon, FALSE, FALSE, 0);
    vbox = gtk_vbox_new(FALSE, 8);
    gtk_box_pack_start(GTK_BOX(hbox), vbox, TRUE, TRUE, 0);

    label = gtk_label_new(NULL);
    m = g_markup_printf_escaped("<b><big>%s</big></b>\n\n%s",
            _("OwlEdit closed before these changes were saved"),
            _("There are backup copies of them. Check the documents you want back: they open "
              "with the changes, not saved yet. With Undo you go back to the file as it is "
              "on the disk."));
    gtk_label_set_markup(GTK_LABEL(label), m);
    g_free(m);
    gtk_label_set_line_wrap(GTK_LABEL(label), TRUE);
    gtk_misc_set_alignment(GTK_MISC(label), 0.0, 0.0);
    gtk_widget_set_size_request(label, 520, -1);
    gtk_box_pack_start(GTK_BOX(vbox), label, FALSE, FALSE, 0);

    store = gtk_list_store_new(N_COLS, G_TYPE_BOOLEAN, G_TYPE_BOOLEAN, G_TYPE_STRING,
                               G_TYPE_STRING, G_TYPE_STRING, G_TYPE_POINTER);
    for (l = entries; l; l = l->next) {
        Entry      *e = l->data;
        GtkTreeIter it;
        char       *dir = e->path ? util_display_dir(e->path) : NULL;
        char       *doc = g_markup_printf_escaped("<b>%s</b>\n<small><span foreground='#7a7a7a'>%s</span></small>",
                                                  e->name, dir ? dir : _("not saved yet"));
        char       *t = format_time(e->time);
        gboolean    can = e->state != ST_CANNOT;
        gtk_list_store_append(store, &it);
        gtk_list_store_set(store, &it, COL_PICK, can, COL_CAN, can, COL_DOC, doc,
                           COL_TIME, t, COL_NOTE, state_note(e), COL_ENTRY, e, -1);
        g_free(dir); g_free(doc); g_free(t);
    }
    tv = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
    g_object_unref(store);
    r = gtk_cell_renderer_toggle_new();
    g_signal_connect(r, "toggled", G_CALLBACK(on_pick_toggled), store);
    gtk_tree_view_append_column(GTK_TREE_VIEW(tv),
        gtk_tree_view_column_new_with_attributes("", r, "active", COL_PICK, "activatable", COL_CAN,
                                                 "sensitive", COL_CAN, NULL));
    r = gtk_cell_renderer_text_new();
    g_object_set(r, "ellipsize", PANGO_ELLIPSIZE_END, NULL);
    col = gtk_tree_view_column_new_with_attributes(_("Document"), r, "markup", COL_DOC, NULL);
    gtk_tree_view_column_set_expand(col, TRUE);
    gtk_tree_view_append_column(GTK_TREE_VIEW(tv), col);
    gtk_tree_view_append_column(GTK_TREE_VIEW(tv),
        gtk_tree_view_column_new_with_attributes(_("Copy From"), gtk_cell_renderer_text_new(),
                                                 "text", COL_TIME, NULL));
    r = gtk_cell_renderer_text_new();
    g_object_set(r, "foreground", "#7a3a00", NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(tv),
        gtk_tree_view_column_new_with_attributes(_("Note"), r, "text", COL_NOTE, NULL));
    g_signal_connect(tv, "key-press-event", G_CALLBACK(on_tv_key), store);
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(tv)), "changed", G_CALLBACK(on_cursor), dlg);

    sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sw), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sw), tv);
    gtk_box_pack_start(GTK_BOX(vbox), sw, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dlg))), hbox, TRUE, TRUE, 0);
    gtk_widget_show_all(hbox);
    {
        GtkTreePath *p = gtk_tree_path_new_first();
        gtk_tree_view_set_cursor(GTK_TREE_VIEW(tv), p, NULL, FALSE);
        gtk_tree_path_free(p);
    }
    on_cursor(gtk_tree_view_get_selection(GTK_TREE_VIEW(tv)), dlg);
    gtk_widget_grab_focus(tv);

    for (;;) {
        GList *sel;
        resp = gtk_dialog_run(GTK_DIALOG(dlg));
        if (resp == RESP_DIFF) {
            Entry *e = cursor_entry(GTK_TREE_VIEW(tv));
            if (e)
                show_diff(w, GTK_WINDOW(dlg), e);
            continue;
        }
        if (resp == RESP_DISCARD) {
            sel = picked(store);
            if (!sel) {
                gdk_beep();
                continue;
            }
            {
                GtkWidget *q = gtk_message_dialog_new(GTK_WINDOW(dlg), GTK_DIALOG_MODAL,
                    GTK_MESSAGE_WARNING, GTK_BUTTONS_NONE, "%s",
                    _("Delete the backup copies of the checked documents?"));
                int a;
                gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(q), "%s",
                    _("Those changes are lost for good."));
                gtk_dialog_add_buttons(GTK_DIALOG(q), GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
                                       GTK_STOCK_DELETE, GTK_RESPONSE_OK, NULL);
                gtk_dialog_set_default_response(GTK_DIALOG(q), GTK_RESPONSE_CANCEL);
                a = gtk_dialog_run(GTK_DIALOG(q));
                gtk_widget_destroy(q);
                if (a == GTK_RESPONSE_OK) {
                    for (l = sel; l; l = l->next)
                        entry_delete(l->data);
                    remove_rows(store, sel);
                }
            }
            g_list_free(sel);
            if (!gtk_tree_model_iter_n_children(GTK_TREE_MODEL(store), NULL))
                break;
            continue;
        }
        if (resp == GTK_RESPONSE_OK) {
            sel = picked(store);
            gtk_widget_hide(dlg);
            for (l = sel; l; l = l->next) {
                Entry  *e = l->data;
                GError *err = NULL;
                OwlDoc *d = recover_one(w, e, &err);
                if (d) {
                    /* el siguiente va a la derecha de este: el mismo orden que la lista */
                    gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook),
                        gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), d->page));
                    recovered = g_list_append(recovered, d);
                    entry_delete(e);
                } else if (err) {
                    char *msg = g_strdup_printf(_("Could not recover «%s»"), e->name);
                    dialog_error(w, msg, err->message);
                    g_free(msg);
                    g_error_free(err);
                }
            }
            g_list_free(sel);
        }
        break;
    }
    gtk_widget_destroy(dlg);

    /* las sesiones que quedaron vacías se borran; se sueltan los bloqueos */
    for (l = entries; l; l = l->next) {
        Entry *e = l->data;
        if (!l->next || g_strcmp0(e->dir, ((Entry *)l->next->data)->dir) != 0)
            tidy_dir(e->dir);
    }
    for (i = 0; i < locks->len; i++)
        close(g_array_index(locks, int, i));
    g_array_free(locks, TRUE);
    g_list_free_full(entries, (GDestroyNotify)entry_free);

    if (recovered) {
        /* el «sin título» vacío del arranque ya no hace falta */
        GList *docs = owl_window_docs(w);
        OwlDoc *first = recovered->data;
        for (l = docs; l; l = l->next)
            if (!g_list_find(recovered, l->data) && doc_is_pristine(l->data))
                owl_window_close_doc(w, l->data);
        g_list_free(docs);
        {
            int n = gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), first->page);
            gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook), n);
            gtk_widget_grab_focus(first->sci);
        }
        g_list_free(recovered);
    }
}
