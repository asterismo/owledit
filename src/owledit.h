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
#define OWL_VERSION "0.5.1"
#define OWL_URL     "https://github.com/asterismo/owledit"

typedef struct _OwlWindow OwlWindow;
typedef struct _OwlDoc    OwlDoc;
typedef struct _OwlSearch OwlSearch;

/* ---- tipos de archivo (filetypes.c) -------------------------------- */
#define OWL_FT_KEYWORD_SETS 9
typedef struct {
    const char *id;               /* para la configuración */
    const char *name;             /* para mostrar (algunos se traducen) */
    const char *lexer;            /* nombre del lexer de Lexilla */
    const char *keywords[OWL_FT_KEYWORD_SETS];
    const void *styles;           /* tabla de estilos -> clase de color */
    const char *comment_line;     /* «//», «#»… o NULL */
    const char *comment_open, *comment_close;   /* apertura y cierre de bloque, o NULL */
    int         indent;           /* 0: lo de siempre; >0: espacios; -1: tabulaciones */
    const char *exts;             /* «c;h» */
    const char *names;            /* nombres enteros: «Makefile;GNUmakefile» */
    const char *shebangs;         /* programas de «#!»: «python» */
} OwlFileType;

/* ---- un documento: una pestaña con su Scintilla ------------------- */
struct _OwlDoc {
    OwlWindow  *win;
    GtkWidget  *sci;          /* ScintillaObject */
    GtkWidget  *page;         /* la página del cuaderno: Scintilla + la franja */
    GtkWidget  *overview;     /* franja con marcas junto a la barra (overview.c) */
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
    const OwlFileType *ft;
    gboolean    sci_modified;     /* según el punto de guardado de Scintilla */
    gboolean    meta_changed;     /* cambió la codificación (hay que guardar) */
    gboolean    large;            /* archivo grande: sin colores, leído por partes */
    GtkWidget  *body;             /* el texto y la franja (d->page también tiene el aviso) */

    /* cómo estaba el archivo en el disco al abrirlo o guardarlo (disk.c) */
    gboolean    disk_known;
    guint64     disk_ino, disk_size;
    gint64      disk_mtime;       /* en nanosegundos */
    GtkWidget  *infobar;          /* «cambió en el disco»; NULL si no se ve */
    int         info_kind;        /* OWL_DISK_* que muestra el aviso */

    /* copia de seguridad (backup.c) */
    int         backup_n;         /* número de la copia en la sesión (0: ninguna todavía) */
    guint       backup_timer;
    gint64      backup_first;     /* cuándo empezaron los cambios todavía sin copiar */
    gboolean    backup_on_disk;   /* hay archivos de copia escritos */
    GString    *journal;          /* archivos grandes: cambios que faltan escribir al diario */
    gboolean    journal_open;     /* el diario ya tiene su encabezado en el disco */
    guint64     jbase_ino, jbase_size;   /* el archivo sobre el que se aplica el diario */
    gint64      jbase_mtime;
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
    int             sync_guard;   /* al reflejar el documento en los menús */
    OwlSearch      *search;       /* la barra de buscar y reemplazar */
    guint           flash_id;
    char           *flash_msg;
    int             next_untitled;
    char           *last_dir;     /* última carpeta de abrir/guardar */
    GtkWidget      *mod_label;    /* «Modificado», en la barra de estado */
    guint           disk_check_id;

