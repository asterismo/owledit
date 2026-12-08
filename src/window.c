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
#include <sys/stat.h>
#include <glib/gstdio.h>
#include "owledit.h"
#include "tbstyle.h"

#define MODIFIED_COLOR "#c4161c"

static void update_actions(OwlWindow *w);
static void side_refresh(OwlWindow *w);
static void toggle_mark(OwlDoc *d, sptr_t line);
static void disk_bar_update(OwlDoc *d);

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
    int n = gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), d->page);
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
        m = g_strdup_printf("<span foreground='" MODIFIED_COLOR "' weight='bold'>*%s</span>", esc);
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
        owl_window_sync_menus(w);
    }
}

/* «Modificado» en rojo en la barra de estado, para el documento actual */
static void
update_mod_label(OwlWindow *w)
{
    OwlDoc *d = owl_window_current(w);
    if (!w->mod_label)
        return;
    if (d && d->modified) {
        char *m = g_markup_printf_escaped("<span foreground='" MODIFIED_COLOR "' weight='bold'>%s</span>",
                                          _("Modified"));
        gtk_label_set_markup(GTK_LABEL(w->mod_label), m);
        g_free(m);
        gtk_widget_set_tooltip_text(w->mod_label, _("The document has changes that are not saved yet"));
    } else {
        gtk_label_set_text(GTK_LABEL(w->mod_label), "");
        gtk_widget_set_tooltip_text(w->mod_label, NULL);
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
    g_string_append_printf(s, "     %s     %s     %s     %s     ",
                           SSM(d, SCI_GETOVERTYPE, 0, 0) ? _("OVR") : _("INS"),
                           d->ft ? ft_name(d->ft) : "", doc_encoding_label(d), doc_eol_name(d));
    if (SSM(d, SCI_GETUSETABS, 0, 0))
        g_string_append_printf(s, _("Tabs (%ld)"), (long)SSM(d, SCI_GETTABWIDTH, 0, 0));
    else
        g_string_append_printf(s, _("Spaces (%ld)"), (long)SSM(d, SCI_GETINDENT, 0, 0));
    if (d->readonly)
        g_string_append_printf(s, "     %s", _("read-only"));
    if (d->large)
        g_string_append_printf(s, "     %s", _("large file: no colors"));

    update_mod_label(w);
    ctx = gtk_statusbar_get_context_id(GTK_STATUSBAR(w->statusbar), "pos");
    gtk_statusbar_pop(GTK_STATUSBAR(w->statusbar), ctx);
    if (w->flash_msg) {
        /* hay un aviso: que siga arriba hasta que se vaya */
        guint fctx = gtk_statusbar_get_context_id(GTK_STATUSBAR(w->statusbar), "flash");
        gtk_statusbar_pop(GTK_STATUSBAR(w->statusbar), fctx);
        gtk_statusbar_push(GTK_STATUSBAR(w->statusbar), ctx, s->str);
        gtk_statusbar_push(GTK_STATUSBAR(w->statusbar), fctx, w->flash_msg);
    } else {
        gtk_statusbar_push(GTK_STATUSBAR(w->statusbar), ctx, s->str);
    }
    g_string_free(s, TRUE);
}

static gboolean
flash_done(gpointer data)
{
    OwlWindow *w = data;
    guint ctx = gtk_statusbar_get_context_id(GTK_STATUSBAR(w->statusbar), "flash");
    gtk_statusbar_pop(GTK_STATUSBAR(w->statusbar), ctx);
    w->flash_id = 0;
    g_free(w->flash_msg);
    w->flash_msg = NULL;
    return FALSE;
}

/* un aviso en la barra de estado, que se va solo a los 5 segundos */
void
owl_window_flash(OwlWindow *w, const char *msg)
{
    guint ctx = gtk_statusbar_get_context_id(GTK_STATUSBAR(w->statusbar), "flash");
    gtk_statusbar_pop(GTK_STATUSBAR(w->statusbar), ctx);
    gtk_statusbar_push(GTK_STATUSBAR(w->statusbar), ctx, msg);
    g_free(w->flash_msg);
    w->flash_msg = g_strdup(msg);
    if (w->flash_id)
        g_source_remove(w->flash_id);
    w->flash_id = g_timeout_add_seconds(5, flash_done, w);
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
        int n = gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), d->page);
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

static gboolean check_disk_idle(gpointer data);

static void
on_page_switched(GtkNotebook *nb, gpointer page, guint num, OwlWindow *w)
{
    /* al cambiar de documento, también se mira si cambió en el disco */
    if (!w->disk_check_id)
        w->disk_check_id = g_idle_add(check_disk_idle, w);
    /* la terminal va a la carpeta del documento (si espera un comando) */
    {
        OwlDoc *d = owl_window_current(w);
        if (d && d->path) {
            char *dir = g_path_get_dirname(d->path);
            term_follow(w, dir);
            g_free(dir);
        }
    }
    owl_window_sync_menus(w);
    if (w->search)
        search_refresh_later(w);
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
        d->sci_modified = n->nmhdr.code == SCN_SAVEPOINTLEFT;
        d->modified = d->sci_modified || d->meta_changed;
        owl_window_doc_changed(w, d);
        break;
    case SCN_MODIFIED:
        backup_doc_modified(d, n);
        break;
    case SCN_CHARADDED:
        edit_auto_indent(d, n->ch);
        break;
    case SCN_UPDATEUI:
        update_margin(d);
        if (n->updated & (SC_UPDATE_CONTENT | SC_UPDATE_SELECTION | SC_UPDATE_V_SCROLL))
            overview_update(d);
        /* en los grandes se resalta solo lo que se ve: al desplazarse, de nuevo */
        if (d->large && (n->updated & SC_UPDATE_V_SCROLL) && d == owl_window_current(w))
            search_refresh_later(w);
        if (n->updated & (SC_UPDATE_SELECTION | SC_UPDATE_CONTENT))
            edit_brace_match(d);
        if (d == owl_window_current(w)) {
            owl_window_update_status(w);
            if (n->updated & SC_UPDATE_CONTENT) {
                update_actions(w);
                search_refresh_later(w);
            }
        }
        break;
    case SCN_MARGINCLICK:
        /* clic en el margen de los marcadores: poner o sacar uno (el del
         * plegado lo maneja Scintilla) */
        if (n->margin != 1)
            break;
        toggle_mark(d, SSM(d, SCI_LINEFROMPOSITION, n->position, 0));
        overview_update(d);
        break;
    case SCN_URIDROPPED:
        if (n->text)
            open_uri_list(w, n->text);
        break;
    default:
        break;
    }
}

/* menú abierto desde el teclado: debajo del cursor del texto */
static void
menu_at_caret(GtkMenu *menu, gint *x, gint *y, gboolean *push_in, gpointer data)
{
    OwlDoc    *d = data;
    sptr_t     pos = SSM(d, SCI_GETCURRENTPOS, 0, 0);
    GdkWindow *gw = gtk_widget_get_window(d->sci);
    gint       ox = 0, oy = 0;

    if (gw)
        gdk_window_get_origin(gw, &ox, &oy);
    *x = ox + d->sci->allocation.x + (gint)SSM(d, SCI_POINTXFROMPOSITION, 0, pos);
    *y = oy + d->sci->allocation.y + (gint)SSM(d, SCI_POINTYFROMPOSITION, 0, pos)
         + (gint)SSM(d, SCI_TEXTHEIGHT, SSM(d, SCI_LINEFROMPOSITION, pos, 0), 0);
    {
        /* si no entra abajo, se sube lo necesario (sin flechitas de desplazamiento) */
        GtkRequisition req;
        gint           sh = gdk_screen_get_height(gtk_widget_get_screen(GTK_WIDGET(menu)));
        gint           sw = gdk_screen_get_width(gtk_widget_get_screen(GTK_WIDGET(menu)));
        gtk_widget_size_request(GTK_WIDGET(menu), &req);
        if (*y + req.height > sh)
            *y = MAX(0, sh - req.height);
        if (*x + req.width > sw)
            *x = MAX(0, sw - req.width);
    }
    *push_in = FALSE;
}

