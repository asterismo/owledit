/* main.c - OwlEdit: editor de texto simple en GTK2
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 *
 * Este programa es software libre: podés redistribuirlo y/o modificarlo
 * bajo los términos de la Licencia Pública General GNU publicada por la
 * Free Software Foundation, versión 3 o (a tu elección) cualquier
 * versión posterior. Se distribuye SIN NINGUNA GARANTÍA. Ver COPYING.
 */
#include <locale.h>
#include <signal.h>
#include <glib-unix.h>
#include "owledit.h"
#include "tbstyle.h"

#ifndef DATADIR
#define DATADIR "/usr/local/share"
#endif
#ifndef LOCALEDIR
#define LOCALEDIR DATADIR "/locale"
#endif

/* Al cerrar la sesión de X o con «kill», el sistema avisa con SIGTERM o
 * SIGHUP: no se puede preguntar si guardar, pero sí dejar las copias de
 * seguridad al día, para ofrecerlas la próxima vez. */
static gboolean
on_signal(gpointer data)
{
    OwlWindow *w = data;
    GList     *docs = owl_window_docs(w), *l;
    gboolean   changes = FALSE;

    for (l = docs; l; l = l->next)
        changes |= ((OwlDoc *)l->data)->modified;
    g_list_free(docs);
    if (changes)
        backup_flush_all(w);    /* la carpeta de la sesión queda */
    else
        backup_end();
    gtk_main_quit();
    return FALSE;
}

/* después de mostrar la ventana: ¿quedaron documentos sin guardar de la
 * vez anterior (corte de luz, cuelgue)? */
static gboolean
offer_recovery(gpointer data)
{
    OwlWindow *w = data;
    /* la terminal, si estaba abierta al salir (sin quitarle el foco al texto) */
    if (prefs.terminal) {
        OwlDoc *d;
        term_set_visible(w, TRUE);
        if ((d = owl_window_current(w)))
            gtk_widget_grab_focus(d->sci);
    }
    backup_recover(w, FALSE);
    return FALSE;
}

static void
usage(const char *prog)
{
    g_print(_("Usage: %s [-n] [FILE ...]\n\n"
              "Opens each file in its own tab. A file that does not exist yet\n"
              "is created when you save it. If OwlEdit is already open, the\n"
              "files open as tabs in that window.\n\n"
              "  -n, --new-window   open a separate window\n\n"
              "F1 inside the program shows every keyboard shortcut.\n"), prog);
}

int
main(int argc, char **argv)
{
    OwlWindow *w;
    int        i, opened = 0;
    gboolean   only_files = FALSE, new_window = FALSE;
    OwlDoc    *first_arg = NULL;

    setlocale(LC_ALL, "");
    /* sin instalar (./owledit desde el código) usa las traducciones de ./locale */
    if (g_file_test("locale/es/LC_MESSAGES/owledit.mo", G_FILE_TEST_EXISTS) &&
        !g_file_test(LOCALEDIR "/es/LC_MESSAGES/owledit.mo", G_FILE_TEST_EXISTS))
        bindtextdomain(GETTEXT_PACKAGE, "locale");
    else
        bindtextdomain(GETTEXT_PACKAGE, LOCALEDIR);
    bind_textdomain_codeset(GETTEXT_PACKAGE, "UTF-8");
    textdomain(GETTEXT_PACKAGE);

    for (i = 1; i < argc; i++) {
        if (g_str_equal(argv[i], "--"))
            break;
        if (g_str_equal(argv[i], "-h") || g_str_equal(argv[i], "--help")) {
            usage(argv[0]);
            return 0;
        }
        if (g_str_equal(argv[i], "-n") || g_str_equal(argv[i], "--new-window"))
            new_window = TRUE;
        if (g_str_equal(argv[i], "-v") || g_str_equal(argv[i], "--version")) {
            g_print("%s %s\n", OWL_NAME, OWL_VERSION);
            return 0;
        }
    }

    gtk_init(&argc, &argv);
    /* ¿ya hay un OwlEdit en esta pantalla? entonces los archivos van a él,
     * como pestañas, y este termina acá */
    if (!new_window && single_forward(argc, argv))
        return 0;
    tbstyle_init("owledit");   /* barra normal o compacta */
    g_set_application_name(OWL_NAME);
    g_set_prgname("owledit");

    /* Ícono: el instalado, o el de ./data/icons si se ejecuta sin instalar */
    gtk_icon_theme_append_search_path(gtk_icon_theme_get_default(), DATADIR "/icons");
    gtk_icon_theme_append_search_path(gtk_icon_theme_get_default(), "data/icons");
    gtk_window_set_default_icon_name("owledit");

    prefs_load();
    backup_init();
    w = owl_window_new();
    owl_window_recent_changed(w);
    /* los documentos de la vez anterior (los de la línea de comandos van
     * después, y el primero queda a la vista) */
    if (prefs.restore_session)
        session_restore(w);

    for (i = 1; i < argc; i++) {
        if (!only_files && g_str_equal(argv[i], "--")) {
            only_files = TRUE;
            continue;
        }
        if (!only_files && (g_str_equal(argv[i], "-n") || g_str_equal(argv[i], "--new-window")))
            continue;
        {
            OwlDoc *d = owl_window_open(w, argv[i], TRUE);
            if (d && opened++ == 0)
                first_arg = d;
        }
    }
    if (opened == 0 && gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook)) == 0)
        owl_window_new_doc(w);
    gtk_widget_show(w->win);
    /* que se vea el primer archivo pasado, con el foco en el texto */
    if (opened > 0) {
        OwlDoc *d = first_arg ? first_arg : owl_window_current(w);
        gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook),
            gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), d->page));
        gtk_widget_grab_focus(d->sci);
    } else if (owl_window_current(w)) {
        gtk_widget_grab_focus(owl_window_current(w)->sci);
    }
    g_unix_signal_add(SIGTERM, on_signal, w);
    g_unix_signal_add(SIGHUP, on_signal, w);
    g_unix_signal_add(SIGINT, on_signal, w);
    g_idle_add(offer_recovery, w);
    single_listen(w);
    gtk_main();
    single_end();
    return 0;
}
