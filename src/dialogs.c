/* dialogs.c - OwlEdit: acerca de, atajos (F1), abrir, guardar como y
 * preguntas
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

extern const char *owl_action_order[];

/* ---------- acerca de ---------- */

void
dialog_about(OwlWindow *w)
{
    /* toda la información en el recuadro principal, igual en todos los
     * programas: sin botones de créditos ni de licencia */
    char *info = g_strdup_printf("%s\n%s", "Copyright © 2026 Santiago Roland Alvarez (@asterismo)",
                                 _("License: GNU GPL version 3 or later"));
    char *comments = g_strdup_printf("%s\n%s", _("The owl never loses a letter.\n"
                                                 "A simple text editor in GTK2."),
                                     _("Editing component: Scintilla 5.6.9 and Lexilla 5.5.5, by Neil Hodgson."));
    /* el logo grande (el animal con su objeto), no el ícono de la ventana */
    GdkPixbuf *logo = gtk_icon_theme_load_icon(gtk_icon_theme_get_default(), "owledit-logo",
                                               128, 0, NULL);
    gtk_show_about_dialog(GTK_WINDOW(w->win),
        "program-name", OWL_NAME,
        "version", OWL_VERSION,
        "logo", logo,
        "comments", comments,
        "copyright", info,
        "website", "https://github.com/asterismo",
        "website-label", "github.com/asterismo",
        NULL);
    if (logo)
        g_object_unref(logo);
    g_free(comments);
    g_free(info);
}

/* ---------- atajos (F1) ---------- */

static void
add_row(GtkListStore *ls, const char *label, const char *keys)
{
    GtkTreeIter it;
    GString    *lab = g_string_new(NULL);
    const char *p;

    for (p = label; *p; p++)           /* sin los «_» de los menús */
        if (*p != '_')
            g_string_append_c(lab, *p);
    /* sin los «…» del final */
    if (g_str_has_suffix(lab->str, "…"))
        g_string_truncate(lab, lab->len - strlen("…"));
    gtk_list_store_append(ls, &it);
    gtk_list_store_set(ls, &it, 0, lab->str, 1, keys, -1);
    g_string_free(lab, TRUE);
}