void
owl_window_popup(OwlWindow *w, const char *path, GdkEventButton *ev)
{
    GtkWidget *menu = gtk_ui_manager_get_widget(w->ui, path);
    OwlDoc    *d = owl_window_current(w);

    update_actions(w);
    owl_window_sync_menus(w);
    if (ev || !d)
        gtk_menu_popup(GTK_MENU(menu), NULL, NULL, NULL, NULL,
                       ev ? ev->button : 0, ev ? ev->time : gtk_get_current_event_time());
    else
        gtk_menu_popup(GTK_MENU(menu), NULL, NULL, menu_at_caret, d, 0, gtk_get_current_event_time());
}

static void
popup_menu(OwlWindow *w, GdkEventButton *ev)
{
    owl_window_popup(w, "/Popup", ev);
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
    /* Esc en el texto también apaga el resaltado de la búsqueda */
    if (ev->keyval == GDK_Escape && mods == 0 && search_marks_on(d->win))
        search_clear_marks(d->win);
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
    /* la página: arriba, si hace falta, el aviso de que el archivo cambió
     * en el disco; abajo el texto y, a la derecha, la franja con las marcas */
    d->page = gtk_vbox_new(FALSE, 0);
    d->body = gtk_hbox_new(FALSE, 0);
    d->overview = overview_new(d);
    gtk_box_pack_start(GTK_BOX(d->body), d->sci, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(d->body), d->overview, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(d->page), d->body, TRUE, TRUE, 0);
    g_object_set_data(G_OBJECT(d->page), "owl-doc", d);
    gtk_widget_show(d->sci);
    gtk_widget_show(d->body);
    gtk_widget_set_visible(d->overview, prefs.overview);
    gtk_widget_show(d->page);

    n = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
    n = gtk_notebook_insert_page(GTK_NOTEBOOK(w->notebook), d->page, d->tab, n + 1);
    gtk_notebook_set_tab_reorderable(GTK_NOTEBOOK(w->notebook), d->page, TRUE);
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

/* ---------------------------------------------------------------------
 * archivos grandes: memoria libre y ventana de progreso
 * ------------------------------------------------------------------ */

/* memoria que se puede usar sin echar mano de la swap (MemAvailable) */
static goffset
mem_available(void)
{
    char   *txt = NULL;
    goffset kb = -1;
    if (g_file_get_contents("/proc/meminfo", &txt, NULL, NULL)) {
        const char *p = strstr(txt, "MemAvailable:");
        if (p)
            kb = g_ascii_strtoll(p + 13, NULL, 10);
        g_free(txt);
    }
    return kb < 0 ? -1 : kb * 1024;
}

/* Antes de abrir uno grande: ¿entra? FALSE si no hay que abrirlo. */
static gboolean
large_file_ok(OwlWindow *w, const char *path, goffset size)
{
    char   *disp = g_filename_display_name(path), *sz = g_format_size((guint64)size), *msg;
    goffset avail = mem_available();
    gboolean ok = TRUE;

#if GLIB_SIZEOF_VOID_P == 4
    /* en 32 bits un programa tiene unos 3 GB de direcciones, y el texto
     * tiene que ir en un solo bloque */
    if (size > (goffset)1536 * 1024 * 1024) {
        msg = g_strdup_printf(_("«%s» is too big (%s)"), disp, sz);
        dialog_error(w, msg, _("On a 32-bit system OwlEdit opens files of up to 1.5 GB. "
                               "To look at it, split it with «split» or use «less»."));
        g_free(msg); g_free(disp); g_free(sz);
        return FALSE;
    }
#endif
    /* hace falta un poco más que el archivo (el índice de líneas y el margen) */
    if (avail >= 0 && size + size / 10 + (goffset)64 * 1024 * 1024 > avail) {
        char *fr = g_format_size((guint64)avail);
        char *sec = g_strdup_printf(_("It needs about %s of memory and there are %s free. "
                                      "Opening it may make the computer very slow while it uses "
                                      "the swap."), sz, fr);
        msg = g_strdup_printf(_("«%s» is very big"), disp);
        ok = dialog_confirm(w, msg, sec, _("_Open Anyway"), GTK_STOCK_OPEN);
        g_free(fr); g_free(sec); g_free(msg);
    }
    g_free(disp);
    g_free(sz);
    return ok;
}

typedef struct {
    GtkWidget *win, *bar;
    gboolean   cancel;
    double     last;
} Progress;

static void
on_progress_cancel(GtkWidget *b, Progress *p)
{
    p->cancel = TRUE;
}

static gboolean
on_progress_delete(GtkWidget *wid, GdkEvent *ev, Progress *p)
{
    p->cancel = TRUE;
    return TRUE;
}

/* lo llama document.c en cada tramo leído; mantiene viva la ventana */
static gboolean
progress_step(double f, gpointer data)
{
    Progress *p = data;
    if (f - p->last >= 0.01 || f >= 1.0) {
        char *t = g_strdup_printf("%d %%", (int)(f * 100));
        gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(p->bar), CLAMP(f, 0.0, 1.0));
        gtk_progress_bar_set_text(GTK_PROGRESS_BAR(p->bar), t);
        g_free(t);
        p->last = f;
    }
    while (gtk_events_pending())
        gtk_main_iteration();
    return !p->cancel;
}

/* para los archivos grandes: una ventanita con la barra y «Cancelar» */
static Progress *
progress_begin(OwlWindow *w, const char *path)
{
    struct stat st;
    Progress   *p;
    GtkWidget  *box, *lab, *btn, *bb;
    char       *name, *txt;

    if (g_stat(path, &st) != 0 || st.st_size < OWL_LARGE_FILE)
        return NULL;
    p = g_new0(Progress, 1);
    p->win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(p->win), OWL_NAME);
    gtk_window_set_transient_for(GTK_WINDOW(p->win), GTK_WINDOW(w->win));
    gtk_window_set_modal(GTK_WINDOW(p->win), TRUE);
    gtk_window_set_position(GTK_WINDOW(p->win), GTK_WIN_POS_CENTER_ON_PARENT);
    gtk_window_set_resizable(GTK_WINDOW(p->win), FALSE);
    box = gtk_vbox_new(FALSE, 8);
    gtk_container_set_border_width(GTK_CONTAINER(box), 12);
    name = util_display_name(path);
    {
        char *sz = g_format_size((guint64)st.st_size);
        txt = g_strdup_printf(_("Opening «%s» (%s)…"), name, sz);
        g_free(sz);
    }
    lab = gtk_label_new(txt);
    p->bar = gtk_progress_bar_new();
    gtk_widget_set_size_request(p->bar, 320, -1);
    bb = gtk_hbutton_box_new();
    gtk_button_box_set_layout(GTK_BUTTON_BOX(bb), GTK_BUTTONBOX_END);
    btn = gtk_button_new_from_stock(GTK_STOCK_CANCEL);
    gtk_container_add(GTK_CONTAINER(bb), btn);
    gtk_box_pack_start(GTK_BOX(box), lab, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), p->bar, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), bb, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(p->win), box);
    g_signal_connect(btn, "clicked", G_CALLBACK(on_progress_cancel), p);
    g_signal_connect(p->win, "delete-event", G_CALLBACK(on_progress_delete), p);
    gtk_widget_show_all(p->win);
    g_free(name);
    g_free(txt);
    doc_set_progress_hook(progress_step, p);
    progress_step(0.0, p);
    return p;
}

