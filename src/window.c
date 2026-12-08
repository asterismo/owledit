/* window.c - OwlEdit: la ventana, menús, pestañas (arriba o al costado),
 * barra de estado, abrir, guardar y cerrar
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 *
 * Este programa es software libre: podés redistribuirlo y/o modificarlo
 * bajo los términos de la Licencia Pública General GNU publicada por la
 * Free Software Foundation, versión 3 o (a tu elección) cualquier
 * versión posterior. Se distribuye SIN NINGUNA GARANTÍA. Ver COPYING.
 */
#include <string.h>
#include "owledit.h"
#include "tbstyle.h"

#define MODIFIED_COLOR "#c4161c"

static void update_actions(OwlWindow *w);
static void side_refresh(OwlWindow *w);
static void toggle_mark(OwlDoc *d, sptr_t line);

/* ---------------------------------------------------------------------
 * documentos
 * ------------------------------------------------------------------ */

static OwlDoc *
doc_of(GtkWidget *page)
{
    return page ? g_object_get_data(G_OBJECT(page), "owl-doc") : NULL;
}

OwlDoc *
owl_window_current(OwlWindow *w)
{
    int n = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
    return n < 0 ? NULL : doc_of(gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), n));
}

GList *
owl_window_docs(OwlWindow *w)
{
    GList *l = NULL;
    int    i, n = gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook));
    for (i = n - 1; i >= 0; i--)
        l = g_list_prepend(l, doc_of(gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i)));
    return l;
}

static void
switch_to(OwlWindow *w, OwlDoc *d)
{
    int n = gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), d->sci);
    if (n >= 0)
        gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook), n);
    gtk_widget_grab_focus(d->sci);
}

/* nombre para mostrar de un documento sin archivo */
static const char *
doc_title(OwlDoc *d)
{
    return d->name ? d->name : _("untitled");
}

static void
update_title(OwlWindow *w)
{
    OwlDoc *d = owl_window_current(w);
    char   *t;

    if (!d) {
        gtk_window_set_title(GTK_WINDOW(w->win), OWL_NAME);
        return;
    }
    if (d->dir)
        t = g_strdup_printf("%s%s — %s — %s", d->modified ? "*" : "", doc_title(d), d->dir, OWL_NAME);
    else
        t = g_strdup_printf("%s%s — %s", d->modified ? "*" : "", doc_title(d), OWL_NAME);
    gtk_window_set_title(GTK_WINDOW(w->win), t);
    g_free(t);
}

static char *
tab_markup(OwlDoc *d)
{
    char *esc = g_markup_escape_text(doc_title(d), -1);
    char *m;
    if (d->modified)
        m = g_strdup_printf("<span foreground='" MODIFIED_COLOR "'>*%s</span>", esc);
    else
        m = g_strdup(esc);
    g_free(esc);
    return m;
}

static char *
doc_tooltip(OwlDoc *d)
{
    if (d->path) {
        char *p = g_filename_display_name(d->path);
        char *t = d->readonly ? g_strdup_printf("%s\n%s", p, _("(read-only)")) : g_strdup(p);
        g_free(p);
        return t;
    }
    return g_strdup(_("Not saved yet"));
}

/* el nombre o el estado de un documento cambió */
void
owl_window_doc_changed(OwlWindow *w, OwlDoc *d)
{
    char *m = tab_markup(d);
    char *t = doc_tooltip(d);

    gtk_label_set_markup(GTK_LABEL(d->tab_label), m);
    gtk_widget_set_tooltip_text(d->tab, t);
    g_free(m);
    g_free(t);
    side_refresh(w);
    if (d == owl_window_current(w)) {
        update_title(w);
        update_actions(w);
        owl_window_update_status(w);
    }
}

/* ---------------------------------------------------------------------
 * barra de estado
 * ------------------------------------------------------------------ */

void
owl_window_update_status(OwlWindow *w)
{
    OwlDoc  *d = owl_window_current(w);
    GString *s;
    sptr_t   pos, line, col, nsel;
    guint    ctx;

    if (!d)
        return;
    s    = g_string_new(NULL);
    pos  = SSM(d, SCI_GETCURRENTPOS, 0, 0);
    line = SSM(d, SCI_LINEFROMPOSITION, pos, 0);
    col  = SSM(d, SCI_GETCOLUMN, pos, 0) + SSM(d, SCI_GETSELECTIONNCARETVIRTUALSPACE,
                                                  SSM(d, SCI_GETMAINSELECTION, 0, 0), 0);
    g_string_append_printf(s, _("Line %ld of %ld, column %ld"),
                           (long)line + 1, (long)SSM(d, SCI_GETLINECOUNT, 0, 0), (long)col + 1);

    nsel = SSM(d, SCI_GETSELECTIONS, 0, 0);
    if (nsel > 1) {
        g_string_append(s, "     ");
        g_string_append_printf(s, ngettext("%ld cursor", "%ld cursors", nsel), (long)nsel);
    } else if (!SSM(d, SCI_GETSELECTIONEMPTY, 0, 0)) {
        sptr_t a = SSM(d, SCI_GETSELECTIONSTART, 0, 0), b = SSM(d, SCI_GETSELECTIONEND, 0, 0);
        sptr_t n = SSM(d, SCI_COUNTCHARACTERS, a, b);
        if (n > 0) {
            g_string_append(s, "     ");
            g_string_append_printf(s, ngettext("%ld character selected", "%ld characters selected", n), (long)n);
        }
    }
    g_string_append_printf(s, "     %s     %s     %s",
                           SSM(d, SCI_GETOVERTYPE, 0, 0) ? _("OVR") : _("INS"),
                           doc_encoding_label(d), doc_eol_name(d));
    if (d->readonly)
        g_string_append_printf(s, "     %s", _("read-only"));

    ctx = gtk_statusbar_get_context_id(GTK_STATUSBAR(w->statusbar), "pos");
    gtk_statusbar_pop(GTK_STATUSBAR(w->statusbar), ctx);
    gtk_statusbar_push(GTK_STATUSBAR(w->statusbar), ctx, s->str);
    g_string_free(s, TRUE);
}

