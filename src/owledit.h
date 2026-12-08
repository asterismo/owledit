/* owledit.h - OwlEdit: editor de texto simple en GTK2
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 *
 * Este programa es software libre: podés redistribuirlo y/o modificarlo
 * bajo los términos de la Licencia Pública General GNU publicada por la
 * Free Software Foundation, versión 3 o (a tu elección) cualquier
 * versión posterior. Se distribuye SIN NINGUNA GARANTÍA. Ver COPYING.
 */
#ifndef OWLEDIT_H
#define OWLEDIT_H

#include <gtk/gtk.h>
#include <gio/gio.h>
#include <gdk/gdkkeysyms.h>
#include <libintl.h>

/* Scintilla (scintilla/include) y Lexilla (lexilla/include) */
#include <Scintilla.h>
#include <ScintillaWidget.h>
#include <SciLexer.h>
#include <Lexilla.h>

/* Traducciones (gettext). Los textos del código están en inglés; el
 * español y los demás idiomas están en po/. */
#define GETTEXT_PACKAGE "owledit"
#define _(s)  gettext(s)
#define N_(s) (s)

#define OWL_NAME    "OwlEdit"
#define OWL_VERSION "0.1.0"
#define OWL_URL     "https://github.com/asterismo/owledit"

typedef struct _OwlWindow OwlWindow;
typedef struct _OwlDoc    OwlDoc;

/* ---- un documento: una pestaña con su Scintilla ------------------- */
struct _OwlDoc {
    OwlWindow  *win;
    GtkWidget  *sci;          /* ScintillaObject, la página del cuaderno */
    GtkWidget  *tab;          /* etiqueta de la pestaña (caja con evento) */
    GtkWidget  *tab_label;
    char       *path;         /* NULL si todavía no se guardó (bytes del disco) */
    char       *name;         /* nombre para mostrar (UTF-8) */
    char       *dir;          /* carpeta para mostrar (UTF-8, con ~), o NULL */
    char       *encoding;     /* "UTF-8", "WINDOWS-1252", … (como en disco) */
    gboolean    bom;          /* UTF-8 con BOM al principio */
    gboolean    modified;     /* según el punto de guardado de Scintilla */
    gboolean    readonly;     /* el archivo no se puede escribir */
    int         untitled;     /* número de «sin título N» (0 si tiene archivo) */
    int         margin_digits;
};

/* ---- la ventana --------------------------------------------------- */
struct _OwlWindow {
    GtkWidget      *win;
    GtkWidget      *paned;        /* panel lateral | cuaderno */
    GtkWidget      *side_sw, *side_tv;
    GtkListStore   *side_store;
    GtkWidget      *notebook;
    GtkWidget      *statusbar;
    GtkUIManager   *ui;
    GtkActionGroup *actions;
    gboolean        side_tabs;    /* pestañas en el panel lateral */
    gboolean        fullscreen;
    int             side_guard;   /* evita ecos entre lista y cuaderno */
    gboolean        quitting;
    int             next_untitled;
    char           *last_dir;     /* última carpeta de abrir/guardar */
};

/* número de marcador de Scintilla para los marcadores de línea (Ctrl+M) */
#define OWL_MARK 1

/* columnas de la lista del panel lateral */
enum { SIDE_ICON, SIDE_MARKUP, SIDE_TOOLTIP, SIDE_DOC, SIDE_N };

/* ---- preferencias (~/.config/owledit/owledit.conf) ---------------- */
typedef struct {
    gboolean side_tabs;
    int      win_w, win_h;
    gboolean maximized;
    int      side_width;
    char    *font;           /* descripción de Pango, «Monospace 10» */
    gboolean line_numbers;   /* Ver: números de línea */
    gboolean wrap;           /* Ver: ajustar las líneas largas */
    gboolean show_eol;       /* Ver: fin de línea visible */
    gboolean show_ws;        /* Ver: espacios y tabulaciones visibles */
} OwlPrefs;

extern OwlPrefs prefs;
void  prefs_load(void);
void  prefs_save(void);

/* ---- window.c ----------------------------------------------------- */
OwlWindow *owl_window_new(void);
OwlDoc    *owl_window_current(OwlWindow *w);
GList     *owl_window_docs(OwlWindow *w);          /* en orden; liberar con g_list_free */
OwlDoc    *owl_window_new_doc(OwlWindow *w);
OwlDoc    *owl_window_open(OwlWindow *w, const char *path, gboolean focus);
void       owl_window_add_doc(OwlWindow *w, OwlDoc *d, gboolean focus);
void       owl_window_doc_changed(OwlWindow *w, OwlDoc *d);   /* nombre/estado */
void       owl_window_update_status(OwlWindow *w);
gboolean   owl_window_close_doc(OwlWindow *w, OwlDoc *d);    /* FALSE si se canceló */
void       owl_window_quit(OwlWindow *w);

/* ---- document.c --------------------------------------------------- */
OwlDoc  *doc_new(OwlWindow *w);
void     doc_free(OwlDoc *d);
gboolean doc_load(OwlDoc *d, const char *path, gboolean keep_undo, GError **err);
gboolean doc_save(OwlDoc *d, const char *path, GError **err);

/* error de doc_save cuando el texto no entra en la codificación del archivo */
#define OWL_DOC_ERROR owl_doc_error_quark()
enum { OWL_DOC_ERROR_ENCODING };
GQuark   owl_doc_error_quark(void);
void     doc_set_path(OwlDoc *d, const char *path);
gboolean doc_is_pristine(OwlDoc *d);       /* sin título, vacío y sin cambios */
gboolean doc_same_file(OwlDoc *d, const char *path);
const char *doc_eol_name(OwlDoc *d);
const char *doc_encoding_label(OwlDoc *d);
void     doc_apply_font(OwlDoc *d);
void     doc_apply_view(OwlDoc *d);      /* opciones de Ver de prefs */
sptr_t   doc_send(OwlDoc *d, unsigned int msg, uptr_t wp, sptr_t lp);
#define SSM(d, m, w, l) doc_send((d), (m), (uptr_t)(w), (sptr_t)(l))

/* ---- dialogs.c ---------------------------------------------------- */
void     dialog_about(OwlWindow *w);
void     dialog_shortcuts(OwlWindow *w);
GSList  *dialog_open_files(OwlWindow *w);              /* rutas; g_slist_free_full */
char    *dialog_save_as(OwlWindow *w, OwlDoc *d);
int      dialog_ask_save(OwlWindow *w, OwlDoc *d);     /* GTK_RESPONSE_* */
gboolean dialog_goto_line(OwlWindow *w, OwlDoc *d);
void     dialog_error(OwlWindow *w, const char *primary, const char *secondary);
gboolean dialog_confirm(OwlWindow *w, const char *primary, const char *secondary,
                        const char *ok_label, const char *ok_stock);

/* ---- util.c ------------------------------------------------------- */
gboolean util_write_atomic(const char *path, const char *data, gsize len, GError **err);
char    *util_display_dir(const char *path);           /* «~/algo» en UTF-8 */
char    *util_display_name(const char *path);

#endif