static void
progress_end(Progress *p)
{
    doc_set_progress_hook(NULL, NULL);
    if (!p)
        return;
    gtk_widget_destroy(p->win);
    g_free(p);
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
        struct stat st;
        Progress   *prog;
        gboolean    loaded;
        if (g_stat(abs, &st) == 0 && st.st_size >= OWL_LARGE_FILE && !large_file_ok(w, abs, st.st_size)) {
            gtk_widget_destroy(d->sci);
            doc_free(d);
            g_free(abs);
            return NULL;
        }
        prog = progress_begin(w, abs);
        loaded = doc_load(d, abs, FALSE, &err);
        progress_end(prog);
        if (!loaded && g_error_matches(err, OWL_DOC_ERROR, OWL_DOC_ERROR_CANCELLED)) {
            g_error_free(err);
            gtk_widget_destroy(d->sci);
            doc_free(d);
            g_free(abs);
            return NULL;
        }
        if (!loaded) {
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
        doc_detect(d);
    }
    g_free(w->last_dir);
    w->last_dir = g_path_get_dirname(abs);
    g_free(abs);

    owl_window_add_doc(w, d, focus);
    /* si ya se lo había abierto antes: cursor y marcadores como estaban */
    if (d->disk_known) {
        recent_apply(d);
        overview_update(d);
        owl_window_recent_changed(w);
    }
    /* el «sin título» vacío del arranque se reemplaza, como en Geany */
    if (cur && cur != d && doc_is_pristine(cur)) {
        int n = gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), cur->page);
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

    edit_before_save(d);     /* espacios al final y salto final, si se pidió */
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
        disk_bar_update(d);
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
    if (d->path && d->disk_known) {
        recent_add(d);       /* dónde quedó, para la próxima vez */
        owl_window_recent_changed(w);
    }
    n = gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), d->page);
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

    /* los documentos abiertos, para la próxima vez (antes de cerrarlos) */
    session_save(w);
    if (gtk_widget_get_visible(w->term_box))
        prefs.terminal_height = MAX(60, w->term_box->allocation.height);

    w->quitting = TRUE;
    if (!close_all(w)) {
        w->quitting = FALSE;
        return;
    }
    prefs_save();
    backup_end();
    term_destroy(w);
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
gboolean owl_window_save(OwlWindow *w, OwlDoc *d) { return save_doc(w, d, FALSE); }
static void a_recover(GtkAction *a, OwlWindow *w) { backup_recover(w, TRUE); }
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

static void a_reload(GtkAction *a, OwlWindow *w) { CUR_OR_RETURN(d); owl_window_reload(w, d); }

void
owl_window_reload(OwlWindow *w, OwlDoc *d)
{
    GError *err = NULL;

    if (!d->path || !g_file_test(d->path, G_FILE_TEST_EXISTS))
        return;
    if (d->modified &&
        !dialog_confirm(w, _("Discard the changes and reload?"),
                        _("The file is read again from the disk. You can still get the "
                          "changes back with Undo."), _("_Reload"), GTK_STOCK_REFRESH))
        return;
    /* con la misma codificación con que se está leyendo; si ya no sirve
     * (el archivo cambió mucho), se vuelve a adivinar */
    {
        char    *path = g_strdup(d->path), *enc = g_strdup(d->encoding);
        gboolean bom  = d->bom, ok;
        Progress *prog = progress_begin(w, path);
        ok = doc_load_as(d, path, TRUE, enc, bom, NULL) || doc_load(d, path, TRUE, &err);
        progress_end(prog);
        if (!ok) {
            dialog_error(w, _("Could not reload the file"), err->message);
            g_error_free(err);
        }
        g_free(path);
        g_free(enc);
    }
    owl_window_doc_changed(w, d);
    disk_bar_update(d);
}

/* vuelve a leer el archivo con la codificación elegida en el menú
 * (para cuando se adivinó mal); se puede deshacer */
static void
a_reload_as(GtkAction *a, OwlWindow *w)
{
    GError *err = NULL;
    char   *enc, *path;
    gboolean bom, ok;
    CUR_OR_RETURN(d);

    if (!d->path || !g_file_test(d->path, G_FILE_TEST_EXISTS)) {
        gdk_beep();
        return;
    }
    if (d->sci_modified &&
        !dialog_confirm(w, _("Discard the changes and reload?"),
                        _("The file is read again from the disk. You can still get the "
                          "changes back with Undo."), _("_Reload"), GTK_STOCK_REFRESH))
        return;
    enc = g_strdup(d->encoding);
    bom = d->bom;
    path = g_strdup(d->path);
    {
        Progress *prog = progress_begin(w, path);
        ok = doc_load_as(d, path, TRUE, enc, bom, &err);
        progress_end(prog);
    }
    if (!ok) {
        char *msg = g_strdup_printf(_("Could not read the file as %s"), doc_encoding_label(d));
        dialog_error(w, msg, err->message);
        g_free(msg);
        g_error_free(err);
    }
    g_free(enc);
    g_free(path);
    owl_window_doc_changed(w, d);
}

static void a_close(GtkAction *a, OwlWindow *w) { CUR_OR_RETURN(d); owl_window_close_doc(w, d); }
static void a_close_all(GtkAction *a, OwlWindow *w) { close_all(w); }
static void a_quit(GtkAction *a, OwlWindow *w) { owl_window_quit(w); }

static void a_undo(GtkAction *a, OwlWindow *w)   { CUR_OR_RETURN(d); SSM(d, SCI_UNDO, 0, 0); }
static void a_redo(GtkAction *a, OwlWindow *w)   { CUR_OR_RETURN(d); SSM(d, SCI_REDO, 0, 0); }
static void a_cut(GtkAction *a, OwlWindow *w)    { CUR_OR_RETURN(d); SSM(d, SCI_CUT, 0, 0); }
static void a_copy(GtkAction *a, OwlWindow *w)   { CUR_OR_RETURN(d); SSM(d, SCI_COPY, 0, 0); }
static void a_paste(GtkAction *a, OwlWindow *w)  { CUR_OR_RETURN(d); edit_paste(d); }
static void a_comment(GtkAction *a, OwlWindow *w)   { CUR_OR_RETURN(d); edit_toggle_comment(d); }
static void a_duplicate(GtkAction *a, OwlWindow *w) { CUR_OR_RETURN(d); SSM(d, SCI_SELECTIONDUPLICATE, 0, 0); }
static void a_delete_line(GtkAction *a, OwlWindow *w) { CUR_OR_RETURN(d); SSM(d, SCI_LINEDELETE, 0, 0); }
static void a_move_up(GtkAction *a, OwlWindow *w)   { CUR_OR_RETURN(d); edit_move_lines(d, -1); }
static void a_move_down(GtkAction *a, OwlWindow *w) { CUR_OR_RETURN(d); edit_move_lines(d, 1); }
static void a_join(GtkAction *a, OwlWindow *w)      { CUR_OR_RETURN(d); edit_join_lines(d); }
static void a_indent(GtkAction *a, OwlWindow *w)    { CUR_OR_RETURN(d); edit_indent(d, 1); }
static void a_unindent(GtkAction *a, OwlWindow *w)  { CUR_OR_RETURN(d); edit_indent(d, -1); }
static void a_upper(GtkAction *a, OwlWindow *w)     { CUR_OR_RETURN(d); edit_change_case(d, TRUE); }
static void a_lower(GtkAction *a, OwlWindow *w)     { CUR_OR_RETURN(d); edit_change_case(d, FALSE); }
static void a_caret_up(GtkAction *a, OwlWindow *w)  { CUR_OR_RETURN(d); edit_add_caret(d, -1); }
static void a_caret_down(GtkAction *a, OwlWindow *w) { CUR_OR_RETURN(d); edit_add_caret(d, 1); }

static void
a_font(GtkAction *a, OwlWindow *w)
{
    GList *docs, *l;
    if (!dialog_font(w))
        return;
    docs = owl_window_docs(w);
    for (l = docs; l; l = l->next) {
        doc_apply_font(l->data);
        update_margin(l->data);
    }
    g_list_free(docs);
    prefs_save();
}

static void
a_choose_ft(GtkAction *a, OwlWindow *w)
{
    owl_window_popup(w, "/FtPopup", NULL);
}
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
        OwlDoc *d = l->data;
        doc_apply_view(d);
        update_margin(d);
        if (d->overview)
            gtk_widget_set_visible(d->overview, prefs.overview);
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
VIEW_TOGGLE(a_indent_guides, indent_guides)
VIEW_TOGGLE(a_overview, overview)