/* ancho del margen de números según la cantidad de líneas */
static void
update_margin(OwlDoc *d)
{
    sptr_t lines  = SSM(d, SCI_GETLINECOUNT, 0, 0);
    int    digits = 1;
    char   sample[24];

    while (lines >= 10) {
        lines /= 10;
        digits++;
    }
    digits = MAX(digits, 3);
    if (!prefs.line_numbers)
        digits = -1;
    if (digits == d->margin_digits)
        return;
    d->margin_digits = digits;
    if (digits < 0) {
        SSM(d, SCI_SETMARGINWIDTHN, 0, 0);
        return;
    }
    sample[0] = '_';
    memset(sample + 1, '9', (size_t)digits);
    sample[digits + 1] = '\0';
    SSM(d, SCI_SETMARGINWIDTHN, 0, SSM(d, SCI_TEXTWIDTH, STYLE_LINENUMBER, sample) + 4);
}

/* ---------------------------------------------------------------------
 * panel lateral (las pestañas en una lista vertical, a la izquierda)
 * ------------------------------------------------------------------ */

static GIcon *
doc_gicon(OwlDoc *d)
{
    char  *ct   = g_content_type_guess(d->path ? d->path : "x.txt", NULL, 0, NULL);
    GIcon *icon = g_content_type_get_icon(ct);
    g_free(ct);
    return icon;
}

static void
side_refresh(OwlWindow *w)
{
    GList            *docs, *l;
    OwlDoc           *cur = owl_window_current(w);
    GtkTreeSelection *sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(w->side_tv));

    w->side_guard++;
    gtk_list_store_clear(w->side_store);
    docs = owl_window_docs(w);
    for (l = docs; l; l = l->next) {
        OwlDoc     *d = l->data;
        GtkTreeIter it;
        GIcon      *icon = doc_gicon(d);
        char       *name = tab_markup(d);
        char       *dir  = g_markup_escape_text(d->dir ? d->dir : _("not saved yet"), -1);
        char       *m    = g_strdup_printf("%s\n<small><span foreground='#7a7a7a'>%s</span></small>", name, dir);
        char       *tip  = doc_tooltip(d);

        gtk_list_store_append(w->side_store, &it);
        gtk_list_store_set(w->side_store, &it, SIDE_ICON, icon, SIDE_MARKUP, m,
                           SIDE_TOOLTIP, tip, SIDE_DOC, d, -1);
        if (d == cur)
            gtk_tree_selection_select_iter(sel, &it);
        g_object_unref(icon);
        g_free(name); g_free(dir); g_free(m); g_free(tip);
    }
    g_list_free(docs);
    w->side_guard--;
}

static void
on_side_selection(GtkTreeSelection *sel, OwlWindow *w)
{
    GtkTreeModel *model;
    GtkTreeIter   it;
    OwlDoc       *d;

    if (w->side_guard || !gtk_tree_selection_get_selected(sel, &model, &it))
        return;
    gtk_tree_model_get(model, &it, SIDE_DOC, &d, -1);
    if (d && d != owl_window_current(w)) {
        int n = gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), d->sci);
        gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook), n);
    }
}

static gboolean
on_side_button(GtkWidget *tv, GdkEventButton *ev, OwlWindow *w)
{
    GtkTreePath *path;
    GtkTreeIter  it;
    OwlDoc      *d;

    if (ev->type != GDK_BUTTON_PRESS || ev->button != 2)
        return FALSE;
    /* clic del medio: cerrar ese documento */
    if (!gtk_tree_view_get_path_at_pos(GTK_TREE_VIEW(tv), (int)ev->x, (int)ev->y, &path, NULL, NULL, NULL))
        return TRUE;
    if (gtk_tree_model_get_iter(GTK_TREE_MODEL(w->side_store), &it, path)) {
        gtk_tree_model_get(GTK_TREE_MODEL(w->side_store), &it, SIDE_DOC, &d, -1);
        owl_window_close_doc(w, d);
    }
    gtk_tree_path_free(path);
    return TRUE;
}

/* Enter o un clic en la lista: el foco vuelve al texto */
static void
on_side_activated(GtkTreeView *tv, GtkTreePath *p, GtkTreeViewColumn *c, OwlWindow *w)
{
    OwlDoc *d = owl_window_current(w);
    if (d)
        gtk_widget_grab_focus(d->sci);
}

static void
apply_side_tabs(OwlWindow *w)
{
    GtkToggleAction *a = GTK_TOGGLE_ACTION(gtk_action_group_get_action(w->actions, "SideTabs"));

    if (gtk_toggle_action_get_active(a) != w->side_tabs)
        gtk_toggle_action_set_active(a, w->side_tabs);
    gtk_notebook_set_show_tabs(GTK_NOTEBOOK(w->notebook), !w->side_tabs);
    if (w->side_tabs)
        gtk_widget_show(w->side_sw);
    else
        gtk_widget_hide(w->side_sw);
}

/* ---------------------------------------------------------------------
 * pestañas
 * ------------------------------------------------------------------ */

static void
on_tab_close_clicked(GtkButton *b, OwlDoc *d)
{
    owl_window_close_doc(d->win, d);
}

static gboolean
on_tab_button(GtkWidget *wid, GdkEventButton *ev, OwlDoc *d)
{
    if (ev->type == GDK_BUTTON_PRESS && ev->button == 2) {
        owl_window_close_doc(d->win, d);
        return TRUE;
    }
    return FALSE;
}

static GtkWidget *
make_tab(OwlDoc *d)
{
    GtkWidget *ev  = gtk_event_box_new();
    GtkWidget *box = gtk_hbox_new(FALSE, 2);
    GtkWidget *btn = gtk_button_new();
    GtkWidget *img = gtk_image_new_from_stock(GTK_STOCK_CLOSE, GTK_ICON_SIZE_MENU);

    gtk_event_box_set_visible_window(GTK_EVENT_BOX(ev), FALSE);
    d->tab_label = gtk_label_new(NULL);
    gtk_button_set_relief(GTK_BUTTON(btn), GTK_RELIEF_NONE);
    gtk_button_set_focus_on_click(GTK_BUTTON(btn), FALSE);
    gtk_widget_set_name(btn, "owledit-tab-close");
    gtk_widget_set_tooltip_text(btn, _("Close document"));
    gtk_container_add(GTK_CONTAINER(btn), img);
    gtk_box_pack_start(GTK_BOX(box), d->tab_label, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), btn, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(ev), box);
    g_signal_connect(btn, "clicked", G_CALLBACK(on_tab_close_clicked), d);
    g_signal_connect(ev, "button-press-event", G_CALLBACK(on_tab_button), d);
    gtk_widget_show_all(ev);
    return ev;
}

static void
on_page_switched(GtkNotebook *nb, gpointer page, guint num, OwlWindow *w)
{
    update_title(w);
    update_actions(w);
    owl_window_update_status(w);
    side_refresh(w);
}