void
dialog_shortcuts(OwlWindow *w)
{
    /* lo que no está en los menús: Scintilla, el mouse y las pestañas */
    static const char *extra[][2] = {
        { N_("Select several columns (a rectangle)"), N_("Ctrl+drag, or Alt+Shift+arrows") },
        { N_("Type in every line of the rectangle at once"), N_("type with a rectangle selected") },
        { N_("Delete the line"), N_("Ctrl+Shift+L") },
        { N_("Swap the line with the one above"), "Ctrl+T" },
        { N_("Delete the previous / next word"), N_("Ctrl+Backspace / Ctrl+Delete") },
        { N_("Overwrite mode"), N_("Insert") },
        { N_("Back to a single cursor"), "Esc" },
        { N_("Paste a copied line on every cursor"), N_("Ctrl+V with several cursors or a rectangle") },
        { N_("Indent or unindent the selected lines"), N_("Tab / Shift+Tab") },
        { N_("Redo"), N_("Ctrl+Shift+Z") },
        { N_("Zoom"), N_("Ctrl+wheel") },
        { N_("Set or remove a marker"), N_("Click in the margin, right of the line numbers") },
        { N_("Select whole lines"), N_("Drag over the line numbers") },
        { N_("In the find box: next / previous match"), N_("Enter / Shift+Enter") },
        { N_("In the replace box: replace / replace all"), N_("Enter / Ctrl+Enter") },
        { N_("Close the find bar, or turn off the highlighting"), "Esc" },
        { N_("Find options: case, word, regular expression, all documents, selection"), N_("Alt + the underlined letter") },
        { N_("Go to a place in the file"), N_("Click on the strip beside the scroll bar") },
        { N_("Go to document 1…9"), "Alt+1…9" },
        { N_("Next / previous document"), N_("Ctrl+Tab / Ctrl+Shift+Tab") },
        { N_("Close a document"), N_("Middle click on its tab") },
        { N_("Close the document (in the side panel)"), N_("Delete") },
        { N_("Context menu"), N_("Right click, Menu key or Shift+F10") },
        { N_("Open files"), N_("Drop them on the text") },
        { N_("The file changed on the disk: reload / ignore"), N_("Alt+R / Alt+I (in the notice above the text)") },
        { N_("The file was deleted from the disk: save it again"), N_("Alt+A (in the notice above the text)") },
        { N_("Recover documents: check or uncheck one"), N_("Space") },
        { N_("In the terminal: copy / paste"), N_("Ctrl+Shift+C / Ctrl+Shift+V") },
        { N_("Fold or unfold a block"), N_("Click the [-] or [+] box in the margin") },
        { N_("Open a recent file"), N_("File → Recent Files, then its number") },
    };
    GtkWidget       *d, *sw, *tv;
    GtkListStore    *ls = gtk_list_store_new(2, G_TYPE_STRING, G_TYPE_STRING);
    GtkCellRenderer *r;
    int              i;

    for (i = 0; owl_action_order[i]; i++) {
        GtkAction  *a = gtk_action_group_get_action(w->actions, owl_action_order[i]);
        GtkAccelKey key;
        char       *label, *keys;

        if (!a)
            continue;
        g_object_get(a, "label", &label, NULL);
        if (gtk_accel_map_lookup_entry(gtk_action_get_accel_path(a), &key) && key.accel_key)
            keys = gtk_accelerator_get_label(key.accel_key, key.accel_mods);
        else
            keys = g_strdup("");
        add_row(ls, label, keys);
        g_free(label);
        g_free(keys);
    }
    for (i = 0; i < (int)G_N_ELEMENTS(extra); i++)
        add_row(ls, _(extra[i][0]), _(extra[i][1]));

    d = gtk_dialog_new_with_buttons(_("Keyboard shortcuts — OwlEdit"), GTK_WINDOW(w->win),
                                    GTK_DIALOG_DESTROY_WITH_PARENT,
                                    GTK_STOCK_CLOSE, GTK_RESPONSE_CLOSE, NULL);
    tv = gtk_tree_view_new_with_model(GTK_TREE_MODEL(ls));
    g_object_unref(ls);
    gtk_tree_view_set_rules_hint(GTK_TREE_VIEW(tv), TRUE);
    gtk_tree_view_set_search_column(GTK_TREE_VIEW(tv), 0);
    r = gtk_cell_renderer_text_new();
    gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(tv), -1, _("Action"), r, "text", 0, NULL);
    r = gtk_cell_renderer_text_new();
    g_object_set(r, "weight", PANGO_WEIGHT_BOLD, NULL);
    gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(tv), -1, _("Shortcut"), r, "text", 1, NULL);
    sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sw), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sw), tv);
    gtk_container_set_border_width(GTK_CONTAINER(sw), 8);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(d))), sw, TRUE, TRUE, 0);
    gtk_window_set_default_size(GTK_WINDOW(d), 600, 560);
    gtk_widget_show_all(d);
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
}

/* ---------- abrir y guardar como ---------- */

static const char *
start_dir(OwlWindow *w)
{
    OwlDoc *d = owl_window_current(w);
    static char *dir;

    g_free(dir);
    dir = NULL;
    if (d && d->path) {
        dir = g_path_get_dirname(d->path);
        return dir;
    }
    if (w->last_dir)
        return w->last_dir;
    dir = g_get_current_dir();
    return dir;
}

static void
add_filters(GtkWidget *fc)
{
    GtkFileFilter *f = gtk_file_filter_new();
    gtk_file_filter_set_name(f, _("All files"));
    gtk_file_filter_add_pattern(f, "*");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(fc), f);
    f = gtk_file_filter_new();
    gtk_file_filter_set_name(f, _("Text files"));
    gtk_file_filter_add_mime_type(f, "text/*");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(fc), f);
}