/* Las preferencias cambiaron: a todos los documentos (colores, fuente,
 * interlineado, guía, plegado, tabulación) y a la terminal. */
void
owl_window_apply_prefs(OwlWindow *w)
{
    GList *docs = owl_window_docs(w), *l;
    for (l = docs; l; l = l->next) {
        OwlDoc *d = l->data;
        SSM(d, SCI_SETTABWIDTH, prefs.tab_width, 0);
        ft_apply(d, d->ft);       /* propiedades del lexer (plegado) y colores */
        doc_apply_view(d);
        update_margin(d);
        if (d->overview)
            gtk_widget_queue_draw(d->overview);
    }
    g_list_free(docs);
    term_apply_font(w);
    owl_window_sync_menus(w);
    prefs_save();
}

static void
a_folding(GtkToggleAction *a, OwlWindow *w)
{
    prefs.folding = gtk_toggle_action_get_active(a);
    if (gtk_widget_get_visible(w->win))
        owl_window_apply_prefs(w);
}
static void a_fold_all(GtkAction *a, OwlWindow *w)   { CUR_OR_RETURN(d); edit_fold(d, -1); }
static void a_unfold_all(GtkAction *a, OwlWindow *w) { CUR_OR_RETURN(d); edit_fold(d, 1); }
static void a_fold_here(GtkAction *a, OwlWindow *w)  { CUR_OR_RETURN(d); edit_fold(d, 0); }

static void
a_terminal(GtkToggleAction *a, OwlWindow *w)
{
    if (w->sync_guard)
        return;
    term_set_visible(w, gtk_toggle_action_get_active(a));
}

/* la casilla de Ver → Terminal sigue a la terminal (F4, exit…) */
void
owl_window_terminal_shown(OwlWindow *w, gboolean on)
{
    GtkAction *a = gtk_action_group_get_action(w->actions, "Terminal");
    w->sync_guard++;
    gtk_toggle_action_set_active(GTK_TOGGLE_ACTION(a), on);
    w->sync_guard--;
}

static void a_prefs(GtkAction *a, OwlWindow *w) { prefs_dialog(w); }

/* ---- Archivo → Recientes -------------------------------------------- */

static void
on_recent_item(GtkAction *a, OwlWindow *w)
{
    const char *path = g_object_get_data(G_OBJECT(a), "owl-path");
    if (!path)
        return;
    if (!g_file_test(path, G_FILE_TEST_IS_REGULAR)) {
        char *disp = g_filename_display_name(path);
        char *msg  = g_strdup_printf(_("«%s» is no longer on the disk"), disp);
        owl_window_flash(w, msg);
        g_free(msg);
        g_free(disp);
        recent_forget(path);
        owl_window_recent_changed(w);
        return;
    }
    owl_window_open(w, path, TRUE);
}

/* doble guion bajo: que «mi_archivo» no se lea como un atajo */
static char *
escape_mnemonic(const char *s)
{
    GString *g = g_string_new(NULL);
    for (; *s; s++) {
        if (*s == '_')
            g_string_append_c(g, '_');
        g_string_append_c(g, *s);
    }
    return g_string_free(g, FALSE);
}

void
owl_window_recent_changed(OwlWindow *w)
{
    char **paths;
    int    n, i;

    if (w->recent_merge) {
        gtk_ui_manager_remove_ui(w->ui, w->recent_merge);
        w->recent_merge = 0;
    }
    if (w->recent_actions) {
        gtk_ui_manager_remove_action_group(w->ui, w->recent_actions);
        g_object_unref(w->recent_actions);
    }
    w->recent_actions = gtk_action_group_new("OwlRecent");
    gtk_ui_manager_insert_action_group(w->ui, w->recent_actions, -1);
    w->recent_merge = gtk_ui_manager_new_merge_id(w->ui);
    paths = recent_list(&n);
    for (i = 0; i < n; i++) {
        char      name[24];
        char      *disp = util_display_name(paths[i]), *dir = util_display_dir(paths[i]);
        char      *e = escape_mnemonic(disp), *label, *tip = g_filename_display_name(paths[i]);
        GtkAction *a;
        label = g_strdup_printf("_%d  %s   (%s)", (i + 1) % 10, e, dir ? dir : "");
        g_snprintf(name, sizeof name, "Recent%d", i);
        a = gtk_action_new(name, label, tip, NULL);
        g_object_set_data_full(G_OBJECT(a), "owl-path", g_strdup(paths[i]), g_free);
        g_signal_connect(a, "activate", G_CALLBACK(on_recent_item), w);
        gtk_action_group_add_action(w->recent_actions, a);
        g_object_unref(a);
        gtk_ui_manager_add_ui(w->ui, w->recent_merge, "/Menu/FileMenu/RecentMenu/RecentItems",
                              name, name, GTK_UI_MANAGER_MENUITEM, FALSE);
        gtk_ui_manager_add_ui(w->ui, w->recent_merge, "/RecentPopup/RecentItems",
                              name, name, GTK_UI_MANAGER_MENUITEM, FALSE);
        g_free(disp); g_free(dir); g_free(e); g_free(label); g_free(tip);
    }
    g_strfreev(paths);
    gtk_ui_manager_ensure_update(w->ui);
    gtk_action_set_sensitive(gtk_action_group_get_action(w->actions, "ClearRecent"), n > 0);
}

/* Ctrl+Alt+O: la lista de recientes junto al cursor */
static void
a_recent_popup(GtkAction *a, OwlWindow *w)
{
    int    n;
    char **p = recent_list(&n);
    g_strfreev(p);
    if (n == 0) {
        owl_window_flash(w, _("There are no recent files yet"));
        return;
    }
    owl_window_popup(w, "/RecentPopup", NULL);
}

static void
a_clear_recent(GtkAction *a, OwlWindow *w)
{
    recent_clear();
    owl_window_recent_changed(w);
}

/* ---- marcadores: como en Geany, se pone uno en una línea para volver
 * después (no se guardan en el archivo) ---- */