static void
on_page_reordered(GtkNotebook *nb, GtkWidget *child, guint num, OwlWindow *w)
{
    side_refresh(w);
}

/* ---------------------------------------------------------------------
 * avisos de Scintilla y menú del clic derecho
 * ------------------------------------------------------------------ */

static void
open_uri_list(OwlWindow *w, const char *list)
{
    char **uris = g_uri_list_extract_uris(list);
    int    i;
    for (i = 0; uris && uris[i]; i++) {
        char *p = g_filename_from_uri(uris[i], NULL, NULL);
        if (p) {
            owl_window_open(w, p, TRUE);
            g_free(p);
        }
    }
    g_strfreev(uris);
}

static void
on_sci_notify(GtkWidget *sci, gint unused, SCNotification *n, OwlDoc *d)
{
    OwlWindow *w = d->win;

    switch (n->nmhdr.code) {
    case SCN_SAVEPOINTREACHED:
    case SCN_SAVEPOINTLEFT:
        d->modified = n->nmhdr.code == SCN_SAVEPOINTLEFT;
        owl_window_doc_changed(w, d);
        break;
    case SCN_UPDATEUI:
        update_margin(d);
        if (d == owl_window_current(w)) {
            owl_window_update_status(w);
            if (n->updated & SC_UPDATE_CONTENT)
                update_actions(w);
        }
        break;
    case SCN_MARGINCLICK:
        /* clic en el margen de los marcadores: poner o sacar uno */
        toggle_mark(d, SSM(d, SCI_LINEFROMPOSITION, n->position, 0));
        break;
    case SCN_URIDROPPED:
        if (n->text)
            open_uri_list(w, n->text);
        break;
    default:
        break;
    }
}

static void
popup_menu(OwlWindow *w, GdkEventButton *ev)
{
    GtkWidget *menu = gtk_ui_manager_get_widget(w->ui, "/Popup");
    update_actions(w);
    gtk_menu_popup(GTK_MENU(menu), NULL, NULL, NULL, NULL,
                   ev ? ev->button : 0, ev ? ev->time : gtk_get_current_event_time());
}

static gboolean
on_sci_button(GtkWidget *sci, GdkEventButton *ev, OwlDoc *d)
{
    if (ev->type != GDK_BUTTON_PRESS || ev->button != 3)
        return FALSE;
    gtk_widget_grab_focus(sci);
    /* sin selección, el cursor va adonde se hizo clic (como en Geany) */
    if (SSM(d, SCI_GETSELECTIONEMPTY, 0, 0)) {
        sptr_t pos = SSM(d, SCI_POSITIONFROMPOINT, (int)ev->x, (int)ev->y);
        SSM(d, SCI_GOTOPOS, pos, 0);
    }
    popup_menu(d->win, ev);
    return TRUE;
}

static gboolean
on_sci_popup_key(GtkWidget *sci, OwlDoc *d)
{
    popup_menu(d->win, NULL);
    return TRUE;
}

static gboolean
on_sci_key(GtkWidget *sci, GdkEventKey *ev, OwlDoc *d)
{
    /* tecla Menú y Mayús+F10: el menú del clic derecho */
    guint mods = ev->state & gtk_accelerator_get_default_mod_mask();
    if (ev->keyval == GDK_Menu || (ev->keyval == GDK_F10 && mods == GDK_SHIFT_MASK)) {
        popup_menu(d->win, NULL);
        return TRUE;
    }
    return FALSE;
}

void
owl_window_add_doc(OwlWindow *w, OwlDoc *d, gboolean focus)
{
    int n;

    if (!d->path && !d->untitled)
        d->untitled = ++w->next_untitled;
    if (!d->path && !d->name)
        d->name = d->untitled > 1 ? g_strdup_printf(_("untitled %d"), d->untitled)
                                  : g_strdup(_("untitled"));
    d->tab = make_tab(d);
    g_signal_connect(d->sci, "sci-notify", G_CALLBACK(on_sci_notify), d);
    g_signal_connect(d->sci, "button-press-event", G_CALLBACK(on_sci_button), d);
    g_signal_connect(d->sci, "popup-menu", G_CALLBACK(on_sci_popup_key), d);
    g_signal_connect(d->sci, "key-press-event", G_CALLBACK(on_sci_key), d);
    gtk_widget_show(d->sci);

    n = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
    n = gtk_notebook_insert_page(GTK_NOTEBOOK(w->notebook), d->sci, d->tab, n + 1);
    gtk_notebook_set_tab_reorderable(GTK_NOTEBOOK(w->notebook), d->sci, TRUE);
    update_margin(d);
    owl_window_doc_changed(w, d);
    if (focus)
        switch_to(w, d);
    side_refresh(w);
}

OwlDoc *
owl_window_new_doc(OwlWindow *w)
{
    OwlDoc *d = doc_new(w);
    owl_window_add_doc(w, d, TRUE);
    return d;
}

/* Abre un archivo, o pasa a su pestaña si ya está abierto. Si no existe,
 * queda un documento vacío con ese nombre, que se crea al guardar. */
OwlDoc *
owl_window_open(OwlWindow *w, const char *path, gboolean focus)
{
    GList  *docs = owl_window_docs(w), *l;
    OwlDoc *cur  = owl_window_current(w);
    OwlDoc *d;
    GError *err  = NULL;
    char   *abs;

    abs = g_path_is_absolute(path) ? g_strdup(path)
                                   : g_build_filename(g_get_current_dir(), path, NULL);
    for (l = docs; l; l = l->next) {
        if (doc_same_file(l->data, abs)) {
            d = l->data;
            g_list_free(docs);
            g_free(abs);
            if (focus)
                switch_to(w, d);
            return d;
        }
    }
    g_list_free(docs);

    if (g_file_test(abs, G_FILE_TEST_IS_DIR)) {
        char *disp = g_filename_display_name(abs);
        char *msg  = g_strdup_printf(_("«%s» is a folder"), disp);
        dialog_error(w, msg, _("OwlEdit opens files. To browse folders, use a file manager."));
        g_free(msg); g_free(disp); g_free(abs);
        return NULL;
    }

    d = doc_new(w);
    if (g_file_test(abs, G_FILE_TEST_EXISTS)) {
        if (!doc_load(d, abs, FALSE, &err)) {
            char *disp = g_filename_display_name(abs);
            char *msg  = g_strdup_printf(_("Could not open «%s»"), disp);
            dialog_error(w, msg, err->message);
            g_free(msg); g_free(disp);
            g_error_free(err);
            gtk_widget_destroy(d->sci);
            doc_free(d);
            g_free(abs);
            return NULL;
        }
    } else {
        doc_set_path(d, abs);
    }
    g_free(w->last_dir);
    w->last_dir = g_path_get_dirname(abs);
    g_free(abs);

    owl_window_add_doc(w, d, focus);
    /* el «sin título» vacío del arranque se reemplaza, como en Geany */
    if (cur && cur != d && doc_is_pristine(cur)) {
        int n = gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), cur->sci);
        gtk_notebook_remove_page(GTK_NOTEBOOK(w->notebook), n);
        doc_free(cur);
        side_refresh(w);
    }
    return d;
}