GSList *
dialog_open_files(OwlWindow *w)
{
    GtkWidget *fc = gtk_file_chooser_dialog_new(_("Open Files"), GTK_WINDOW(w->win),
                        GTK_FILE_CHOOSER_ACTION_OPEN,
                        GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
                        GTK_STOCK_OPEN, GTK_RESPONSE_ACCEPT, NULL);
    GSList    *files = NULL;

    gtk_file_chooser_set_select_multiple(GTK_FILE_CHOOSER(fc), TRUE);
    gtk_file_chooser_set_local_only(GTK_FILE_CHOOSER(fc), TRUE);
    gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(fc), start_dir(w));
    add_filters(fc);
    if (gtk_dialog_run(GTK_DIALOG(fc)) == GTK_RESPONSE_ACCEPT)
        files = gtk_file_chooser_get_filenames(GTK_FILE_CHOOSER(fc));
    gtk_widget_destroy(fc);
    return files;
}

char *
dialog_save_as(OwlWindow *w, OwlDoc *d)
{
    GtkWidget *fc = gtk_file_chooser_dialog_new(_("Save As"), GTK_WINDOW(w->win),
                        GTK_FILE_CHOOSER_ACTION_SAVE,
                        GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
                        GTK_STOCK_SAVE, GTK_RESPONSE_ACCEPT, NULL);
    char      *path = NULL;

    gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(fc), TRUE);
    gtk_file_chooser_set_local_only(GTK_FILE_CHOOSER(fc), TRUE);
    if (d->path) {
        gtk_file_chooser_set_filename(GTK_FILE_CHOOSER(fc), d->path);
    } else {
        gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(fc), start_dir(w));
        gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(fc), d->name ? d->name : _("untitled"));
    }
    if (gtk_dialog_run(GTK_DIALOG(fc)) == GTK_RESPONSE_ACCEPT)
        path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(fc));
    gtk_widget_destroy(fc);
    return path;
}

/* ---------- ir a la línea ---------- */

gboolean
dialog_goto_line(OwlWindow *w, OwlDoc *d)
{
    sptr_t     lines = SSM(d, SCI_GETLINECOUNT, 0, 0);
    sptr_t     cur   = SSM(d, SCI_LINEFROMPOSITION, SSM(d, SCI_GETCURRENTPOS, 0, 0), 0);
    GtkWidget *dlg, *box, *spin, *lab;
    char      *txt;
    gboolean   ok;

    dlg = gtk_dialog_new_with_buttons(_("Go to Line"), GTK_WINDOW(w->win),
                                      GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                      GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
                                      GTK_STOCK_JUMP_TO, GTK_RESPONSE_OK, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(dlg), GTK_RESPONSE_OK);
    box  = gtk_hbox_new(FALSE, 8);
    txt  = g_strdup_printf(_("_Line (1 to %ld):"), (long)lines);
    lab  = gtk_label_new_with_mnemonic(txt);
    spin = gtk_spin_button_new_with_range(1, (gdouble)lines, 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin), (gdouble)cur + 1);
    gtk_entry_set_activates_default(GTK_ENTRY(spin), TRUE);
    gtk_label_set_mnemonic_widget(GTK_LABEL(lab), spin);
    gtk_box_pack_start(GTK_BOX(box), lab, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), spin, TRUE, TRUE, 0);
    gtk_container_set_border_width(GTK_CONTAINER(box), 10);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dlg))), box, FALSE, FALSE, 0);
    gtk_widget_show_all(dlg);
    gtk_editable_select_region(GTK_EDITABLE(spin), 0, -1);
    ok = gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_OK;
    if (ok) {
        sptr_t line;
        gtk_spin_button_update(GTK_SPIN_BUTTON(spin));
        line = (sptr_t)gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(spin)) - 1;
        SSM(d, SCI_ENSUREVISIBLEENFORCEPOLICY, line, 0);
        SSM(d, SCI_GOTOLINE, line, 0);
        /* que la línea quede en el medio de la pantalla, no pegada al borde */
        SSM(d, SCI_SETFIRSTVISIBLELINE,
            MAX(0, SSM(d, SCI_VISIBLEFROMDOCLINE, line, 0) - SSM(d, SCI_LINESONSCREEN, 0, 0) / 2), 0);
    }
    g_free(txt);
    gtk_widget_destroy(dlg);
    gtk_widget_grab_focus(d->sci);
    return ok;
}