static void
toggle_mark(OwlDoc *d, sptr_t line)
{
    if (SSM(d, SCI_MARKERGET, line, 0) & (1 << OWL_MARK))
        SSM(d, SCI_MARKERDELETE, line, OWL_MARK);
    else
        SSM(d, SCI_MARKERADD, line, OWL_MARK);
    overview_update(d);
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
static void a_clear_marks(GtkAction *a, OwlWindow *w) { CUR_OR_RETURN(d); SSM(d, SCI_MARKERDELETEALL, OWL_MARK, 0); overview_update(d); }

static void a_find(GtkAction *a, OwlWindow *w)        { search_show(w, FALSE, FALSE); }
static void a_find_all_docs(GtkAction *a, OwlWindow *w) { search_show(w, FALSE, TRUE); }
static void a_find_next(GtkAction *a, OwlWindow *w)   { search_next(w, 1); }
static void a_find_prev(GtkAction *a, OwlWindow *w)   { search_next(w, -1); }
static void a_find_word(GtkAction *a, OwlWindow *w)   { search_word_at_caret(w); }
static void a_replace(GtkAction *a, OwlWindow *w)     { search_show(w, TRUE, FALSE); }
static void a_mark_all(GtkAction *a, OwlWindow *w)    { search_mark_all(w); }
static void a_replace_all(GtkAction *a, OwlWindow *w) { search_replace_all(w); }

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
    { "RecentMenu", NULL, N_("Recent _Files"), NULL, NULL, NULL },
    { "RecentPopupAct", "document-open-recent", N_("Open a Recent _File…"), "<control><alt>O",
      N_("The last files opened, with the cursor where it was left"), G_CALLBACK(a_recent_popup) },
    { "ClearRecent", GTK_STOCK_CLEAR, N_("_Clear the List"), NULL, NULL, G_CALLBACK(a_clear_recent) },
    { "Recover",  "document-revert", N_("Reco_ver Documents…"), "<control><alt>R",
      N_("Get back the changes of documents that were not saved when OwlEdit closed unexpectedly"), G_CALLBACK(a_recover) },
    { "Close",    GTK_STOCK_CLOSE,   N_("_Close"),       "<control>W", N_("Close the document"), G_CALLBACK(a_close) },
    { "CloseAll", NULL,              N_("Close All Docu_ments"), "<control><shift>W", NULL, G_CALLBACK(a_close_all) },
    { "Quit",     GTK_STOCK_QUIT,    N_("_Quit"),        "<control>Q", NULL, G_CALLBACK(a_quit) },

    { "Undo",     GTK_STOCK_UNDO,    N_("_Undo"),        "<control>Z", N_("Undo"), G_CALLBACK(a_undo) },
    { "Redo",     GTK_STOCK_REDO,    N_("_Redo"),        "<control>Y", N_("Redo"), G_CALLBACK(a_redo) },
    { "Cut",      GTK_STOCK_CUT,     N_("Cu_t"),         "<control>X", NULL, G_CALLBACK(a_cut) },
    { "Copy",     GTK_STOCK_COPY,    N_("_Copy"),        "<control>C", NULL, G_CALLBACK(a_copy) },
    { "Paste",    GTK_STOCK_PASTE,   N_("_Paste"),       "<control>V", NULL, G_CALLBACK(a_paste) },
    { "SelectAll", GTK_STOCK_SELECT_ALL, N_("Select _All"), "<control>A", NULL, G_CALLBACK(a_select_all) },
    { "LinesMenu", NULL, N_("_Lines"), NULL, NULL, NULL },
    { "Comment",  NULL, N_("_Comment or Uncomment"), "<control>E", N_("Comment out the selected lines, or undo it"), G_CALLBACK(a_comment) },
    { "Duplicate", NULL, N_("_Duplicate"), "<control>D", N_("Duplicate the line or the selection"), G_CALLBACK(a_duplicate) },
    { "DeleteLine", NULL, N_("De_lete Line"), "<control>K", NULL, G_CALLBACK(a_delete_line) },
    { "MoveUp",   GTK_STOCK_GO_UP,   N_("Move _Up"),   "<alt>Up", N_("Move the lines up"), G_CALLBACK(a_move_up) },
    { "MoveDown", GTK_STOCK_GO_DOWN, N_("Move Do_wn"), "<alt>Down", N_("Move the lines down"), G_CALLBACK(a_move_down) },
    { "Join",     NULL, N_("_Join Lines"), "<control>J", NULL, G_CALLBACK(a_join) },
    { "Indent",   GTK_STOCK_INDENT,   N_("_Increase Indentation"), "<control>I", NULL, G_CALLBACK(a_indent) },
    { "Unindent", GTK_STOCK_UNINDENT, N_("Decrease I_ndentation"), "<control><shift>I", NULL, G_CALLBACK(a_unindent) },
    { "Upper",    NULL, N_("_UPPERCASE"), "<control><shift>U", N_("The selection or the word, in uppercase"), G_CALLBACK(a_upper) },
    { "Lower",    NULL, N_("l_owercase"), "<control>U", N_("The selection or the word, in lowercase"), G_CALLBACK(a_lower) },
    { "CaretUp",  NULL, N_("Add a Cursor Abo_ve"), "<control><shift>Up", N_("Add a cursor on the line above, in the same column"), G_CALLBACK(a_caret_up) },
    { "CaretDown", NULL, N_("Add a Cursor Bel_ow"), "<control><shift>Down", N_("Add a cursor on the line below, in the same column"), G_CALLBACK(a_caret_down) },
    { "Font",     GTK_STOCK_SELECT_FONT, N_("_Font…"), "F8", N_("Choose the font of the text"), G_CALLBACK(a_font) },
    { "Prefs",    GTK_STOCK_PREFERENCES, N_("Pr_eferences…"), "<control><alt>P", N_("Colors, spacing, indentation, saving, terminal…"), G_CALLBACK(a_prefs) },
    { "FoldAll",   NULL, N_("Fold _All"), "<control><alt>minus", N_("Fold every block of code"), G_CALLBACK(a_fold_all) },
    { "UnfoldAll", NULL, N_("_Unfold All"), "<control><alt>plus", NULL, G_CALLBACK(a_unfold_all) },
    { "FoldHere",  NULL, N_("Fold or Unfold This _Block"), "<control><alt>space", N_("Fold or unfold the block where the cursor is"), G_CALLBACK(a_fold_here) },
    { "FtMenu",   NULL, N_("File _Type"), NULL, NULL, NULL },
    { "EncMenu",  NULL, N_("_Encoding"), NULL, NULL, NULL },
    { "EolMenu",  NULL, N_("Line E_ndings"), NULL, NULL, NULL },
    { "IndMenu",  NULL, N_("_Indentation"), NULL, NULL, NULL },
    { "ReloadAs", GTK_STOCK_REFRESH, N_("_Read Again with This Encoding"), "<control><shift>R",
      N_("Read the file from the disk again, as the encoding chosen above"), G_CALLBACK(a_reload_as) },
    { "ChooseFt", NULL, N_("Choose the File _Type…"), "<control><shift>T", N_("Change the highlighting of this document"), G_CALLBACK(a_choose_ft) },

    { "ZoomIn",   GTK_STOCK_ZOOM_IN,  N_("Zoom _In"),    "<control>plus", NULL, G_CALLBACK(a_zoom_in) },
    { "ZoomOut",  GTK_STOCK_ZOOM_OUT, N_("Zoom _Out"),   "<control>minus", NULL, G_CALLBACK(a_zoom_out) },
    { "ZoomReset", GTK_STOCK_ZOOM_100, N_("_Normal Size"), "<control>0", NULL, G_CALLBACK(a_zoom_reset) },

    { "Find",     GTK_STOCK_FIND,    N_("_Find…"), "<control>F", N_("Find text in the document"), G_CALLBACK(a_find) },
    { "FindNext", GTK_STOCK_GO_DOWN, N_("Find _Next"), "F3", NULL, G_CALLBACK(a_find_next) },
    { "FindPrev", GTK_STOCK_GO_UP,   N_("Find _Previous"), "<shift>F3", NULL, G_CALLBACK(a_find_prev) },
    { "FindWord", NULL,              N_("Find the _Word under the Cursor"), "<control>F3", N_("Find the next place where the word (or the selection) appears"), G_CALLBACK(a_find_word) },
    { "MarkAll",  NULL,              N_("_Highlight All"), "<control><shift>A", N_("Highlight every place where the word (or the selection) appears, without moving; Esc turns it off"), G_CALLBACK(a_mark_all) },
    { "FindAll",  NULL,              N_("Find in _All Documents…"), "<control><shift>F", NULL, G_CALLBACK(a_find_all_docs) },
    { "Replace",  GTK_STOCK_FIND_AND_REPLACE, N_("_Replace…"), "<control>H", N_("Find and replace"), G_CALLBACK(a_replace) },
    { "ReplaceAll", NULL,            N_("Replace A_ll"), "<control><shift>H", N_("Replace every match (in the selection if that option is on)"), G_CALLBACK(a_replace_all) },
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
    { "Overview", NULL, N_("_Marks beside the Scroll Bar"), "<control><shift>O", N_("Show where the search matches and the markers are, beside the scroll bar"), G_CALLBACK(a_overview), TRUE },
    { "IndentGuides", NULL, N_("Indentation _Guides"), "<control><shift>G", N_("Vertical lines at each indentation level"), G_CALLBACK(a_indent_guides), FALSE },
    { "Terminal", "utilities-terminal", N_("_Terminal"), "F4", N_("A terminal below the text, in the folder of the document"), G_CALLBACK(a_terminal), FALSE },
    { "Folding", NULL, N_("Code _Folding"), "<control><alt>F", N_("Fold blocks of code with the [-] boxes in the margin"), G_CALLBACK(a_folding), TRUE },
    { "ToolbarCompact", NULL, N_("_Compact Toolbar"), TBSTYLE_ACCEL, N_("Only small icons in the toolbar, without the names"), NULL, FALSE },
};