/* ---------------------------------------------------------------------
 * guardar y cerrar
 * ------------------------------------------------------------------ */

static gboolean
save_doc(OwlWindow *w, OwlDoc *d, gboolean save_as)
{
    char   *path;
    GError *err = NULL;
    gboolean ok;

    if (save_as || !d->path) {
        path = dialog_save_as(w, d);
        if (!path)
            return FALSE;
    } else {
        path = g_strdup(d->path);
    }

    ok = doc_save(d, path, &err);
    if (!ok && g_error_matches(err, OWL_DOC_ERROR, OWL_DOC_ERROR_ENCODING)) {
        char *msg = g_strdup_printf(_("The text does not fit in %s"), doc_encoding_label(d));
        g_clear_error(&err);
        if (dialog_confirm(w, msg, _("It has characters that this encoding does not have. "
                                     "Save it as UTF-8 instead?"), _("Save as _UTF-8"), GTK_STOCK_SAVE)) {
            g_free(d->encoding);
            d->encoding = g_strdup("UTF-8");
            d->bom = FALSE;
            ok = doc_save(d, path, &err);
        }
        g_free(msg);
    }
    if (!ok && err) {
        char *disp = g_filename_display_name(path);
        char *msg  = g_strdup_printf(_("Could not save «%s»"), disp);
        dialog_error(w, msg, err->message);
        g_free(msg); g_free(disp);
        g_error_free(err);
    }
    if (ok) {
        g_free(w->last_dir);
        w->last_dir = g_path_get_dirname(path);
        owl_window_doc_changed(w, d);
    }
    g_free(path);
    return ok;
}

/* Cierra un documento; si tiene cambios, pregunta. FALSE si se canceló. */
gboolean
owl_window_close_doc(OwlWindow *w, OwlDoc *d)
{
    int n;

    if (d->modified) {
        int r;
        switch_to(w, d);
        r = dialog_ask_save(w, d);
        if (r == GTK_RESPONSE_YES) {
            if (!save_doc(w, d, FALSE))
                return FALSE;
        } else if (r != GTK_RESPONSE_NO) {
            return FALSE;
        }
    }
    n = gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), d->sci);
    gtk_notebook_remove_page(GTK_NOTEBOOK(w->notebook), n);
    doc_free(d);
    if (gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook)) == 0 && !w->quitting) {
        w->next_untitled = 0;
        owl_window_new_doc(w);
    }
    side_refresh(w);
    if ((d = owl_window_current(w)))
        gtk_widget_grab_focus(d->sci);
    return TRUE;
}

static gboolean
close_all(OwlWindow *w)
{
    GList   *docs = owl_window_docs(w), *l;
    gboolean ok = TRUE;

    for (l = docs; l && ok; l = l->next)
        ok = owl_window_close_doc(w, l->data);
    g_list_free(docs);
    return ok;
}

void
owl_window_quit(OwlWindow *w)
{
    GdkWindowState st = gtk_widget_get_window(w->win)
                        ? gdk_window_get_state(gtk_widget_get_window(w->win)) : 0;

    /* la ventana se recuerda antes de cerrar los documentos */
    prefs.maximized = (st & GDK_WINDOW_STATE_MAXIMIZED) != 0;
    if (!(st & (GDK_WINDOW_STATE_MAXIMIZED | GDK_WINDOW_STATE_FULLSCREEN)))
        gtk_window_get_size(GTK_WINDOW(w->win), &prefs.win_w, &prefs.win_h);
    if (w->side_tabs)
        prefs.side_width = gtk_paned_get_position(GTK_PANED(w->paned));
    prefs.side_tabs = w->side_tabs;

    w->quitting = TRUE;
    if (!close_all(w)) {
        w->quitting = FALSE;
        return;
    }
    prefs_save();
    gtk_main_quit();
}

/* ---------------------------------------------------------------------
 * acciones
 * ------------------------------------------------------------------ */

#define CUR_OR_RETURN(d) OwlDoc *d = owl_window_current(w); if (!d) return

static void a_new(GtkAction *a, OwlWindow *w) { owl_window_new_doc(w); }

static void
a_open(GtkAction *a, OwlWindow *w)
{
    GSList *files = dialog_open_files(w), *l;
    for (l = files; l; l = l->next)
        owl_window_open(w, l->data, l->next == NULL);
    g_slist_free_full(files, g_free);
}

static void a_save(GtkAction *a, OwlWindow *w)    { CUR_OR_RETURN(d); save_doc(w, d, FALSE); }
static void a_save_as(GtkAction *a, OwlWindow *w) { CUR_OR_RETURN(d); save_doc(w, d, TRUE); }

static void
a_save_all(GtkAction *a, OwlWindow *w)
{
    GList *docs = owl_window_docs(w), *l;
    for (l = docs; l; l = l->next) {
        OwlDoc *d = l->data;
        if (d->modified) {
            if (!d->path)
                switch_to(w, d);
            if (!save_doc(w, d, FALSE))
                break;
        }
    }
    g_list_free(docs);
}

static void
a_reload(GtkAction *a, OwlWindow *w)
{
    GError *err = NULL;
    CUR_OR_RETURN(d);

    if (!d->path || !g_file_test(d->path, G_FILE_TEST_EXISTS))
        return;
    if (d->modified &&
        !dialog_confirm(w, _("Discard the changes and reload?"),
                        _("The file is read again from the disk. You can still get the "
                          "changes back with Undo."), _("_Reload"), GTK_STOCK_REFRESH))
        return;
    if (!doc_load(d, d->path, TRUE, &err)) {
        dialog_error(w, _("Could not reload the file"), err->message);
        g_error_free(err);
    }
    owl_window_doc_changed(w, d);
}

