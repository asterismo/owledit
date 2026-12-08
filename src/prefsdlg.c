/* prefsdlg.c - OwlEdit: el diálogo de preferencias (Ctrl+Alt+P)
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 *
 * Este programa es software libre: podés redistribuirlo y/o modificarlo
 * bajo los términos de la Licencia Pública General GNU publicada por la
 * Free Software Foundation, versión 3 o (a tu elección) cualquier
 * versión posterior. Se distribuye SIN NINGUNA GARANTÍA. Ver COPYING.
 *
 * Como en GNOME 2: cada cambio se ve en el momento y se guarda solo; no
 * hay «Aceptar», solo «Cerrar». Lo de Ver (números de línea, ajuste…)
 * sigue en el menú Ver, con sus atajos. */
#include "owledit.h"

typedef struct {
    OwlWindow *w;
    GtkWidget *edge_check, *edge_spin, *ind_combo, *ind_spin, *fold_check;
} Dlg;

static void
changed_visual(Dlg *g)
{
    owl_window_apply_prefs(g->w);
}

static void
on_font(GtkFontButton *b, Dlg *g)
{
    g_free(prefs.font);
    prefs.font = g_strdup(gtk_font_button_get_font_name(b));
    changed_visual(g);
}

static void
on_term_font(GtkFontButton *b, Dlg *g)
{
    g_free(prefs.terminal_font);
    prefs.terminal_font = g_strdup(gtk_font_button_get_font_name(b));
    term_apply_font(g->w);
    prefs_save();
}

static void
on_spacing(GtkSpinButton *s, Dlg *g)
{
    prefs.line_spacing = gtk_spin_button_get_value_as_int(s);
    changed_visual(g);
}

static void
on_dark(GtkToggleButton *b, Dlg *g)
{
    gboolean dark = gtk_toggle_button_get_active(b);
    if (dark == prefs.dark)
        return;
    prefs.dark = dark;
    changed_visual(g);
}

static void
on_edge(GtkWidget *wid, Dlg *g)
{
    gboolean on = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(g->edge_check));
    gtk_widget_set_sensitive(g->edge_spin, on);
    prefs.edge_column = on ? gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(g->edge_spin)) : 0;
    changed_visual(g);
}

static void
on_indent(GtkWidget *wid, Dlg *g)
{
    prefs.indent_tabs  = gtk_combo_box_get_active(GTK_COMBO_BOX(g->ind_combo)) == 0;
    prefs.indent_width = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(g->ind_spin));
    gtk_widget_set_sensitive(g->ind_spin, !prefs.indent_tabs);
    prefs_save();      /* vale para lo nuevo: los documentos abiertos siguen como están */
}

static void
on_tab_width(GtkSpinButton *s, Dlg *g)
{
    prefs.tab_width = gtk_spin_button_get_value_as_int(s);
    changed_visual(g);
}

static void
on_fold(GtkToggleButton *b, Dlg *g)
{
    /* la casilla de Ver → Plegado de código hace el resto */
    GtkAction *a = gtk_action_group_get_action(g->w->actions, "Folding");
    gtk_toggle_action_set_active(GTK_TOGGLE_ACTION(a), gtk_toggle_button_get_active(b));
}

static void
on_bool(GtkToggleButton *b, gboolean *field)
{
    *field = gtk_toggle_button_get_active(b);
    prefs_save();
}

static void
on_backup(GtkSpinButton *s, Dlg *g)
{
    prefs.backup_delay = gtk_spin_button_get_value_as_int(s);
    prefs_save();
}

static void
on_clear_recent(GtkButton *b, Dlg *g)
{
    recent_clear();
    owl_window_recent_changed(g->w);
    gtk_widget_set_sensitive(GTK_WIDGET(b), FALSE);
}

/* ---- armado ------------------------------------------------------------ */

static GtkWidget *
page_new(GtkWidget *nb, const char *title)
{
    GtkWidget *v = gtk_vbox_new(FALSE, 10);
    gtk_container_set_border_width(GTK_CONTAINER(v), 12);
    gtk_notebook_append_page(GTK_NOTEBOOK(nb), v, gtk_label_new_with_mnemonic(title));
    return v;
}

/* «Título» en negrita y, debajo y corrido, lo que va adentro (GNOME 2) */
static GtkWidget *
section(GtkWidget *page, const char *title)
{
    GtkWidget *box = gtk_vbox_new(FALSE, 6), *l = gtk_label_new(NULL), *al, *in;
    char      *m = g_markup_printf_escaped("<b>%s</b>", title);
    gtk_label_set_markup(GTK_LABEL(l), m);
    g_free(m);
    gtk_misc_set_alignment(GTK_MISC(l), 0.0, 0.5);
    gtk_box_pack_start(GTK_BOX(box), l, FALSE, FALSE, 0);
    al = gtk_alignment_new(0, 0, 1, 1);
    gtk_alignment_set_padding(GTK_ALIGNMENT(al), 0, 0, 12, 0);
    in = gtk_vbox_new(FALSE, 6);
    gtk_container_add(GTK_CONTAINER(al), in);
    gtk_box_pack_start(GTK_BOX(box), al, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page), box, FALSE, FALSE, 0);
    return in;
}