/* orden de la lista de F1 (los encabezados de menú no van) */
const char *owl_action_order[] = {
    "New", "Open", "RecentPopupAct", "Save", "SaveAs", "SaveAll", "Reload", "Recover", "Close", "CloseAll", "Quit",
    "Undo", "Redo", "Cut", "Copy", "Paste", "SelectAll",
    "Comment", "Duplicate", "DeleteLine", "MoveUp", "MoveDown", "Join", "Indent", "Unindent",
    "Upper", "Lower", "CaretUp", "CaretDown",
    "SideTabs", "Fullscreen", "ToolbarCompact", "LineNumbers", "Wrap", "ShowEol", "ShowWs", "IndentGuides",
    "Overview", "Terminal", "Folding", "FoldAll", "UnfoldAll", "FoldHere", "Font", "Prefs",
    "ZoomIn", "ZoomOut", "ZoomReset",
    "Find", "FindNext", "FindPrev", "FindWord", "MarkAll", "FindAll", "Replace", "ReplaceAll", "GotoLine",
    "ToggleMark", "NextMark", "PrevMark", "ClearMarks",
    "ChooseFt", "ReloadAs", "NextDoc", "PrevDoc", "FocusSide",
    "Shortcuts", "About", NULL
};

static const char *ui_xml =
"<ui>"
" <menubar name='Menu'>"
"  <menu action='FileMenu'>"
"   <menuitem action='New'/><menuitem action='Open'/>"
"   <menu action='RecentMenu'><placeholder name='RecentItems'/><separator/>"
"    <menuitem action='RecentPopupAct'/><menuitem action='ClearRecent'/></menu>"
"   <separator/><menuitem action='Save'/><menuitem action='SaveAs'/><menuitem action='SaveAll'/>"
"   <separator/><menuitem action='Reload'/><menuitem action='Recover'/>"
"   <separator/><menuitem action='Close'/><menuitem action='CloseAll'/><menuitem action='Quit'/>"
"  </menu>"
"  <menu action='EditMenu'>"
"   <menuitem action='Undo'/><menuitem action='Redo'/>"
"   <separator/><menuitem action='Cut'/><menuitem action='Copy'/><menuitem action='Paste'/>"
"   <separator/><menuitem action='SelectAll'/>"
"   <separator/><menuitem action='Comment'/>"
"   <menu action='LinesMenu'><menuitem action='Duplicate'/><menuitem action='DeleteLine'/>"
"    <menuitem action='MoveUp'/><menuitem action='MoveDown'/><menuitem action='Join'/></menu>"
"   <menuitem action='Indent'/><menuitem action='Unindent'/>"
"   <menuitem action='Upper'/><menuitem action='Lower'/>"
"   <separator/><menuitem action='CaretUp'/><menuitem action='CaretDown'/>"
"   <separator/><menuitem action='Prefs'/>"
"  </menu>"
"  <menu action='ViewMenu'>"
"   <menuitem action='SideTabs'/><menuitem action='Fullscreen'/><menuitem action='ToolbarCompact'/>"
"   <separator/><menuitem action='LineNumbers'/><menuitem action='Wrap'/>"
"   <menuitem action='ShowEol'/><menuitem action='ShowWs'/><menuitem action='IndentGuides'/>"
"   <menuitem action='Overview'/><menuitem action='Terminal'/>"
"   <separator/><menuitem action='Folding'/><menuitem action='FoldAll'/>"
"   <menuitem action='UnfoldAll'/><menuitem action='FoldHere'/>"
"   <separator/><menuitem action='Font'/>"
"   <separator/><menuitem action='ZoomIn'/><menuitem action='ZoomOut'/><menuitem action='ZoomReset'/>"
"  </menu>"
"  <menu action='SearchMenu'><menuitem action='Find'/><menuitem action='FindNext'/><menuitem action='FindPrev'/>"
"   <menuitem action='FindWord'/><menuitem action='MarkAll'/><menuitem action='FindAll'/>"
"   <separator/><menuitem action='Replace'/><menuitem action='ReplaceAll'/>"
"   <separator/><menuitem action='GotoLine'/>"
"   <separator/><menuitem action='ToggleMark'/><menuitem action='NextMark'/>"
"   <menuitem action='PrevMark'/><menuitem action='ClearMarks'/></menu>"
"  <menu action='DocsMenu'>"
"   <menu action='FtMenu'><placeholder name='FtItems'/></menu>"
"   <menuitem action='ChooseFt'/>"
"   <menu action='EncMenu'><placeholder name='EncItems'/><separator/><menuitem action='ReloadAs'/></menu>"
"   <menu action='EolMenu'><placeholder name='EolItems'/></menu>"
"   <menu action='IndMenu'><placeholder name='IndItems'/></menu>"
"   <separator/><menuitem action='NextDoc'/><menuitem action='PrevDoc'/><menuitem action='FocusSide'/>"
"  </menu>"
"  <menu action='HelpMenu'><menuitem action='Shortcuts'/><menuitem action='About'/></menu>"
" </menubar>"
" <toolbar name='Toolbar'>"
"  <toolitem action='New'/><toolitem action='Open'/><toolitem action='Save'/>"
"  <separator/><toolitem action='Reload'/><toolitem action='Close'/>"
"  <separator/><toolitem action='Undo'/><toolitem action='Redo'/>"
"  <separator/><toolitem action='Find'/><toolitem action='Replace'/>"
" </toolbar>"
" <popup name='FtPopup'><placeholder name='FtItems'/></popup>"
" <popup name='RecentPopup'><placeholder name='RecentItems'/></popup>"
" <popup name='Popup'>"
"  <menuitem action='Undo'/><menuitem action='Redo'/>"
"  <separator/><menuitem action='Cut'/><menuitem action='Copy'/><menuitem action='Paste'/>"
"  <separator/><menuitem action='SelectAll'/>"
"  <separator/><menuitem action='Comment'/><menuitem action='Upper'/><menuitem action='Lower'/>"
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
 * Documentos: tipo de archivo, codificación, fin de línea y sangría
 * (submenús de opciones; muestran cómo es el documento actual)
 * ------------------------------------------------------------------ */

static const struct { const char *cs; gboolean bom; const char *label; } encodings[] = {
    { "UTF-8",        FALSE, "UTF-8" },
    { "UTF-8",        TRUE,  N_("UTF-8 with BOM") },
    { "WINDOWS-1252", FALSE, N_("Windows-1252 (Western, Windows)") },
    { "ISO-8859-1",   FALSE, N_("ISO-8859-1 (Latin-1)") },
    { "ISO-8859-15",  FALSE, N_("ISO-8859-15 (Latin-9, with €)") },
    { "UTF-16LE",     TRUE,  "UTF-16LE (BOM)" },
    { "UTF-16BE",     TRUE,  "UTF-16BE (BOM)" },
};

static const int indent_widths[] = { 2, 3, 4, 8 };

static GtkRadioAction *
radio(OwlWindow *w, GSList **group, const char *name, const char *label, int value)
{
    GtkRadioAction *a = gtk_radio_action_new(name, label, NULL, NULL, value);
    gtk_radio_action_set_group(a, *group);
    *group = gtk_radio_action_get_group(a);
    gtk_action_group_add_action(w->actions, GTK_ACTION(a));
    g_object_unref(a);
    return a;
}

static void
on_ft_changed(GtkRadioAction *a, GtkRadioAction *cur, OwlWindow *w)
{
    OwlDoc *d = owl_window_current(w);
    if (w->sync_guard || !d)
        return;
    ft_apply(d, ft_nth(gtk_radio_action_get_current_value(cur)));
    if (d->large) {
        owl_window_flash(w, _("Large files are shown without colors, to save memory"));
        owl_window_sync_menus(w);
    }
    update_margin(d);
    owl_window_update_status(w);
}