static void a_close(GtkAction *a, OwlWindow *w) { CUR_OR_RETURN(d); owl_window_close_doc(w, d); }
static void a_close_all(GtkAction *a, OwlWindow *w) { close_all(w); }
static void a_quit(GtkAction *a, OwlWindow *w) { owl_window_quit(w); }

static void a_undo(GtkAction *a, OwlWindow *w)   { CUR_OR_RETURN(d); SSM(d, SCI_UNDO, 0, 0); }
static void a_redo(GtkAction *a, OwlWindow *w)   { CUR_OR_RETURN(d); SSM(d, SCI_REDO, 0, 0); }
static void a_cut(GtkAction *a, OwlWindow *w)    { CUR_OR_RETURN(d); SSM(d, SCI_CUT, 0, 0); }
static void a_copy(GtkAction *a, OwlWindow *w)   { CUR_OR_RETURN(d); SSM(d, SCI_COPY, 0, 0); }
static void a_paste(GtkAction *a, OwlWindow *w)  { CUR_OR_RETURN(d); SSM(d, SCI_PASTE, 0, 0); }
static void a_select_all(GtkAction *a, OwlWindow *w) { CUR_OR_RETURN(d); SSM(d, SCI_SELECTALL, 0, 0); }

static void a_zoom_in(GtkAction *a, OwlWindow *w)    { CUR_OR_RETURN(d); SSM(d, SCI_ZOOMIN, 0, 0); }
static void a_zoom_out(GtkAction *a, OwlWindow *w)   { CUR_OR_RETURN(d); SSM(d, SCI_ZOOMOUT, 0, 0); }
static void a_zoom_reset(GtkAction *a, OwlWindow *w) { CUR_OR_RETURN(d); SSM(d, SCI_SETZOOM, 0, 0); }

static void
a_side_tabs(GtkToggleAction *a, OwlWindow *w)
{
    w->side_tabs = gtk_toggle_action_get_active(a);
    apply_side_tabs(w);
}

static void
a_fullscreen(GtkToggleAction *a, OwlWindow *w)
{
    if (gtk_toggle_action_get_active(a))
        gtk_window_fullscreen(GTK_WINDOW(w->win));
    else
        gtk_window_unfullscreen(GTK_WINDOW(w->win));
}

/* las opciones de Ver valen para todos los documentos y se recuerdan */
static void
view_toggled(OwlWindow *w)
{
    GList *docs, *l;
    if (!w->notebook)        /* todavía armando la ventana */
        return;
    docs = owl_window_docs(w);
    for (l = docs; l; l = l->next) {
        doc_apply_view(l->data);
        update_margin(l->data);
    }
    g_list_free(docs);
}

#define VIEW_TOGGLE(fn, field) \
    static void fn(GtkToggleAction *a, OwlWindow *w) \
    { prefs.field = gtk_toggle_action_get_active(a); view_toggled(w); }
VIEW_TOGGLE(a_line_numbers, line_numbers)
VIEW_TOGGLE(a_wrap, wrap)
VIEW_TOGGLE(a_show_eol, show_eol)
VIEW_TOGGLE(a_show_ws, show_ws)

/* ---- marcadores: como en Geany, se pone uno en una línea para volver
 * después (no se guardan en el archivo) ---- */
static void
toggle_mark(OwlDoc *d, sptr_t line)
{
    if (SSM(d, SCI_MARKERGET, line, 0) & (1 << OWL_MARK))
        SSM(d, SCI_MARKERDELETE, line, OWL_MARK);
    else
        SSM(d, SCI_MARKERADD, line, OWL_MARK);
}

static void
a_toggle_mark(GtkAction *a, OwlWindow *w)
{
    CUR_OR_RETURN(d);
    toggle_mark(d, SSM(d, SCI_LINEFROMPOSITION, SSM(d, SCI_GETCURRENTPOS, 0, 0), 0));
}

static void
goto_mark(OwlWindow *w, int dir)
{
    sptr_t line, n, target;
    CUR_OR_RETURN(d);

    line = SSM(d, SCI_LINEFROMPOSITION, SSM(d, SCI_GETCURRENTPOS, 0, 0), 0);
    n    = SSM(d, SCI_GETLINECOUNT, 0, 0);
    if (dir > 0) {
        target = SSM(d, SCI_MARKERNEXT, line + 1, 1 << OWL_MARK);
        if (target < 0)          /* al llegar al final, vuelve a empezar */
            target = SSM(d, SCI_MARKERNEXT, 0, 1 << OWL_MARK);
    } else {
        target = line > 0 ? SSM(d, SCI_MARKERPREVIOUS, line - 1, 1 << OWL_MARK) : -1;
        if (target < 0)
            target = SSM(d, SCI_MARKERPREVIOUS, n - 1, 1 << OWL_MARK);
    }
    if (target < 0) {
        gdk_beep();
        return;
    }
    SSM(d, SCI_ENSUREVISIBLEENFORCEPOLICY, target, 0);
    SSM(d, SCI_GOTOLINE, target, 0);
}

static void a_next_mark(GtkAction *a, OwlWindow *w) { goto_mark(w, 1); }
static void a_prev_mark(GtkAction *a, OwlWindow *w) { goto_mark(w, -1); }
static void a_clear_marks(GtkAction *a, OwlWindow *w) { CUR_OR_RETURN(d); SSM(d, SCI_MARKERDELETEALL, OWL_MARK, 0); }

static void
a_goto_line(GtkAction *a, OwlWindow *w)
{
    CUR_OR_RETURN(d);
    dialog_goto_line(w, d);
}

static void
step_doc(OwlWindow *w, int delta)
{
    GtkNotebook *nb = GTK_NOTEBOOK(w->notebook);
    int          n  = gtk_notebook_get_n_pages(nb);
    if (n > 1)
        gtk_notebook_set_current_page(nb, (gtk_notebook_get_current_page(nb) + delta + n) % n);
}

static void a_next_doc(GtkAction *a, OwlWindow *w) { step_doc(w, 1); }
static void a_prev_doc(GtkAction *a, OwlWindow *w) { step_doc(w, -1); }

static void
a_focus_side(GtkAction *a, OwlWindow *w)
{
    OwlDoc *d = owl_window_current(w);
    if (!w->side_tabs) {
        w->side_tabs = TRUE;
        apply_side_tabs(w);
    }
    if (gtk_widget_has_focus(w->side_tv) && d)
        gtk_widget_grab_focus(d->sci);
    else
        gtk_widget_grab_focus(w->side_tv);
}

