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
#include "owledit.h"
#include "tbstyle.h"

#ifndef DATADIR
#define DATADIR "/usr/local/share"
#endif
#ifndef LOCALEDIR
#define LOCALEDIR DATADIR "/locale"
#endif

static void
usage(const char *prog)
{
    g_print(_("Usage: %s [FILE ...]\n\n"
              "Opens each file in its own tab. A file that does not exist yet\n"
              "is created when you save it.\n"
              "F1 inside the program shows every keyboard shortcut.\n"), prog);
}

int
main(int argc, char **argv)
{
    OwlWindow *w;
    int        i, opened = 0;
    gboolean   only_files = FALSE;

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
        if (g_str_equal(argv[i], "-v") || g_str_equal(argv[i], "--version")) {
            g_print("%s %s\n", OWL_NAME, OWL_VERSION);
            return 0;
        }
    }

    gtk_init(&argc, &argv);
    tbstyle_init("owledit");   /* barra normal o compacta */
    g_set_application_name(OWL_NAME);
    g_set_prgname("owledit");

    /* Ícono: el instalado, o el de ./data/icons si se ejecuta sin instalar */
    gtk_icon_theme_append_search_path(gtk_icon_theme_get_default(), DATADIR "/icons");
    gtk_icon_theme_append_search_path(gtk_icon_theme_get_default(), "data/icons");
    gtk_window_set_default_icon_name("owledit");

    prefs_load();
    w = owl_window_new();

    for (i = 1; i < argc; i++) {
        if (!only_files && g_str_equal(argv[i], "--")) {
            only_files = TRUE;
            continue;
        }
        if (owl_window_open(w, argv[i], TRUE))
            opened++;
    }
    if (opened == 0 && gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook)) == 0)
        owl_window_new_doc(w);
    gtk_widget_show(w->win);
    /* que se vea el primer archivo pasado, con el foco en el texto */
    if (opened > 0) {
        gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook), 0);
        gtk_widget_grab_focus(owl_window_current(w)->sci);
    }
    gtk_main();
    return 0;
}