static void
on_enc_changed(GtkRadioAction *a, GtkRadioAction *cur, OwlWindow *w)
{
    OwlDoc *d = owl_window_current(w);
    int     i = gtk_radio_action_get_current_value(cur);
    if (w->sync_guard || !d)
        return;
    if (!g_ascii_strcasecmp(d->encoding, encodings[i].cs) && d->bom == encodings[i].bom)
        return;
    g_free(d->encoding);
    d->encoding = g_strdup(encodings[i].cs);
    d->bom = encodings[i].bom;
    /* se guarda con la codificación nueva: el documento queda con cambios */
    d->meta_changed = TRUE;
    d->modified = TRUE;
    owl_window_doc_changed(w, d);
    backup_schedule(d);
}

static void
on_eol_changed(GtkRadioAction *a, GtkRadioAction *cur, OwlWindow *w)
{
    OwlDoc *d = owl_window_current(w);
    if (w->sync_guard || !d)
        return;
    edit_set_eol(d, gtk_radio_action_get_current_value(cur));
    owl_window_update_status(w);
}

static void
on_indent_changed(GtkRadioAction *a, GtkRadioAction *cur, OwlWindow *w)
{
    OwlDoc  *d = owl_window_current(w);
    gboolean tabs;
    int      width;
    if (w->sync_guard || !d)
        return;
    tabs  = gtk_radio_action_get_current_value(
                GTK_RADIO_ACTION(gtk_action_group_get_action(w->actions, "IndTabs")));
    width = gtk_radio_action_get_current_value(
                GTK_RADIO_ACTION(gtk_action_group_get_action(w->actions, "IndW4")));
    SSM(d, SCI_SETUSETABS, tabs, 0);
    if (tabs) {
        SSM(d, SCI_SETTABWIDTH, width, 0);
        SSM(d, SCI_SETINDENT, 0, 0);
    } else {
        SSM(d, SCI_SETINDENT, width, 0);
    }
    owl_window_update_status(w);
}

static void
build_doc_menus(OwlWindow *w)
{
    guint   merge = gtk_ui_manager_new_merge_id(w->ui);
    GSList *g;
    GtkRadioAction *first;
    int     i;
    char    name[48];

    for (g = NULL, first = NULL, i = 0; i < ft_count(); i++) {
        GtkRadioAction *a;
        g_snprintf(name, sizeof name, "FT_%s", ft_nth(i)->id);
        a = radio(w, &g, name, ft_name(ft_nth(i)), i);
        if (!first)
            first = a;
        gtk_ui_manager_add_ui(w->ui, merge, "/Menu/DocsMenu/FtMenu/FtItems", name, name,
                              GTK_UI_MANAGER_MENUITEM, FALSE);
        gtk_ui_manager_add_ui(w->ui, merge, "/FtPopup/FtItems", name, name,
                              GTK_UI_MANAGER_MENUITEM, FALSE);
    }
    g_signal_connect(first, "changed", G_CALLBACK(on_ft_changed), w);

    for (g = NULL, first = NULL, i = 0; i < (int)G_N_ELEMENTS(encodings); i++) {
        GtkRadioAction *a;
        g_snprintf(name, sizeof name, "ENC_%d", i);
        a = radio(w, &g, name, _(encodings[i].label), i);
        if (!first)
            first = a;
        gtk_ui_manager_add_ui(w->ui, merge, "/Menu/DocsMenu/EncMenu/EncItems", name, name,
                              GTK_UI_MANAGER_MENUITEM, FALSE);
    }
    g_signal_connect(first, "changed", G_CALLBACK(on_enc_changed), w);

    g = NULL;
    first = radio(w, &g, "EOL_LF", _("LF (Linux, macOS)"), SC_EOL_LF);
    radio(w, &g, "EOL_CRLF", _("CRLF (Windows)"), SC_EOL_CRLF);
    radio(w, &g, "EOL_CR", _("CR (old Macs)"), SC_EOL_CR);
    gtk_ui_manager_add_ui(w->ui, merge, "/Menu/DocsMenu/EolMenu/EolItems", "EOL_LF", "EOL_LF", GTK_UI_MANAGER_MENUITEM, FALSE);
    gtk_ui_manager_add_ui(w->ui, merge, "/Menu/DocsMenu/EolMenu/EolItems", "EOL_CRLF", "EOL_CRLF", GTK_UI_MANAGER_MENUITEM, FALSE);
    gtk_ui_manager_add_ui(w->ui, merge, "/Menu/DocsMenu/EolMenu/EolItems", "EOL_CR", "EOL_CR", GTK_UI_MANAGER_MENUITEM, FALSE);
    g_signal_connect(first, "changed", G_CALLBACK(on_eol_changed), w);

    g = NULL;
    first = radio(w, &g, "IndTabs", _("_Tabs"), 1);
    radio(w, &g, "IndSpaces", _("_Spaces"), 0);
    gtk_ui_manager_add_ui(w->ui, merge, "/Menu/DocsMenu/IndMenu/IndItems", "IndTabs", "IndTabs", GTK_UI_MANAGER_MENUITEM, FALSE);
    gtk_ui_manager_add_ui(w->ui, merge, "/Menu/DocsMenu/IndMenu/IndItems", "IndSpaces", "IndSpaces", GTK_UI_MANAGER_MENUITEM, FALSE);
    gtk_ui_manager_add_ui(w->ui, merge, "/Menu/DocsMenu/IndMenu/IndItems", "IndSep", NULL, GTK_UI_MANAGER_SEPARATOR, FALSE);
    g_signal_connect(first, "changed", G_CALLBACK(on_indent_changed), w);
    g = NULL;
    first = NULL;
    for (i = 0; i < (int)G_N_ELEMENTS(indent_widths); i++) {
        char *label = g_strdup_printf(_("Width _%d"), indent_widths[i]);
        GtkRadioAction *a;
        g_snprintf(name, sizeof name, "IndW%d", indent_widths[i]);
        a = radio(w, &g, name, label, indent_widths[i]);
        if (!first)
            first = a;
        g_free(label);
        gtk_ui_manager_add_ui(w->ui, merge, "/Menu/DocsMenu/IndMenu/IndItems", name, name,
                              GTK_UI_MANAGER_MENUITEM, FALSE);
    }
    g_signal_connect(first, "changed", G_CALLBACK(on_indent_changed), w);
}

static void
set_radio(OwlWindow *w, const char *name, int value)
{
    GtkAction *a = gtk_action_group_get_action(w->actions, name);
    if (a)
        gtk_radio_action_set_current_value(GTK_RADIO_ACTION(a), value);
}

/* los submenús muestran cómo es el documento actual */
void
owl_window_sync_menus(OwlWindow *w)
{
    OwlDoc *d = owl_window_current(w);
    int     i, width;

    if (!d)
        return;
    w->sync_guard++;
    for (i = 0; i < ft_count(); i++)
        if (ft_nth(i) == d->ft)
            set_radio(w, "FT_text", i);
    for (i = 0; i < (int)G_N_ELEMENTS(encodings); i++)
        if (!g_ascii_strcasecmp(d->encoding, encodings[i].cs) && d->bom == encodings[i].bom)
            set_radio(w, "ENC_0", i);
    set_radio(w, "EOL_LF", (int)SSM(d, SCI_GETEOLMODE, 0, 0));
    set_radio(w, "IndTabs", (int)SSM(d, SCI_GETUSETABS, 0, 0));
    width = (int)(SSM(d, SCI_GETUSETABS, 0, 0) ? SSM(d, SCI_GETTABWIDTH, 0, 0) : SSM(d, SCI_GETINDENT, 0, 0));
    if (width <= 0)
        width = (int)SSM(d, SCI_GETTABWIDTH, 0, 0);
    for (i = 0; i < (int)G_N_ELEMENTS(indent_widths); i++)
        if (indent_widths[i] == width)
            set_radio(w, "IndW2", width);
    w->sync_guard--;
}

/* ---------------------------------------------------------------------
 * teclas que no son de ningún menú
 * ------------------------------------------------------------------ */