static void a_shortcuts(GtkAction *a, OwlWindow *w) { dialog_shortcuts(w); }
static void a_about(GtkAction *a, OwlWindow *w)     { dialog_about(w); }

static const GtkActionEntry entries[] = {
    { "FileMenu", NULL, N_("_File"), NULL, NULL, NULL },
    { "EditMenu", NULL, N_("_Edit"), NULL, NULL, NULL },
    { "ViewMenu", NULL, N_("_View"), NULL, NULL, NULL },
    { "DocsMenu", NULL, N_("_Documents"), NULL, NULL, NULL },
    { "SearchMenu", NULL, N_("_Search"), NULL, NULL, NULL },
    { "HelpMenu", NULL, N_("_Help"), NULL, NULL, NULL },

    { "New",      GTK_STOCK_NEW,     N_("_New"),         "<control>N", N_("New document"), G_CALLBACK(a_new) },
    { "Open",     GTK_STOCK_OPEN,    N_("_Open…"),       "<control>O", N_("Open files"), G_CALLBACK(a_open) },
    { "Save",     GTK_STOCK_SAVE,    N_("_Save"),        "<control>S", N_("Save the document"), G_CALLBACK(a_save) },
    { "SaveAs",   GTK_STOCK_SAVE_AS, N_("Save _As…"),    "<control><shift>S", NULL, G_CALLBACK(a_save_as) },
    { "SaveAll",  "document-save-all", N_("Save A_ll"),  "<control><alt>S", N_("Save every modified document"), G_CALLBACK(a_save_all) },
    { "Reload",   GTK_STOCK_REVERT_TO_SAVED, N_("_Reload"), "<control>R", N_("Read the file again from the disk"), G_CALLBACK(a_reload) },
    { "Close",    GTK_STOCK_CLOSE,   N_("_Close"),       "<control>W", N_("Close the document"), G_CALLBACK(a_close) },
    { "CloseAll", NULL,              N_("Close All Docu_ments"), "<control><shift>W", NULL, G_CALLBACK(a_close_all) },
    { "Quit",     GTK_STOCK_QUIT,    N_("_Quit"),        "<control>Q", NULL, G_CALLBACK(a_quit) },

    { "Undo",     GTK_STOCK_UNDO,    N_("_Undo"),        "<control>Z", N_("Undo"), G_CALLBACK(a_undo) },
    { "Redo",     GTK_STOCK_REDO,    N_("_Redo"),        "<control>Y", N_("Redo"), G_CALLBACK(a_redo) },
    { "Cut",      GTK_STOCK_CUT,     N_("Cu_t"),         "<control>X", NULL, G_CALLBACK(a_cut) },
    { "Copy",     GTK_STOCK_COPY,    N_("_Copy"),        "<control>C", NULL, G_CALLBACK(a_copy) },
    { "Paste",    GTK_STOCK_PASTE,   N_("_Paste"),       "<control>V", NULL, G_CALLBACK(a_paste) },
    { "SelectAll", GTK_STOCK_SELECT_ALL, N_("Select _All"), "<control>A", NULL, G_CALLBACK(a_select_all) },

    { "ZoomIn",   GTK_STOCK_ZOOM_IN,  N_("Zoom _In"),    "<control>plus", NULL, G_CALLBACK(a_zoom_in) },
    { "ZoomOut",  GTK_STOCK_ZOOM_OUT, N_("Zoom _Out"),   "<control>minus", NULL, G_CALLBACK(a_zoom_out) },
    { "ZoomReset", GTK_STOCK_ZOOM_100, N_("_Normal Size"), "<control>0", NULL, G_CALLBACK(a_zoom_reset) },

    { "GotoLine", GTK_STOCK_JUMP_TO, N_("_Go to Line…"), "<control>L", N_("Jump to a line number"), G_CALLBACK(a_goto_line) },

    { "ToggleMark", NULL,            N_("Set or Remove a _Marker"), "<control>M", N_("Mark this line to come back to it later"), G_CALLBACK(a_toggle_mark) },
    { "NextMark", GTK_STOCK_GO_DOWN, N_("Ne_xt Marker"),   "<control>period", NULL, G_CALLBACK(a_next_mark) },
    { "PrevMark", GTK_STOCK_GO_UP,   N_("Pre_vious Marker"), "<control>comma", NULL, G_CALLBACK(a_prev_mark) },
    { "ClearMarks", NULL,            N_("_Remove All Markers"), "<control><shift>M", NULL, G_CALLBACK(a_clear_marks) },

    { "NextDoc",  GTK_STOCK_GO_FORWARD, N_("_Next Document"), "<control>Page_Down", NULL, G_CALLBACK(a_next_doc) },
    { "PrevDoc",  GTK_STOCK_GO_BACK,    N_("_Previous Document"), "<control>Page_Up", NULL, G_CALLBACK(a_prev_doc) },
    { "FocusSide", NULL,             N_("Go to the Document _List"), "<control>F9", NULL, G_CALLBACK(a_focus_side) },

    { "Shortcuts", GTK_STOCK_HELP,   N_("_Keyboard Shortcuts"), "F1", NULL, G_CALLBACK(a_shortcuts) },
    { "About",    GTK_STOCK_ABOUT,   N_("_About"),       "<shift>F1", NULL, G_CALLBACK(a_about) },
};

static const GtkToggleActionEntry toggles[] = {
    { "SideTabs",   NULL, N_("Tabs in the _Side Panel"), "F9", N_("Show the documents as a list on the left"), G_CALLBACK(a_side_tabs), FALSE },
    { "Fullscreen", GTK_STOCK_FULLSCREEN, N_("_Fullscreen"), "F11", NULL, G_CALLBACK(a_fullscreen), FALSE },
    { "LineNumbers", NULL, N_("Line _Numbers"), "<control><shift>N", NULL, G_CALLBACK(a_line_numbers), TRUE },
    { "Wrap",      NULL, N_("_Wrap Long Lines"), "<alt>Z", N_("Break long lines to fit the window"), G_CALLBACK(a_wrap), FALSE },
    { "ShowEol",   NULL, N_("Show Line _Endings"), "<control><shift>E", NULL, G_CALLBACK(a_show_eol), FALSE },
    { "ShowWs",    NULL, N_("Show _Spaces and Tabs"), "<control><shift>B", NULL, G_CALLBACK(a_show_ws), FALSE },
    { "ToolbarCompact", NULL, N_("_Compact Toolbar"), TBSTYLE_ACCEL, N_("Only small icons in the toolbar, without the names"), NULL, FALSE },
};