/* una fila: «_Etiqueta:» y el control */
static GtkWidget *
row(GtkWidget *parent, const char *label, GtkWidget *ctl, const char *after)
{
    GtkWidget *h = gtk_hbox_new(FALSE, 6);
    if (label) {
        GtkWidget *l = gtk_label_new_with_mnemonic(label);
        gtk_label_set_mnemonic_widget(GTK_LABEL(l), ctl);
        gtk_box_pack_start(GTK_BOX(h), l, FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(h), ctl, FALSE, FALSE, 0);
    if (after)
        gtk_box_pack_start(GTK_BOX(h), gtk_label_new(after), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(parent), h, FALSE, FALSE, 0);
    return h;
}

static GtkWidget *
hint(GtkWidget *parent, const char *text)
{
    GtkWidget *l = gtk_label_new(NULL);
    char      *m = g_markup_printf_escaped("<small><span foreground='#6a6a6a'>%s</span></small>", text);
    gtk_label_set_markup(GTK_LABEL(l), m);
    g_free(m);
    gtk_label_set_line_wrap(GTK_LABEL(l), TRUE);
    gtk_misc_set_alignment(GTK_MISC(l), 0.0, 0.5);
    gtk_widget_set_size_request(l, 420, -1);
    gtk_box_pack_start(GTK_BOX(parent), l, FALSE, FALSE, 0);
    return l;
}

static GtkWidget *
spin(int min, int max, int value)
{
    GtkWidget *s = gtk_spin_button_new_with_range(min, max, 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(s), value);
    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(s), TRUE);
    return s;
}

static GtkWidget *
check(GtkWidget *parent, const char *label, gboolean on)
{
    GtkWidget *c = gtk_check_button_new_with_mnemonic(label);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(c), on);
    gtk_box_pack_start(GTK_BOX(parent), c, FALSE, FALSE, 0);
    return c;
}

static void
on_response(GtkDialog *dlg, int resp, Dlg *g)
{
    g->w->prefs_dialog = NULL;
    gtk_widget_destroy(GTK_WIDGET(dlg));
    g_free(g);
}