static gboolean
on_key_press(GtkWidget *win, GdkEventKey *ev, OwlWindow *w)
{
    guint      mods  = ev->state & gtk_accelerator_get_default_mod_mask();
    GtkWidget *focus = gtk_window_get_focus(GTK_WINDOW(win));

    /* en la terminal, las teclas son de ella (Ctrl+C, Ctrl+W, Ctrl+R…) */
    if (term_key(w, ev))
        return TRUE;

    /* En una caja de texto (la de buscar), la tecla es primero de ella:
     * Ctrl+A, Ctrl+C, Supr… actúan ahí y no en el documento. Lo que la
     * caja no usa (F3, Ctrl+H…) sigue a los atajos. */
    if (focus && GTK_IS_EDITABLE(focus)) {
        if (gtk_window_propagate_key_event(GTK_WINDOW(win), ev))
            return TRUE;
        /* deshacer y rehacer no tienen que tocar el documento desde ahí */
        if ((mods == GDK_CONTROL_MASK || mods == (GDK_CONTROL_MASK | GDK_SHIFT_MASK)) &&
            (ev->keyval == GDK_z || ev->keyval == GDK_Z || ev->keyval == GDK_y || ev->keyval == GDK_Y))
            return TRUE;
    }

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

/* ---------------------------------------------------------------------
 * el archivo cambió (o se borró) en el disco mientras estaba abierto
 * ------------------------------------------------------------------ */

enum { DISK_RELOAD = 1, DISK_SAVE, DISK_IGNORE };

static void
disk_bar_hide(OwlDoc *d)
{
    if (d->infobar) {
        gtk_widget_destroy(d->infobar);
        d->infobar = NULL;
    }
    d->info_kind = OWL_DISK_SAME;
}

static void
on_disk_bar(GtkInfoBar *bar, int resp, OwlDoc *d)
{
    OwlWindow *w = d->win;

    switch_to(w, d);
    if (resp == DISK_RELOAD) {
        owl_window_reload(w, d);     /* si había cambios, pregunta */
    } else if (resp == DISK_SAVE) {
        if (owl_window_save(w, d))
            disk_bar_hide(d);
    } else {
        /* que no vuelva a preguntar por este mismo cambio */
        if (d->info_kind == OWL_DISK_GONE)
            d->disk_known = FALSE;
        else
            doc_remember_disk(d);
        disk_bar_hide(d);
    }
    if (d->sci && owl_window_current(w) == d)
        gtk_widget_grab_focus(d->sci);
}

static void
disk_bar_show(OwlDoc *d, int kind)
{
    GtkWidget *bar, *label, *area;
    char      *m, *name;

    if (d->infobar && d->info_kind == kind)
        return;
    disk_bar_hide(d);
    name = g_markup_escape_text(d->name ? d->name : "", -1);
    if (kind == OWL_DISK_GONE)
        m = g_strdup_printf(_("<b>«%s» is no longer on the disk.</b> It was deleted or moved by another program. Save it again so as not to lose it."), name);
    else if (d->modified)
        m = g_strdup_printf(_("<b>«%s» changed on the disk</b>, and it also has changes here that are not saved. Reloading discards them (Undo gets them back)."), name);
    else
        m = g_strdup_printf(_("<b>«%s» changed on the disk.</b> Another program modified it."), name);
    g_free(name);

    bar = gtk_info_bar_new();
    gtk_info_bar_set_message_type(GTK_INFO_BAR(bar), GTK_MESSAGE_WARNING);
    if (kind == OWL_DISK_GONE)
        gtk_info_bar_add_button(GTK_INFO_BAR(bar), _("Save _Again"), DISK_SAVE);
    else
        gtk_info_bar_add_button(GTK_INFO_BAR(bar), _("_Reload"), DISK_RELOAD);
    gtk_info_bar_add_button(GTK_INFO_BAR(bar), _("_Ignore"), DISK_IGNORE);
    /* los botones uno al lado del otro: el aviso ocupa una sola línea */
    gtk_orientable_set_orientation(GTK_ORIENTABLE(gtk_info_bar_get_action_area(GTK_INFO_BAR(bar))),
                                   GTK_ORIENTATION_HORIZONTAL);
    label = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(label), m);
    gtk_label_set_line_wrap(GTK_LABEL(label), TRUE);
    gtk_misc_set_alignment(GTK_MISC(label), 0.0, 0.5);
    g_free(m);
    area = gtk_info_bar_get_content_area(GTK_INFO_BAR(bar));
    gtk_box_pack_start(GTK_BOX(area),
                       gtk_image_new_from_stock(kind == OWL_DISK_GONE ? GTK_STOCK_DELETE : GTK_STOCK_REFRESH,
                                                GTK_ICON_SIZE_BUTTON), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(area), label, TRUE, TRUE, 0);
    g_signal_connect(bar, "response", G_CALLBACK(on_disk_bar), d);
    gtk_box_pack_start(GTK_BOX(d->page), bar, FALSE, FALSE, 0);
    gtk_widget_show_all(bar);
    d->infobar = bar;
    d->info_kind = kind;

    if (kind == OWL_DISK_GONE && !d->meta_changed) {
        /* lo que hay en el editor ya no está en ningún lado: queda con cambios */
        d->meta_changed = TRUE;
        d->modified = TRUE;
        owl_window_doc_changed(d->win, d);
    }
}

/* después de recargar o guardar: si ya coincide con el disco, el aviso se va */
static void
disk_bar_update(OwlDoc *d)
{
    if (d->infobar && doc_disk_state(d) == OWL_DISK_SAME && d->disk_known)
        disk_bar_hide(d);
}

void
owl_window_check_disk(OwlWindow *w)
{
    GList *docs = owl_window_docs(w), *l;
    for (l = docs; l; l = l->next) {
        OwlDoc *d = l->data;
        int     st = doc_disk_state(d);
        if (st != OWL_DISK_SAME)
            disk_bar_show(d, st);
        else
            disk_bar_update(d);
    }
    g_list_free(docs);
}

static gboolean
check_disk_idle(gpointer data)
{
    OwlWindow *w = data;
    w->disk_check_id = 0;
    owl_window_check_disk(w);
    return FALSE;
}

/* al volver a la ventana (por ejemplo, desde otro programa que cambió el
 * archivo) se mira si algo cambió */
static gboolean
on_focus_in(GtkWidget *win, GdkEventFocus *ev, OwlWindow *w)
{
    if (!w->disk_check_id)
        w->disk_check_id = g_idle_add(check_disk_idle, w);
    return FALSE;
}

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
            { "IndentGuides", &prefs.indent_guides }, { "Overview", &prefs.overview },
            { "Folding", &prefs.folding },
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
    build_doc_menus(w);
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
    /* arriba el texto (con la barra de buscar), abajo la terminal (F4) */
    {
        GtkWidget *top = gtk_vbox_new(FALSE, 0);
        gtk_box_pack_start(GTK_BOX(top), w->paned, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(top), search_bar_new(w), FALSE, FALSE, 0);
        w->vpaned = gtk_vpaned_new();
        w->term_box = gtk_vbox_new(FALSE, 0);
        gtk_paned_pack1(GTK_PANED(w->vpaned), top, TRUE, FALSE);
        gtk_paned_pack2(GTK_PANED(w->vpaned), w->term_box, FALSE, FALSE);
        gtk_box_pack_start(GTK_BOX(vbox), w->vpaned, TRUE, TRUE, 0);
    }

    w->statusbar = gtk_statusbar_new();
    w->mod_label = gtk_label_new(NULL);
    gtk_label_set_width_chars(GTK_LABEL(w->mod_label), 11);
    gtk_box_pack_end(GTK_BOX(w->statusbar), w->mod_label, FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(vbox), w->statusbar, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(w->win), vbox);

    g_signal_connect(w->win, "key-press-event", G_CALLBACK(on_key_press), w);
    g_signal_connect(w->win, "delete-event", G_CALLBACK(on_delete), w);
    g_signal_connect(w->win, "window-state-event", G_CALLBACK(on_window_state), w);
    g_signal_connect(w->win, "focus-in-event", G_CALLBACK(on_focus_in), w);

    gtk_widget_show_all(vbox);
    gtk_widget_hide(w->term_box);   /* hasta F4 */
    w->side_tabs = prefs.side_tabs;
    apply_side_tabs(w);
    return w;
}