/* orden de la lista de F1 (los encabezados de menú no van) */
const char *owl_action_order[] = {
    "New", "Open", "Save", "SaveAs", "SaveAll", "Reload", "Close", "CloseAll", "Quit",
    "Undo", "Redo", "Cut", "Copy", "Paste", "SelectAll",
    "SideTabs", "Fullscreen", "ToolbarCompact", "LineNumbers", "Wrap", "ShowEol", "ShowWs",
    "ZoomIn", "ZoomOut", "ZoomReset", "GotoLine",
    "ToggleMark", "NextMark", "PrevMark", "ClearMarks",
    "NextDoc", "PrevDoc", "FocusSide",
    "Shortcuts", "About", NULL
};

static const char *ui_xml =
"<ui>"
" <menubar name='Menu'>"
"  <menu action='FileMenu'>"
"   <menuitem action='New'/><menuitem action='Open'/>"
"   <separator/><menuitem action='Save'/><menuitem action='SaveAs'/><menuitem action='SaveAll'/>"
"   <separator/><menuitem action='Reload'/>"
"   <separator/><menuitem action='Close'/><menuitem action='CloseAll'/><menuitem action='Quit'/>"
"  </menu>"
"  <menu action='EditMenu'>"
"   <menuitem action='Undo'/><menuitem action='Redo'/>"
"   <separator/><menuitem action='Cut'/><menuitem action='Copy'/><menuitem action='Paste'/>"
"   <separator/><menuitem action='SelectAll'/>"
"  </menu>"
"  <menu action='ViewMenu'>"
"   <menuitem action='SideTabs'/><menuitem action='Fullscreen'/><menuitem action='ToolbarCompact'/>"
"   <separator/><menuitem action='LineNumbers'/><menuitem action='Wrap'/>"
"   <menuitem action='ShowEol'/><menuitem action='ShowWs'/>"
"   <separator/><menuitem action='ZoomIn'/><menuitem action='ZoomOut'/><menuitem action='ZoomReset'/>"
"  </menu>"
"  <menu action='SearchMenu'><menuitem action='GotoLine'/>"
"   <separator/><menuitem action='ToggleMark'/><menuitem action='NextMark'/>"
"   <menuitem action='PrevMark'/><menuitem action='ClearMarks'/></menu>"
"  <menu action='DocsMenu'>"
"   <menuitem action='NextDoc'/><menuitem action='PrevDoc'/><menuitem action='FocusSide'/>"
"  </menu>"
"  <menu action='HelpMenu'><menuitem action='Shortcuts'/><menuitem action='About'/></menu>"
" </menubar>"
" <toolbar name='Toolbar'>"
"  <toolitem action='New'/><toolitem action='Open'/><toolitem action='Save'/>"
"  <separator/><toolitem action='Reload'/><toolitem action='Close'/>"
"  <separator/><toolitem action='Undo'/><toolitem action='Redo'/>"
" </toolbar>"
" <popup name='Popup'>"
"  <menuitem action='Undo'/><menuitem action='Redo'/>"
"  <separator/><menuitem action='Cut'/><menuitem action='Copy'/><menuitem action='Paste'/>"
"  <separator/><menuitem action='SelectAll'/>"
" </popup>"
"</ui>";

static void
set_sensitive(OwlWindow *w, const char *name, gboolean on)
{
    gtk_action_set_sensitive(gtk_action_group_get_action(w->actions, name), on);
}

static void
update_actions(OwlWindow *w)
{
    OwlDoc  *d = owl_window_current(w);
    gboolean has_sel;

    if (!d)
        return;
    has_sel = !SSM(d, SCI_GETSELECTIONEMPTY, 0, 0);
    set_sensitive(w, "Undo", SSM(d, SCI_CANUNDO, 0, 0));
    set_sensitive(w, "Redo", SSM(d, SCI_CANREDO, 0, 0));
    set_sensitive(w, "Save", d->modified || !d->path);
    set_sensitive(w, "Reload", d->path != NULL);
    set_sensitive(w, "Cut", has_sel);
    set_sensitive(w, "Copy", has_sel);
}

/* ---------------------------------------------------------------------
 * teclas que no son de ningún menú
 * ------------------------------------------------------------------ */

static gboolean
on_key_press(GtkWidget *win, GdkEventKey *ev, OwlWindow *w)
{
    guint mods = ev->state & gtk_accelerator_get_default_mod_mask();

    /* Alt+1…9: ir a esa pestaña */
    if (mods == GDK_MOD1_MASK && ev->keyval >= GDK_1 && ev->keyval <= GDK_9) {
        int n = (int)(ev->keyval - GDK_1);
        if (n < gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook)))
            gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook), n);
        return TRUE;
    }
    /* Ctrl+Tab y Ctrl+Mayús+Tab: documento siguiente y anterior */
    if ((ev->keyval == GDK_Tab || ev->keyval == GDK_ISO_Left_Tab || ev->keyval == GDK_KP_Tab) &&
        (mods & GDK_CONTROL_MASK) && !(mods & GDK_MOD1_MASK)) {
        step_doc(w, (mods & GDK_SHIFT_MASK) ? -1 : 1);
        return TRUE;
    }
    /* Ctrl+= agranda también (en los teclados en inglés el + va con Mayús) */
    if (ev->keyval == GDK_equal && mods == GDK_CONTROL_MASK) {
        gtk_action_activate(gtk_action_group_get_action(w->actions, "ZoomIn"));
        return TRUE;
    }
    /* en el panel lateral, Supr cierra el documento elegido */
    if (gtk_widget_has_focus(w->side_tv) && ev->keyval == GDK_Delete && mods == 0) {
        OwlDoc *d = owl_window_current(w);
        if (d)
            owl_window_close_doc(w, d);
        return TRUE;
    }
    return FALSE;
}

static gboolean
on_delete(GtkWidget *win, GdkEvent *ev, OwlWindow *w)
{
    owl_window_quit(w);
    return TRUE;
}

static gboolean
on_window_state(GtkWidget *win, GdkEventWindowState *ev, OwlWindow *w)
{
    gboolean fs = (ev->new_window_state & GDK_WINDOW_STATE_FULLSCREEN) != 0;
    GtkToggleAction *a = GTK_TOGGLE_ACTION(gtk_action_group_get_action(w->actions, "Fullscreen"));
    w->fullscreen = fs;
    if (gtk_toggle_action_get_active(a) != fs)
        gtk_toggle_action_set_active(a, fs);
    return FALSE;
}