void
prefs_dialog(OwlWindow *w)
{
    GtkWidget *dlg, *nb, *page, *sec, *wid, *light, *dark;
    Dlg       *g;
    int        n;
    char     **p;

    if (w->prefs_dialog) {
        gtk_window_present(GTK_WINDOW(w->prefs_dialog));
        return;
    }
    g = g_new0(Dlg, 1);
    g->w = w;
    dlg = gtk_dialog_new_with_buttons(_("Preferences"), GTK_WINDOW(w->win),
                                      GTK_DIALOG_DESTROY_WITH_PARENT,
                                      GTK_STOCK_CLOSE, GTK_RESPONSE_CLOSE, NULL);
    gtk_window_set_role(GTK_WINDOW(dlg), "owledit-prefs");
    gtk_container_set_border_width(GTK_CONTAINER(dlg), 6);
    w->prefs_dialog = dlg;
    nb = gtk_notebook_new();
    gtk_container_set_border_width(GTK_CONTAINER(nb), 6);

    /* ---- Editor ---- */
    page = page_new(nb, _("_Editor"));
    sec = section(page, _("Text"));
    wid = gtk_font_button_new_with_font(prefs.font);
    gtk_font_button_set_title(GTK_FONT_BUTTON(wid), _("Font of the Text"));
    g_signal_connect(wid, "font-set", G_CALLBACK(on_font), g);
    row(sec, _("Fo_nt:"), wid, NULL);
    wid = spin(0, 20, prefs.line_spacing);
    g_signal_connect(wid, "value-changed", G_CALLBACK(on_spacing), g);
    row(sec, _("Extra _space between lines:"), wid, _("pixels"));
    light = gtk_radio_button_new_with_mnemonic(NULL, _("_Light"));
    dark  = gtk_radio_button_new_with_mnemonic_from_widget(GTK_RADIO_BUTTON(light), _("_Dark"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(prefs.dark ? dark : light), TRUE);
    g_signal_connect(dark, "toggled", G_CALLBACK(on_dark), g);
    {
        GtkWidget *h = row(sec, NULL, light, NULL), *l = gtk_label_new(_("Colors:"));
        gtk_box_pack_start(GTK_BOX(h), dark, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(h), l, FALSE, FALSE, 0);
        gtk_box_reorder_child(GTK_BOX(h), l, 0);
    }
    g->edge_check = gtk_check_button_new_with_mnemonic(_("Long line _guide at column"));
    g->edge_spin  = spin(20, 300, prefs.edge_column > 0 ? prefs.edge_column : 80);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(g->edge_check), prefs.edge_column > 0);
    gtk_widget_set_sensitive(g->edge_spin, prefs.edge_column > 0);
    g_signal_connect(g->edge_check, "toggled", G_CALLBACK(on_edge), g);
    g_signal_connect(g->edge_spin, "value-changed", G_CALLBACK(on_edge), g);
    row(sec, NULL, g->edge_check, NULL);
    gtk_box_pack_start(GTK_BOX(gtk_widget_get_parent(g->edge_check)), g->edge_spin, FALSE, FALSE, 0);
    g->fold_check = check(sec, _("Code f_olding"), prefs.folding);
    g_signal_connect(g->fold_check, "toggled", G_CALLBACK(on_fold), g);

    sec = section(page, _("Indentation"));
    g->ind_combo = gtk_combo_box_new_text();
    gtk_combo_box_append_text(GTK_COMBO_BOX(g->ind_combo), _("tabs"));
    gtk_combo_box_append_text(GTK_COMBO_BOX(g->ind_combo), _("spaces"));
    gtk_combo_box_set_active(GTK_COMBO_BOX(g->ind_combo), prefs.indent_tabs ? 0 : 1);
    g->ind_spin = spin(1, 16, prefs.indent_width);
    gtk_widget_set_sensitive(g->ind_spin, !prefs.indent_tabs);
    g_signal_connect(g->ind_combo, "changed", G_CALLBACK(on_indent), g);
    g_signal_connect(g->ind_spin, "value-changed", G_CALLBACK(on_indent), g);
    {
        GtkWidget *h = row(sec, _("_Indent with"), g->ind_combo, NULL);
        GtkWidget *l = gtk_label_new_with_mnemonic(_("_width"));
        gtk_label_set_mnemonic_widget(GTK_LABEL(l), g->ind_spin);
        gtk_box_pack_start(GTK_BOX(h), l, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(h), g->ind_spin, FALSE, FALSE, 0);
    }
    wid = spin(1, 16, prefs.tab_width);
    g_signal_connect(wid, "value-changed", G_CALLBACK(on_tab_width), g);
    row(sec, _("A t_ab is as wide as"), wid, _("spaces"));
    hint(sec, _("The indentation is used in new documents and in files that have no "
                "indented lines yet; otherwise OwlEdit uses what the file uses. "
                "Documents → Indentation changes it for one document."));

    /* ---- Archivos ---- */
    page = page_new(nb, _("_Files"));
    sec = section(page, _("Starting"));
    wid = check(sec, _("_Open the documents of the last time"), prefs.restore_session);
    g_signal_connect(wid, "toggled", G_CALLBACK(on_bool), &prefs.restore_session);
    hint(sec, _("Each file opens with the cursor and the markers where they were left. "
                "Large files are not opened again on their own: they stay in File → Recent Files."));
    sec = section(page, _("When Saving"));
    wid = check(sec, _("Remove spaces and tabs at the end of _lines"), prefs.strip_trailing);
    g_signal_connect(wid, "toggled", G_CALLBACK(on_bool), &prefs.strip_trailing);
    wid = check(sec, _("End the file with a _new line"), prefs.final_newline);
    g_signal_connect(wid, "toggled", G_CALLBACK(on_bool), &prefs.final_newline);
    sec = section(page, _("Backup Copies"));
    wid = spin(0, 600, prefs.backup_delay);
    g_signal_connect(wid, "value-changed", G_CALLBACK(on_backup), g);
    row(sec, _("_Copy the changes"), wid, _("seconds after you stop typing"));
    hint(sec, _("In ~/.cache/owledit; after a crash or a power cut OwlEdit offers to recover "
                "them. 0 turns the copies off."));
    sec = section(page, _("Recent Files"));
    wid = gtk_button_new_with_mnemonic(_("Clea_r the list of recent files"));
    p = recent_list(&n);
    g_strfreev(p);
    gtk_widget_set_sensitive(wid, n > 0);
    g_signal_connect(wid, "clicked", G_CALLBACK(on_clear_recent), g);
    row(sec, NULL, wid, NULL);

    /* ---- Terminal ---- */
    page = page_new(nb, _("_Terminal"));
    sec = section(page, _("Terminal (F4)"));
    wid = gtk_font_button_new_with_font(prefs.terminal_font);
    gtk_font_button_set_title(GTK_FONT_BUTTON(wid), _("Font of the Terminal"));
    g_signal_connect(wid, "font-set", G_CALLBACK(on_term_font), g);
    row(sec, _("F_ont:"), wid, NULL);
    if (g_str_equal(term_kind(), "vte"))
        hint(sec, _("A real terminal inside the window (vte2). It starts in the folder of the "
                    "document and goes to the folder of each document you switch to, when it "
                    "is not running a program. Ctrl+Shift+C and Ctrl+Shift+V copy and paste."));
    else
        hint(sec, _("An xterm inside the window (OwlEdit was built without vte2). It starts in "
                    "the folder of the document. A new font is used the next time the terminal "
                    "opens."));

    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dlg))), nb, TRUE, TRUE, 0);
    g_signal_connect(dlg, "response", G_CALLBACK(on_response), g);
    gtk_widget_show_all(dlg);
}