/* ---------- fuente ---------- */

gboolean
dialog_font(OwlWindow *w)
{
    GtkWidget *d = gtk_font_selection_dialog_new(_("Font of the Text"));
    gboolean   ok;

    gtk_window_set_transient_for(GTK_WINDOW(d), GTK_WINDOW(w->win));
    gtk_font_selection_dialog_set_font_name(GTK_FONT_SELECTION_DIALOG(d), prefs.font);
    gtk_font_selection_dialog_set_preview_text(GTK_FONT_SELECTION_DIALOG(d),
        _("The owl never loses a letter. 0123456789 (){}[] il1 O0"));
    ok = gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_OK;
    if (ok) {
        char *f = gtk_font_selection_dialog_get_font_name(GTK_FONT_SELECTION_DIALOG(d));
        if (f && *f) {
            g_free(prefs.font);
            prefs.font = f;
        } else {
            g_free(f);
            ok = FALSE;
        }
    }
    gtk_widget_destroy(d);
    return ok;
}

/* ---------- preguntas ---------- */

int
dialog_ask_save(OwlWindow *w, OwlDoc *d)
{
    GtkWidget *m = gtk_message_dialog_new(GTK_WINDOW(w->win), GTK_DIALOG_MODAL,
                       GTK_MESSAGE_WARNING, GTK_BUTTONS_NONE,
                       _("Save the changes to «%s» before closing?"),
                       d->name ? d->name : _("untitled"));
    int r;

    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(m),
        _("If you don't save, the changes will be lost."));
    gtk_dialog_add_buttons(GTK_DIALOG(m),
                           _("Close _without Saving"), GTK_RESPONSE_NO,
                           GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
                           GTK_STOCK_SAVE, GTK_RESPONSE_YES, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(m), GTK_RESPONSE_YES);
    gtk_window_set_title(GTK_WINDOW(m), OWL_NAME);
    r = gtk_dialog_run(GTK_DIALOG(m));
    gtk_widget_destroy(m);
    return r;
}

void
dialog_error(OwlWindow *w, const char *primary, const char *secondary)
{
    GtkWidget *m = gtk_message_dialog_new(GTK_WINDOW(w->win), GTK_DIALOG_MODAL,
                       GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE, "%s", primary);
    if (secondary)
        gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(m), "%s", secondary);
    gtk_window_set_title(GTK_WINDOW(m), OWL_NAME);
    gtk_dialog_run(GTK_DIALOG(m));
    gtk_widget_destroy(m);
}

gboolean
dialog_confirm(OwlWindow *w, const char *primary, const char *secondary,
               const char *ok_label, const char *ok_stock)
{
    GtkWidget *m = gtk_message_dialog_new(GTK_WINDOW(w->win), GTK_DIALOG_MODAL,
                       GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE, "%s", primary);
    GtkWidget *ok;
    int        r;

    if (secondary)
        gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(m), "%s", secondary);
    gtk_dialog_add_button(GTK_DIALOG(m), GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL);
    ok = gtk_dialog_add_button(GTK_DIALOG(m), ok_label, GTK_RESPONSE_OK);
    if (ok_stock)
        gtk_button_set_image(GTK_BUTTON(ok), gtk_image_new_from_stock(ok_stock, GTK_ICON_SIZE_BUTTON));
    gtk_dialog_set_default_response(GTK_DIALOG(m), GTK_RESPONSE_OK);
    gtk_window_set_title(GTK_WINDOW(m), OWL_NAME);
    r = gtk_dialog_run(GTK_DIALOG(m));
    gtk_widget_destroy(m);
    return r == GTK_RESPONSE_OK;
}