/* ---------------------------------------------------------------------
 * armado de la ventana
 * ------------------------------------------------------------------ */

OwlWindow *
owl_window_new(void)
{
    OwlWindow         *w = g_new0(OwlWindow, 1);
    GtkWidget         *vbox, *menubar, *toolbar;
    GtkTreeViewColumn *col;
    GtkCellRenderer   *r;
    GError            *err = NULL;

    /* botón de cerrar de las pestañas sin márgenes, como en Geany */
    gtk_rc_parse_string(
        "style \"owledit-tab-close\" {\n"
        "  GtkWidget::focus-padding = 0\n"
        "  GtkWidget::focus-line-width = 0\n"
        "  xthickness = 0\n"
        "  ythickness = 0\n"
        "}\n"
        "widget \"*.owledit-tab-close\" style \"owledit-tab-close\"\n");

    w->win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_default_size(GTK_WINDOW(w->win), prefs.win_w, prefs.win_h);
    gtk_window_set_role(GTK_WINDOW(w->win), "owledit-main");
    if (prefs.maximized)
        gtk_window_maximize(GTK_WINDOW(w->win));

    w->actions = gtk_action_group_new("OwlEdit");
    gtk_action_group_set_translation_domain(w->actions, GETTEXT_PACKAGE);
    gtk_action_group_add_actions(w->actions, entries, G_N_ELEMENTS(entries), w);
    gtk_action_group_add_toggle_actions(w->actions, toggles, G_N_ELEMENTS(toggles), w);
    {
        static const struct { const char *name; gboolean *val; } v[] = {
            { "LineNumbers", &prefs.line_numbers }, { "Wrap", &prefs.wrap },
            { "ShowEol", &prefs.show_eol }, { "ShowWs", &prefs.show_ws },
        };
        unsigned i;
        for (i = 0; i < G_N_ELEMENTS(v); i++) {
            gboolean on = *v[i].val;   /* set_active llama al callback, sin documentos todavía */
            gtk_toggle_action_set_active(GTK_TOGGLE_ACTION(gtk_action_group_get_action(w->actions, v[i].name)), on);
            *v[i].val = on;
        }
    }
    gtk_action_set_short_label(gtk_action_group_get_action(w->actions, "SaveAll"), _("Save All"));
    w->ui = gtk_ui_manager_new();
    gtk_ui_manager_insert_action_group(w->ui, w->actions, 0);
    if (!gtk_ui_manager_add_ui_from_string(w->ui, ui_xml, -1, &err))
        g_error("%s", err->message);
    gtk_window_add_accel_group(GTK_WINDOW(w->win), gtk_ui_manager_get_accel_group(w->ui));

    vbox    = gtk_vbox_new(FALSE, 0);
    menubar = gtk_ui_manager_get_widget(w->ui, "/Menu");
    toolbar = gtk_ui_manager_get_widget(w->ui, "/Toolbar");
    tbstyle_add(toolbar);   /* normal o compacta (Ctrl+Alt+H) */
    tbstyle_watch(gtk_action_group_get_action(w->actions, "ToolbarCompact"));
    gtk_box_pack_start(GTK_BOX(vbox), menubar, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), toolbar, FALSE, FALSE, 0);

    /* panel lateral: la lista de documentos */
    w->side_store = gtk_list_store_new(SIDE_N, G_TYPE_ICON, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_POINTER);
    w->side_tv = gtk_tree_view_new_with_model(GTK_TREE_MODEL(w->side_store));
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(w->side_tv), FALSE);
    gtk_tree_view_set_tooltip_column(GTK_TREE_VIEW(w->side_tv), SIDE_TOOLTIP);
    gtk_tree_view_set_enable_search(GTK_TREE_VIEW(w->side_tv), FALSE);
    col = gtk_tree_view_column_new();
    r = gtk_cell_renderer_pixbuf_new();
    g_object_set(r, "stock-size", GTK_ICON_SIZE_LARGE_TOOLBAR, "xpad", 2, NULL);
    gtk_tree_view_column_pack_start(col, r, FALSE);
    gtk_tree_view_column_add_attribute(col, r, "gicon", SIDE_ICON);
    r = gtk_cell_renderer_text_new();
    g_object_set(r, "ellipsize", PANGO_ELLIPSIZE_END, "ypad", 2, NULL);
    gtk_tree_view_column_pack_start(col, r, TRUE);
    gtk_tree_view_column_add_attribute(col, r, "markup", SIDE_MARKUP);
    gtk_tree_view_append_column(GTK_TREE_VIEW(w->side_tv), col);
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(w->side_tv)), "changed",
                     G_CALLBACK(on_side_selection), w);
    g_signal_connect(w->side_tv, "button-press-event", G_CALLBACK(on_side_button), w);
    g_signal_connect(w->side_tv, "row-activated", G_CALLBACK(on_side_activated), w);
    w->side_sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(w->side_sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(w->side_sw), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(w->side_sw), w->side_tv);

    w->notebook = gtk_notebook_new();
    gtk_notebook_set_scrollable(GTK_NOTEBOOK(w->notebook), TRUE);
    gtk_notebook_set_show_border(GTK_NOTEBOOK(w->notebook), FALSE);
    g_signal_connect_after(w->notebook, "switch-page", G_CALLBACK(on_page_switched), w);
    g_signal_connect(w->notebook, "page-reordered", G_CALLBACK(on_page_reordered), w);

    w->paned = gtk_hpaned_new();
    gtk_paned_pack1(GTK_PANED(w->paned), w->side_sw, FALSE, FALSE);
    gtk_paned_pack2(GTK_PANED(w->paned), w->notebook, TRUE, TRUE);
    gtk_paned_set_position(GTK_PANED(w->paned), prefs.side_width);
    gtk_box_pack_start(GTK_BOX(vbox), w->paned, TRUE, TRUE, 0);

    w->statusbar = gtk_statusbar_new();
    gtk_box_pack_start(GTK_BOX(vbox), w->statusbar, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(w->win), vbox);

    g_signal_connect(w->win, "key-press-event", G_CALLBACK(on_key_press), w);
    g_signal_connect(w->win, "delete-event", G_CALLBACK(on_delete), w);
    g_signal_connect(w->win, "window-state-event", G_CALLBACK(on_window_state), w);

    gtk_widget_show_all(vbox);
    w->side_tabs = prefs.side_tabs;
    apply_side_tabs(w);
    return w;
}