    /* la terminal de abajo (term.c) */
    GtkWidget      *vpaned, *term_box, *term;
    GPid            term_pid, term_shell;
    gboolean        term_is_vte;
    char           *term_dir;     /* donde creemos que está el shell */
    gint64          term_expect_until;
    guint           term_poll;
    GtkWidget      *prefs_dialog;
    GtkActionGroup *recent_actions;   /* Archivo → Recientes (se arma de nuevo) */
    guint           recent_merge;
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
    gboolean indent_guides;  /* Ver: guías de sangría */
    gboolean overview;       /* Ver: marcas junto a la barra de desplazamiento */
    int      backup_delay;   /* segundos sin escribir antes de la copia de seguridad; 0: no */
    gboolean folding;        /* Ver: plegado de código */
    gboolean dark;           /* colores oscuros */
    int      line_spacing;   /* píxeles de más entre líneas */
    int      edge_column;    /* guía de línea larga; 0: sin guía */
    gboolean indent_tabs;    /* sangría por defecto: tabulaciones o espacios */
    int      indent_width;   /* espacios por nivel, si es con espacios */
    int      tab_width;      /* cuánto mide una tabulación */
    gboolean restore_session;    /* reabrir los documentos de la vez anterior */
    gboolean strip_trailing;     /* al guardar: sacar espacios al final de las líneas */
    gboolean final_newline;      /* al guardar: terminar con un salto de línea */
    gboolean terminal;       /* la terminal estaba abierta */
    int      terminal_height;
    char    *terminal_font;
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
void       owl_window_sync_menus(OwlWindow *w);
void       owl_window_popup(OwlWindow *w, const char *path, GdkEventButton *ev);
void       owl_window_flash(OwlWindow *w, const char *msg);   /* aviso unos segundos en la barra de estado */   /* tipo, codificación… del documento actual */
gboolean   owl_window_close_doc(OwlWindow *w, OwlDoc *d);    /* FALSE si se canceló */
void       owl_window_check_disk(OwlWindow *w);
void       owl_window_recent_changed(OwlWindow *w);         /* rehacer el menú de recientes */              /* ¿cambió algún archivo afuera? */
void       owl_window_reload(OwlWindow *w, OwlDoc *d);
gboolean   owl_window_save(OwlWindow *w, OwlDoc *d);
void       owl_window_quit(OwlWindow *w);

/* ---- document.c --------------------------------------------------- */
OwlDoc  *doc_new(OwlWindow *w);
void     doc_free(OwlDoc *d);
gboolean doc_load(OwlDoc *d, const char *path, gboolean keep_undo, GError **err);
gboolean doc_load_as(OwlDoc *d, const char *path, gboolean keep_undo, const char *enc, gboolean bom, GError **err);

/* Archivos grandes (desde 50 MB): se leen por partes directo a Scintilla,
 * sin copia intermedia ni colores. El progreso se informa con este gancho
 * (lo pone la ventana); si devuelve FALSE, se cancela la carga. */
#ifndef OWL_LARGE_FILE        /* se puede cambiar al compilar, para probar */
#define OWL_LARGE_FILE ((goffset)50 * 1024 * 1024)
#endif
typedef gboolean (*OwlProgress)(double fraction, gpointer data);
void     doc_set_progress_hook(OwlProgress cb, gpointer data);
enum { OWL_DOC_ERROR_CANCELLED = 10, OWL_DOC_ERROR_TOO_BIG };
gboolean doc_save(OwlDoc *d, const char *path, GError **err);

/* error de doc_save cuando el texto no entra en la codificación del archivo */
#define OWL_DOC_ERROR owl_doc_error_quark()
enum { OWL_DOC_ERROR_ENCODING };
GQuark   owl_doc_error_quark(void);
void     doc_set_path(OwlDoc *d, const char *path);
gboolean doc_is_pristine(OwlDoc *d);
void     doc_detect(OwlDoc *d);       /* sin título, vacío y sin cambios */
gboolean doc_same_file(OwlDoc *d, const char *path);
const char *doc_eol_name(OwlDoc *d);
const char *doc_encoding_label(OwlDoc *d);
void     doc_apply_font(OwlDoc *d);
void     doc_apply_view(OwlDoc *d);      /* opciones de Ver de prefs */
void     doc_apply_indent_defaults(OwlDoc *d);
void     doc_fold_margin(OwlDoc *d);   /* sangría de prefs para lo nuevo */
sptr_t   doc_send(OwlDoc *d, unsigned int msg, uptr_t wp, sptr_t lp);
#define SSM(d, m, w, l) doc_send((d), (m), (uptr_t)(w), (sptr_t)(l))

/* cómo está el archivo en el disco comparado con lo que se abrió */
enum { OWL_DISK_SAME, OWL_DISK_CHANGED, OWL_DISK_GONE };
void     doc_remember_disk(OwlDoc *d);
int      doc_disk_state(OwlDoc *d);

/* ---- backup.c (copias de seguridad en ~/.cache/owledit) ----------- */
void     backup_init(void);                 /* al arrancar: la carpeta de esta sesión */
void     backup_end(void);                  /* al salir bien: se borra todo */
void     backup_doc_modified(OwlDoc *d, const SCNotification *n);   /* SCN_MODIFIED */
void     backup_schedule(OwlDoc *d);        /* hay cambios: copia dentro de unos segundos */
void     backup_doc_reset(OwlDoc *d);       /* se abrió o guardó: la copia ya no sirve */
void     backup_doc_forget(OwlDoc *d);      /* se cerró el documento */
void     backup_flush_all(OwlWindow *w);    /* ya mismo (al recibir SIGTERM) */
void     backup_recover(OwlWindow *w, gboolean asked);   /* diálogo para recuperar */

/* ---- filetypes.c --------------------------------------------------- */
int                ft_count(void);
const OwlFileType *ft_nth(int i);
const OwlFileType *ft_by_id(const char *id);
const OwlFileType *ft_detect(const char *path, const char *first_line);
const char        *ft_name(const OwlFileType *ft);
void               ft_apply(OwlDoc *d, const OwlFileType *ft);
void               ft_apply_styles(OwlDoc *d);

/* ---- edit.c (herramientas de edición) ------------------------------ */
void edit_toggle_comment(OwlDoc *d);
void edit_move_lines(OwlDoc *d, int dir);
void edit_add_caret(OwlDoc *d, int dir);
void edit_detect_indent(OwlDoc *d);
void edit_auto_indent(OwlDoc *d, int ch);
void edit_brace_match(OwlDoc *d);
void edit_set_eol(OwlDoc *d, int mode);
void edit_change_case(OwlDoc *d, gboolean upper);
void edit_indent(OwlDoc *d, int dir);
void edit_join_lines(OwlDoc *d);
void edit_paste(OwlDoc *d);
void edit_before_save(OwlDoc *d);    /* espacios finales y salto final, según prefs */
void edit_fold(OwlDoc *d, int how);   /* -1 plegar todo, 1 desplegar todo, 0 este bloque */

/* ---- overview.c ---------------------------------------------------- */
GtkWidget *overview_new(OwlDoc *d);
void       overview_update(OwlDoc *d);

/* ---- search.c ------------------------------------------------------ */
GtkWidget *search_bar_new(OwlWindow *w);
void       search_show(OwlWindow *w, gboolean replace, gboolean alldocs);
void       search_hide(OwlWindow *w);
gboolean   search_next(OwlWindow *w, int dir);
void       search_word_at_caret(OwlWindow *w);
void       search_mark_all(OwlWindow *w);
void       search_replace_all(OwlWindow *w);
void       search_refresh_later(OwlWindow *w);
void       search_clear_marks(OwlWindow *w);
gboolean   search_marks_on(OwlWindow *w);

/* ---- term.c (la terminal de abajo, F4) ----------------------------- */
void     term_toggle(OwlWindow *w);
void     term_set_visible(OwlWindow *w, gboolean on);
void     term_follow(OwlWindow *w, const char *dir);   /* ir a la carpeta del documento */
gboolean term_key(OwlWindow *w, GdkEventKey *ev);
gboolean term_has_focus(OwlWindow *w);
void     term_apply_font(OwlWindow *w);
void     term_destroy(OwlWindow *w);
const char *term_kind(void);                          /* «vte» o «xterm» */
void     owl_window_terminal_shown(OwlWindow *w, gboolean on);

/* ---- session.c (documentos de la vez anterior y recientes) -------- */
void     session_save(OwlWindow *w);
int      session_restore(OwlWindow *w);             /* cuántos abrió */
void     recent_add(OwlDoc *d);                     /* al abrir o cerrar: recuerda dónde estaba */
gboolean recent_apply(OwlDoc *d);                   /* vuelve al cursor y los marcadores */
char   **recent_list(int *n);                       /* rutas, la más nueva primero */
void     recent_forget(const char *path);
void     recent_clear(void);

/* ---- single.c (una sola ventana por pantalla) ------------------------ */
gboolean single_forward(int argc, char **argv);   /* TRUE: se los pasó a otro OwlEdit */
void     single_listen(OwlWindow *w);
void     single_end(void);

/* ---- prefsdlg.c --------------------------------------------------- */
void     prefs_dialog(OwlWindow *w);
void     owl_window_apply_prefs(OwlWindow *w);     /* a todos los documentos */

/* ---- dialogs.c ---------------------------------------------------- */
void     dialog_about(OwlWindow *w);
void     dialog_shortcuts(OwlWindow *w);
GSList  *dialog_open_files(OwlWindow *w);              /* rutas; g_slist_free_full */
char    *dialog_save_as(OwlWindow *w, OwlDoc *d);
int      dialog_ask_save(OwlWindow *w, OwlDoc *d);     /* GTK_RESPONSE_* */
gboolean dialog_goto_line(OwlWindow *w, OwlDoc *d);
gboolean dialog_font(OwlWindow *w);
void     dialog_error(OwlWindow *w, const char *primary, const char *secondary);
gboolean dialog_confirm(OwlWindow *w, const char *primary, const char *secondary,
                        const char *ok_label, const char *ok_stock);

/* ---- util.c ------------------------------------------------------- */
gboolean util_write_atomic(const char *path, const char *data, gsize len, GError **err);
typedef gboolean (*OwlWriteFn)(int fd, gpointer data, GError **err);
gboolean util_write_atomic_with(const char *path, OwlWriteFn fn, gpointer data, GError **err);
gboolean util_write_all(int fd, const char *data, gsize len);
char    *util_display_dir(const char *path);           /* «~/algo» en UTF-8 */
char    *util_display_name(const char *path);

#endif
