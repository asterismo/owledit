/* search.c - OwlEdit: buscar y reemplazar
 *
 * Una barra abajo, encima de la barra de estado (Ctrl+F para buscar,
 * Ctrl+H con la fila de reemplazo). Todo pasa por GRegex de GLib: el texto
 * común se escapa, «palabra entera» es \b…\b y las mayúsculas son una
 * opción del patrón, así hay un solo motor y la sintaxis de las
 * expresiones regulares es la de siempre (PCRE).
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

/* resaltado de todas las coincidencias: indicador 8 de Scintilla */
#define IND_FIND   8
/* el rango de «en la selección»: indicador 9 (se mueve con el texto) */
#define IND_SCOPE  9
#define MAX_MARKS  20000           /* más que esto no se resalta (archivos enormes) */

struct _OwlSearch {
    OwlWindow *w;
    GtkWidget *bar;
    GtkWidget *find_entry, *repl_entry;
    GtkWidget *repl_label, *repl_btn, *repl_all_btn;
    GtkWidget *case_cb, *word_cb, *regex_cb, *insel_cb, *alldocs_cb;
    GtkWidget *count_label;
    guint      refresh_id;
    gboolean   marks_on;           /* hay coincidencias resaltadas */
    int        scope_guard;
};

typedef struct { sptr_t s, e; } Match;

/* ---------------------------------------------------------------------
 * el patrón
 * ------------------------------------------------------------------ */

static const char *
pattern_text(OwlSearch *s)
{
    return gtk_entry_get_text(GTK_ENTRY(s->find_entry));
}

static gboolean
is_regex(OwlSearch *s)
{
    return gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(s->regex_cb));
}

/* NULL si no hay nada que buscar o si la expresión regular está mal
 * (entonces err dice por qué) */
static GRegex *
build_regex(OwlSearch *s, GError **err)
{
    const char       *text = pattern_text(s);
    char             *pat, *full;
    GRegexCompileFlags flags = G_REGEX_MULTILINE;
    GRegex           *re;

    if (!*text)
        return NULL;
    pat = is_regex(s) ? g_strdup(text) : g_regex_escape_string(text, -1);
    if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(s->word_cb)))
        full = g_strdup_printf("\\b(?:%s)\\b", pat);
    else
        full = g_strdup(pat);
    if (!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(s->case_cb)))
        flags |= G_REGEX_CASELESS;
    re = g_regex_new(full, flags, 0, err);
    g_free(pat);
    g_free(full);
    return re;
}

/* el texto del documento, de una pieza (Scintilla lo junta sin copiar) */
static const char *
doc_text(OwlDoc *d, sptr_t *len)
{
    *len = SSM(d, SCI_GETLENGTH, 0, 0);
    return (const char *)SSM(d, SCI_GETCHARACTERPOINTER, 0, 0);
}

/* ---- «en la selección»: el rango queda marcado con el indicador 9 ---- */

static void
clear_scope(OwlWindow *w)
{
    GList *docs = owl_window_docs(w), *l;
    for (l = docs; l; l = l->next) {
        OwlDoc *d = l->data;
        SSM(d, SCI_SETINDICATORCURRENT, IND_SCOPE, 0);
        SSM(d, SCI_INDICATORCLEARRANGE, 0, SSM(d, SCI_GETLENGTH, 0, 0));
    }
    g_list_free(docs);
}

static void
set_scope(OwlSearch *s, OwlDoc *d, sptr_t lo, sptr_t hi)
{
    clear_scope(s->w);
    SSM(d, SCI_SETINDICATORCURRENT, IND_SCOPE, 0);
    SSM(d, SCI_INDICATORFILLRANGE, lo, hi - lo);
}

/* el rango de «en la selección» en este documento, si la opción está */
static gboolean
get_scope(OwlSearch *s, OwlDoc *d, sptr_t *lo, sptr_t *hi)
{
    sptr_t len = SSM(d, SCI_GETLENGTH, 0, 0);

    if (!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(s->insel_cb)) || len == 0)
        return FALSE;
    *lo = SSM(d, SCI_INDICATORVALUEAT, IND_SCOPE, 0) ? 0 : SSM(d, SCI_INDICATOREND, IND_SCOPE, 0);
    if (*lo >= len && !SSM(d, SCI_INDICATORVALUEAT, IND_SCOPE, *lo))
        return FALSE;
    *hi = SSM(d, SCI_INDICATOREND, IND_SCOPE, *lo);
    if (*hi <= *lo)
        return FALSE;
    return TRUE;
}

/* Primera coincidencia que empieza en from o después (hasta hi). Las
 * coincidencias vacías («^», «$») en skip_empty_at no cuentan, para no
 * quedarse en el mismo lugar. */
static gboolean
find_forward(OwlDoc *d, GRegex *re, sptr_t from, sptr_t hi, sptr_t skip_empty_at, Match *m)
{
    sptr_t      len;
    const char *t = doc_text(d, &len);
    GMatchInfo *mi = NULL;
    gboolean    ok = FALSE;

    if (hi > len)
        hi = len;
    while (from <= hi) {
        int a, b;
        if (!g_regex_match_full(re, t, hi, from, 0, &mi, NULL)) {
            g_match_info_free(mi);
            break;
        }
        g_match_info_fetch_pos(mi, 0, &a, &b);
        g_match_info_free(mi);
        mi = NULL;
        if (a == b && a == skip_empty_at) {
            if (a >= hi)
                break;
            from = (sptr_t)(g_utf8_next_char(t + a) - t);
            continue;
        }
        m->s = a;
        m->e = b;
        ok = TRUE;
        break;
    }
    return ok;
}

static gboolean find_backward_range(OwlDoc *d, GRegex *re, sptr_t lo, sptr_t before, Match *m);

/* Última coincidencia que empieza antes de before (desde lo). En textos
 * grandes se mira por tramos de 2 MB hacia atrás, para no recorrer todo
 * el archivo desde el principio en cada Mayús+F3. */
static gboolean
find_backward(OwlDoc *d, GRegex *re, sptr_t lo, sptr_t before, Match *m)
{
    const sptr_t win = 2 * 1024 * 1024;
    while (before - lo > win) {
        sptr_t wlo = before - win;
        if (find_backward_range(d, re, wlo, before, m))
            return TRUE;
        before = wlo;
    }
    return find_backward_range(d, re, lo, before, m);
}

static gboolean
find_backward_range(OwlDoc *d, GRegex *re, sptr_t lo, sptr_t before, Match *m)
{
    Match    cur;
    sptr_t   from = lo, len;
    gboolean ok = FALSE;

    doc_text(d, &len);
    while (from <= len && find_forward(d, re, from, len, -1, &cur) && cur.s < before) {
        *m = cur;
        ok = TRUE;
        if (cur.e > cur.s)
            from = cur.e;
        else {
            const char *t = doc_text(d, &len);
            if (cur.s >= len)
                break;
            from = (sptr_t)(g_utf8_next_char(t + cur.s) - t);
        }
    }
    return ok;
}

/* ---------------------------------------------------------------------
 * mensajes: la entrada en rojo, «3 de 15»
 * ------------------------------------------------------------------ */

static void
entry_not_found(OwlSearch *s, gboolean bad)
{
    static const GdkColor red = { 0, 0xffff, 0x9999, 0x9999 };
    static const GdkColor black = { 0, 0, 0, 0 };
    if (bad) {
        gtk_widget_modify_base(s->find_entry, GTK_STATE_NORMAL, &red);
        gtk_widget_modify_text(s->find_entry, GTK_STATE_NORMAL, &black);
    } else {
        gtk_widget_modify_base(s->find_entry, GTK_STATE_NORMAL, NULL);
        gtk_widget_modify_text(s->find_entry, GTK_STATE_NORMAL, NULL);
    }
}

static void
set_count(OwlSearch *s, const char *msg)
{
    gtk_label_set_text(GTK_LABEL(s->count_label), msg ? msg : "");
}

/* ---------------------------------------------------------------------
 * resaltar todas las coincidencias del documento actual
 * ------------------------------------------------------------------ */

static void
clear_marks_doc(OwlDoc *d)
{
    SSM(d, SCI_SETINDICATORCURRENT, IND_FIND, 0);
    SSM(d, SCI_INDICATORCLEARRANGE, 0, SSM(d, SCI_GETLENGTH, 0, 0));
}

void
search_clear_marks(OwlWindow *w)
{
    GList *docs = owl_window_docs(w), *l;
    for (l = docs; l; l = l->next) {
        clear_marks_doc(l->data);
        overview_update(l->data);
    }
    g_list_free(docs);
    if (w->search) {
        w->search->marks_on = FALSE;
        set_count(w->search, NULL);
    }
}

/* resalta y cuenta; dice cuál es la elegida («3 de 15») */
static void
refresh_marks(OwlSearch *s)
{
    OwlDoc *d = owl_window_current(s->w);
    GError *err = NULL;
    GRegex *re;
    Match   m;
    sptr_t  from = 0, len, sel_s, sel_e, lo, hi;
    int     n = 0, cur = 0;
    char   *msg;

    if (!d)
        return;
    clear_marks_doc(d);
    re = build_regex(s, &err);
    if (!re) {
        entry_not_found(s, err != NULL);
        set_count(s, err ? _("Invalid regular expression") : NULL);
        if (err) {
            gtk_widget_set_tooltip_text(s->find_entry, err->message);
            g_error_free(err);
        }
        s->marks_on = FALSE;
        return;
    }
    gtk_widget_set_tooltip_text(s->find_entry, NULL);
    sel_s = SSM(d, SCI_GETSELECTIONSTART, 0, 0);
    sel_e = SSM(d, SCI_GETSELECTIONEND, 0, 0);
    doc_text(d, &len);
    if (get_scope(s, d, &lo, &hi)) {
        from = lo;
        len = hi;
    }
    if (d->large) {
        /* en los grandes, solo lo que está en pantalla (y un poco más) */
        sptr_t first = SSM(d, SCI_DOCLINEFROMVISIBLE, SSM(d, SCI_GETFIRSTVISIBLELINE, 0, 0), 0);
        sptr_t last  = first + SSM(d, SCI_LINESONSCREEN, 0, 0) + 50;
        from = MAX(from, SSM(d, SCI_POSITIONFROMLINE, MAX(0, first - 50), 0));
        len  = MIN(len, SSM(d, SCI_GETLINEENDPOSITION, MIN(last, SSM(d, SCI_GETLINECOUNT, 0, 0) - 1), 0));
    }
    SSM(d, SCI_SETINDICATORCURRENT, IND_FIND, 0);
    while (from <= len && find_forward(d, re, from, len, -1, &m)) {
        n++;
        if (n <= MAX_MARKS && m.e > m.s)
            SSM(d, SCI_INDICATORFILLRANGE, m.s, m.e - m.s);
        if (m.s == sel_s && m.e == sel_e)
            cur = n;
        if (m.e > m.s)
            from = m.e;
        else {
            const char *t = doc_text(d, &len);
            if (m.s >= len)
                break;
            from = (sptr_t)(g_utf8_next_char(t + m.s) - t);
        }
    }
    g_regex_unref(re);
    overview_update(d);
    s->marks_on = n > 0 || d->large;
    entry_not_found(s, n == 0 && !d->large);
    if (n == 0 && d->large)
        msg = g_strdup(_("None on screen"));
    else if (n == 0)
        msg = g_strdup(_("Not found"));
    else if (d->large)
        msg = g_strdup_printf(ngettext("%d on screen", "%d on screen", n), n);
    else if (cur > 0)
        msg = g_strdup_printf(_("%d of %d"), cur, n);
    else
        msg = g_strdup_printf(ngettext("%d match", "%d matches", n), n);
    set_count(s, msg);
    g_free(msg);
}

static gboolean
refresh_idle(gpointer data)
{
    OwlSearch *s = data;
    s->refresh_id = 0;
    if (gtk_widget_get_visible(s->bar) || s->marks_on)
        refresh_marks(s);
    return FALSE;
}

/* después de editar o de cambiar de documento (un poco después, para no
 * recorrer el texto en cada tecla) */
void
search_refresh_later(OwlWindow *w)
{
    OwlSearch *s = w->search;
    if (!s || !(gtk_widget_get_visible(s->bar) || s->marks_on) || !*pattern_text(s))
        return;
    if (s->refresh_id)
        g_source_remove(s->refresh_id);
    s->refresh_id = g_timeout_add(250, refresh_idle, s);
}

/* ---------------------------------------------------------------------
 * buscar
 * ------------------------------------------------------------------ */

static void
select_match(OwlDoc *d, const Match *m)
{
    sptr_t line = SSM(d, SCI_LINEFROMPOSITION, m->s, 0);
    SSM(d, SCI_ENSUREVISIBLEENFORCEPOLICY, line, 0);
    SSM(d, SCI_SETSEL, m->s, m->e);
    SSM(d, SCI_SCROLLRANGE, m->e, m->s);
}

/* Busca la siguiente (dir 1) o la anterior (dir -1). from_start: desde
 * el principio de la selección (al escribir, para que la coincidencia
 * crezca en el lugar). Da la vuelta al llegar al final, o sigue en el
 * documento siguiente con «en todos los documentos». */
static gboolean
find(OwlSearch *s, int dir, gboolean from_start)
{
    OwlWindow *w = s->w;
    OwlDoc    *d = owl_window_current(w), *start_doc;
    GError    *err = NULL;
    GRegex    *re = build_regex(s, &err);
    gboolean   alldocs = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(s->alldocs_cb));
    Match      m;
    sptr_t     len, sel_s, sel_e, lo, hi;
    gboolean   ok;

    if (!re || !d) {
        if (err) {
            entry_not_found(s, TRUE);
            set_count(s, _("Invalid regular expression"));
            g_error_free(err);
        }
        return FALSE;
    }
    sel_s = SSM(d, SCI_GETSELECTIONSTART, 0, 0);
    sel_e = SSM(d, SCI_GETSELECTIONEND, 0, 0);
    doc_text(d, &len);
    if (get_scope(s, d, &lo, &hi)) {
        /* «en la selección»: buscar y dar la vuelta adentro del rango */
        sptr_t from = CLAMP(from_start ? sel_s : sel_e, lo, hi);
        alldocs = FALSE;
        if (dir > 0)
            ok = find_forward(d, re, from, hi, from_start ? -1 : sel_e, &m) && m.e <= hi;
        else
            ok = find_backward(d, re, lo, CLAMP(sel_s, lo, hi), &m);
        if (!ok)
            ok = dir > 0 ? find_forward(d, re, lo, hi, -1, &m) && m.e <= hi
                         : find_backward(d, re, lo, hi, &m);
        g_regex_unref(re);
        if (ok)
            select_match(d, &m);
        else
            gdk_beep();
        refresh_marks(s);
        return ok;
    }
    if (dir > 0)
        ok = find_forward(d, re, from_start ? sel_s : sel_e, len, from_start ? -1 : sel_e, &m);
    else
        ok = find_backward(d, re, 0, sel_s, &m);

    if (!ok && alldocs) {
        /* los demás documentos, en orden, y al final este desde el otro extremo */
        GList *docs = owl_window_docs(w), *self = g_list_find(docs, d), *l = self;
        start_doc = d;
        do {
            l = dir > 0 ? (l->next ? l->next : docs) : (l->prev ? l->prev : g_list_last(docs));
            d = l->data;
            doc_text(d, &len);
            ok = dir > 0 ? find_forward(d, re, 0, len, -1, &m) : find_backward(d, re, 0, len + 1, &m);
        } while (!ok && l != self);
        g_list_free(docs);
        if (ok && d != start_doc) {
            int n = gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), d->sci);
            gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook), n);
            owl_window_flash(w, _("Continued in the next document"));
        } else if (ok) {
            owl_window_flash(w, dir > 0 ? _("Reached the end of the last document: continued from the first")
                                        : _("Reached the beginning: continued from the end"));
        }
    } else if (!ok) {
        ok = dir > 0 ? find_forward(d, re, 0, len, -1, &m) : find_backward(d, re, 0, len + 1, &m);
        if (ok)
            owl_window_flash(w, dir > 0 ? _("Reached the end of the document: continued from the beginning")
                                        : _("Reached the beginning of the document: continued from the end"));
    }
    g_regex_unref(re);
    if (ok)
        select_match(d, &m);
    else
        gdk_beep();
    refresh_marks(s);
    return ok;
}

gboolean
search_next(OwlWindow *w, int dir)
{
    if (!*pattern_text(w->search)) {
        search_show(w, FALSE, FALSE);
        return FALSE;
    }
    return find(w->search, dir, FALSE);
}

/* Pone en la caja de búsqueda la palabra donde está el cursor (o lo
 * elegido, si es de una línea). FALSE si no hay nada. */
static gboolean
take_word(OwlSearch *s, OwlDoc *d, gboolean select)
{
    sptr_t a, b, pos;
    char  *txt;
    struct Sci_TextRangeFull tr;

    a = SSM(d, SCI_GETSELECTIONSTART, 0, 0);
    b = SSM(d, SCI_GETSELECTIONEND, 0, 0);
    if (a == b) {
        pos = SSM(d, SCI_GETCURRENTPOS, 0, 0);
        a = SSM(d, SCI_WORDSTARTPOSITION, pos, 1);
        b = SSM(d, SCI_WORDENDPOSITION, pos, 1);
        if (a == b)
            return FALSE;
        if (select)
            SSM(d, SCI_SETSEL, a, b);
    }
    if (SSM(d, SCI_LINEFROMPOSITION, a, 0) != SSM(d, SCI_LINEFROMPOSITION, b, 0))
        return FALSE;
    txt = g_malloc((gsize)(b - a) + 1);
    tr.chrg.cpMin = a;
    tr.chrg.cpMax = b;
    tr.lpstrText  = txt;
    SSM(d, SCI_GETTEXTRANGEFULL, 0, &tr);
    g_signal_handlers_block_matched(s->find_entry, G_SIGNAL_MATCH_DATA, 0, 0, NULL, NULL, s);
    if (is_regex(s)) {
        char *esc = g_regex_escape_string(txt, -1);
        gtk_entry_set_text(GTK_ENTRY(s->find_entry), esc);
        g_free(esc);
    } else {
        gtk_entry_set_text(GTK_ENTRY(s->find_entry), txt);
    }
    g_signal_handlers_unblock_matched(s->find_entry, G_SIGNAL_MATCH_DATA, 0, 0, NULL, NULL, s);
    g_free(txt);
    return TRUE;
}

/* Ctrl+Mayús+A: resalta todas las apariciones de la palabra (o de lo
 * elegido) sin mover el cursor ni abrir la barra; Esc lo apaga */
void
search_mark_all(OwlWindow *w)
{
    OwlSearch *s = w->search;
    OwlDoc    *d = owl_window_current(w);
    const char *msg;

    if (!d)
        return;
    if (!take_word(s, d, FALSE)) {
        if (!*pattern_text(s)) {
            gdk_beep();
            return;
        }
    }
    refresh_marks(s);
    msg = gtk_label_get_text(GTK_LABEL(s->count_label));
    if (msg && *msg) {
        char *m = g_strdup_printf(_("«%s»: %s (Esc turns off the highlighting)"), pattern_text(s), msg);
        owl_window_flash(w, m);
        g_free(m);
    }
}

/* Ctrl+F3: busca la palabra donde está el cursor (o lo elegido) */
void
search_word_at_caret(OwlWindow *w)
{
    OwlDoc *d = owl_window_current(w);
    if (!d)
        return;
    if (!take_word(w->search, d, TRUE)) {
        gdk_beep();
        return;
    }
    find(w->search, 1, FALSE);
}

/* ---------------------------------------------------------------------
 * reemplazar
 * ------------------------------------------------------------------ */

/* el texto que va en lugar de la coincidencia [a, b): con expresiones
 * regulares, \1, \2, \g<nombre> y \n, \t se expanden */
static char *
replacement_for(OwlSearch *s, OwlDoc *d, GRegex *re, sptr_t a, sptr_t b)
{
    const char *repl = gtk_entry_get_text(GTK_ENTRY(s->repl_entry));
    GMatchInfo *mi = NULL;
    sptr_t      len;
    const char *t;
    char       *out = NULL;

    if (!is_regex(s))
        return g_strdup(repl);
    t = doc_text(d, &len);
    if (g_regex_match_full(re, t, b, a, G_REGEX_MATCH_ANCHORED, &mi, NULL))
        out = g_match_info_expand_references(mi, repl, NULL);
    g_match_info_free(mi);
    return out ? out : g_strdup(repl);
}

/* Reemplaza la coincidencia elegida (si lo elegido es una) y busca la
 * siguiente. */
static void
replace_one(OwlSearch *s)
{
    OwlDoc *d = owl_window_current(s->w);
    GRegex *re;
    Match   m;
    sptr_t  a, b;

    if (!d || !(re = build_regex(s, NULL)))
        return;
    if (SSM(d, SCI_GETREADONLY, 0, 0)) {
        g_regex_unref(re);
        return;
    }
    a = SSM(d, SCI_GETSELECTIONSTART, 0, 0);
    b = SSM(d, SCI_GETSELECTIONEND, 0, 0);
    if (find_forward(d, re, a, b, -1, &m) && m.s == a && m.e == b) {
        char *r = replacement_for(s, d, re, a, b);
        SSM(d, SCI_SETTARGETRANGE, a, b);
        SSM(d, SCI_REPLACETARGET, (uptr_t)strlen(r), r);
        SSM(d, SCI_SETEMPTYSELECTION, a + (sptr_t)strlen(r), 0);
        g_free(r);
    }
    g_regex_unref(re);
    find(s, 1, FALSE);
}

/* Reemplaza todas las coincidencias entre lo y hi; devuelve cuántas.
 * Es una sola acción de deshacer. */
static int
replace_all_in(OwlSearch *s, OwlDoc *d, GRegex *re, sptr_t lo, sptr_t hi, sptr_t *new_hi)
{
    GArray *ms = g_array_new(FALSE, FALSE, sizeof(Match));
    GPtrArray *reps = g_ptr_array_new_with_free_func(g_free);
    Match   m;
    sptr_t  from = lo, len, delta = 0;
    int     i, n;

    doc_text(d, &len);
    while (from <= hi && find_forward(d, re, from, hi, -1, &m)) {
        g_array_append_val(ms, m);
        g_ptr_array_add(reps, replacement_for(s, d, re, m.s, m.e));
        if (m.e > m.s)
            from = m.e;
        else {
            const char *t = doc_text(d, &len);
            if (m.s >= hi)
                break;
            from = (sptr_t)(g_utf8_next_char(t + m.s) - t);
        }
    }
    n = (int)ms->len;
    if (n > 0) {
        SSM(d, SCI_BEGINUNDOACTION, 0, 0);
        /* de atrás para adelante, así las posiciones de antes no se mueven */
        for (i = n - 1; i >= 0; i--) {
            Match      *p = &g_array_index(ms, Match, i);
            const char *r = g_ptr_array_index(reps, i);
            SSM(d, SCI_SETTARGETRANGE, p->s, p->e);
            SSM(d, SCI_REPLACETARGET, (uptr_t)strlen(r), r);
            delta += (sptr_t)strlen(r) - (p->e - p->s);
        }
        SSM(d, SCI_ENDUNDOACTION, 0, 0);
    }
    if (new_hi)
        *new_hi = hi + delta;
    g_array_free(ms, TRUE);
    g_ptr_array_free(reps, TRUE);
    return n;
}

void
search_replace_all(OwlWindow *w)
{
    OwlSearch *s = w->search;
    OwlDoc    *d = owl_window_current(w);
    gboolean   insel = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(s->insel_cb));
    gboolean   alldocs = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(s->alldocs_cb));
    GError    *err = NULL;
    GRegex    *re;
    int        total = 0, ndocs = 0;
    char      *msg;

    if (!d)
        return;
    if (!gtk_widget_get_visible(s->bar) || !*pattern_text(s)) {
        search_show(w, TRUE, FALSE);
        return;
    }
    re = build_regex(s, &err);
    if (!re) {
        if (err)
            g_error_free(err);
        return;
    }
    if (alldocs) {
        GList *docs = owl_window_docs(w), *l;
        for (l = docs; l; l = l->next) {
            OwlDoc *x = l->data;
            int     k;
            if (SSM(x, SCI_GETREADONLY, 0, 0))
                continue;
            k = replace_all_in(s, x, re, 0, SSM(x, SCI_GETLENGTH, 0, 0), NULL);
            total += k;
            ndocs += k > 0;
        }
        g_list_free(docs);
        msg = g_strdup_printf(ngettext("Replaced %d match in %d document(s)",
                                       "Replaced %d matches in %d document(s)", total), total, ndocs);
    } else {
        sptr_t lo = 0, hi = SSM(d, SCI_GETLENGTH, 0, 0), new_hi;
        if (insel && !get_scope(s, d, &lo, &hi)) {
            g_regex_unref(re);
            owl_window_flash(w, _("First select the text where to replace"));
            gdk_beep();
            return;
        }
        total = replace_all_in(s, d, re, lo, hi, &new_hi);
        if (insel)                      /* el rango sigue abarcando lo mismo */
            set_scope(s, d, lo, new_hi);
        msg = insel ? g_strdup_printf(ngettext("Replaced %d match in the selection",
                                               "Replaced %d matches in the selection", total), total)
                    : g_strdup_printf(ngettext("Replaced %d match", "Replaced %d matches", total), total);
    }
    g_regex_unref(re);
    if (total == 0)
        gdk_beep();
    owl_window_flash(w, msg);
    set_count(s, msg);
    entry_not_found(s, total == 0);
    g_free(msg);
}

/* ---------------------------------------------------------------------
 * la barra
 * ------------------------------------------------------------------ */

void
search_hide(OwlWindow *w)
{
    OwlDoc *d = owl_window_current(w);
    gtk_widget_hide(w->search->bar);
    search_clear_marks(w);
    w->search->scope_guard++;
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(w->search->insel_cb), FALSE);
    w->search->scope_guard--;
    clear_scope(w);
    if (d)
        gtk_widget_grab_focus(d->sci);
}

/* Ctrl+F (replace FALSE) o Ctrl+H (TRUE). Lo elegido en el texto, si es
 * de una línea, pasa a ser lo que se busca. */
void
search_show(OwlWindow *w, gboolean replace, gboolean alldocs)
{
    OwlSearch *s = w->search;
    OwlDoc    *d = owl_window_current(w);

    if (alldocs)
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(s->alldocs_cb), TRUE);
    if (d) {
        sptr_t a = SSM(d, SCI_GETSELECTIONSTART, 0, 0), b = SSM(d, SCI_GETSELECTIONEND, 0, 0);
        gboolean multi = SSM(d, SCI_LINEFROMPOSITION, a, 0) != SSM(d, SCI_LINEFROMPOSITION, b, 0);
        if (a < b && !multi && b - a < 1000) {
            struct Sci_TextRangeFull tr;
            char *txt = g_malloc((gsize)(b - a) + 1);
            tr.chrg.cpMin = a;
            tr.chrg.cpMax = b;
            tr.lpstrText  = txt;
            SSM(d, SCI_GETTEXTRANGEFULL, 0, &tr);
            g_signal_handlers_block_matched(s->find_entry, G_SIGNAL_MATCH_DATA, 0, 0, NULL, NULL, s);
            if (is_regex(s)) {
                char *esc = g_regex_escape_string(txt, -1);
                gtk_entry_set_text(GTK_ENTRY(s->find_entry), esc);
                g_free(esc);
            } else {
                gtk_entry_set_text(GTK_ENTRY(s->find_entry), txt);
            }
            g_signal_handlers_unblock_matched(s->find_entry, G_SIGNAL_MATCH_DATA, 0, 0, NULL, NULL, s);
            g_free(txt);
        }
        /* reemplazar con varias líneas elegidas: en la selección (el rango
         * queda marcado, así buscar no lo pierde al mover la selección) */
        if (replace && multi) {
            s->scope_guard++;
            gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(s->insel_cb), TRUE);
            s->scope_guard--;
            set_scope(s, d, a, b);
            SSM(d, SCI_SETEMPTYSELECTION, a, 0);
        }
    }
    gtk_widget_set_visible(s->repl_label, replace);
    gtk_widget_set_visible(s->repl_entry, replace);
    gtk_widget_set_visible(s->repl_btn, replace);
    gtk_widget_set_visible(s->repl_all_btn, replace);
    gtk_widget_set_visible(s->insel_cb, replace);
    gtk_widget_show(s->bar);
    if (replace && *pattern_text(s)) {
        gtk_widget_grab_focus(s->repl_entry);
    } else {
        gtk_widget_grab_focus(s->find_entry);
    }
    gtk_editable_select_region(GTK_EDITABLE(s->find_entry), 0, -1);
    refresh_marks(s);
}

/* al escribir: busca enseguida, desde donde empieza lo elegido */
static void
on_find_changed(GtkEditable *e, OwlSearch *s)
{
    OwlDoc *d = owl_window_current(s->w);
    if (!*pattern_text(s)) {
        entry_not_found(s, FALSE);
        search_clear_marks(s->w);
        return;
    }
    /* en un archivo grande, buscar en cada tecla recorrería cientos de MB:
     * se busca al apretar Enter */
    if (d && d->large) {
        entry_not_found(s, FALSE);
        set_count(s, _("Enter to search"));
        return;
    }
    find(s, 1, TRUE);
}

static void
on_option_toggled(GtkToggleButton *b, OwlSearch *s)
{
    if (*pattern_text(s))
        refresh_marks(s);
}

static void
on_insel_toggled(GtkToggleButton *b, OwlSearch *s)
{
    OwlDoc *d = owl_window_current(s->w);
    sptr_t  a, e;

    if (s->scope_guard || !d)
        return;
    if (!gtk_toggle_button_get_active(b)) {
        clear_scope(s->w);
    } else {
        a = SSM(d, SCI_GETSELECTIONSTART, 0, 0);
        e = SSM(d, SCI_GETSELECTIONEND, 0, 0);
        if (a == e) {
            s->scope_guard++;
            gtk_toggle_button_set_active(b, FALSE);
            s->scope_guard--;
            owl_window_flash(s->w, _("First select the text where to replace"));
            gdk_beep();
            return;
        }
        set_scope(s, d, a, e);
    }
    if (*pattern_text(s))
        refresh_marks(s);
}

static gboolean
on_entry_key(GtkWidget *e, GdkEventKey *ev, OwlSearch *s)
{
    guint mods = ev->state & gtk_accelerator_get_default_mod_mask();

    if (ev->keyval == GDK_Escape) {
        search_hide(s->w);
        return TRUE;
    }
    if (ev->keyval == GDK_Return || ev->keyval == GDK_KP_Enter || ev->keyval == GDK_ISO_Enter) {
        if (e == s->repl_entry) {
            if (mods & GDK_CONTROL_MASK)
                search_replace_all(s->w);       /* Ctrl+Enter: reemplazar todo */
            else
                replace_one(s);
        } else {
            find(s, (mods & GDK_SHIFT_MASK) ? -1 : 1, FALSE);
        }
        return TRUE;
    }
    return FALSE;
}

static void on_prev(GtkButton *b, OwlSearch *s) { find(s, -1, FALSE); }
static void on_next(GtkButton *b, OwlSearch *s) { find(s, 1, FALSE); }
static void on_replace(GtkButton *b, OwlSearch *s) { replace_one(s); }
static void on_replace_all(GtkButton *b, OwlSearch *s) { search_replace_all(s->w); }
static void on_close(GtkButton *b, OwlSearch *s) { search_hide(s->w); }

static GtkWidget *
small_button(const char *stock, const char *label, const char *tip)
{
    GtkWidget *b = label ? gtk_button_new_with_mnemonic(label) : gtk_button_new();
    if (stock)
        gtk_button_set_image(GTK_BUTTON(b), gtk_image_new_from_stock(stock, GTK_ICON_SIZE_MENU));
    gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
    gtk_button_set_focus_on_click(GTK_BUTTON(b), FALSE);
    if (tip)
        gtk_widget_set_tooltip_text(b, tip);
    gtk_widget_set_can_focus(b, FALSE);
    return b;
}

GtkWidget *
search_bar_new(OwlWindow *w)
{
    OwlSearch *s = g_new0(OwlSearch, 1);
    GtkWidget *vbox, *row1, *row2, *lab, *b;

    s->w = w;
    w->search = s;
    vbox = gtk_vbox_new(FALSE, 2);
    gtk_container_set_border_width(GTK_CONTAINER(vbox), 3);
    row1 = gtk_hbox_new(FALSE, 4);
    row2 = gtk_hbox_new(FALSE, 4);

    /* fila 1: buscar [anterior] [siguiente]  reemplazar con: … */
    lab = gtk_label_new(_("Find:"));
    s->find_entry = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(s->find_entry), 22);
    gtk_box_pack_start(GTK_BOX(row1), lab, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row1), s->find_entry, TRUE, TRUE, 0);
    b = small_button(GTK_STOCK_GO_UP, NULL, _("Previous match (Shift+F3, Shift+Enter)"));
    g_signal_connect(b, "clicked", G_CALLBACK(on_prev), s);
    gtk_box_pack_start(GTK_BOX(row1), b, FALSE, FALSE, 0);
    b = small_button(GTK_STOCK_GO_DOWN, NULL, _("Next match (F3, Enter)"));
    g_signal_connect(b, "clicked", G_CALLBACK(on_next), s);
    gtk_box_pack_start(GTK_BOX(row1), b, FALSE, FALSE, 0);

    s->repl_label = gtk_label_new(_("Replace with:"));
    s->repl_entry = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(s->repl_entry), 22);
    gtk_widget_set_tooltip_text(s->repl_entry,
        _("With a regular expression, \\1, \\2… are the groups in parentheses and \\0 the whole match. "
          "Enter replaces, Ctrl+Enter replaces all."));
    s->repl_btn = small_button(NULL, _("_Replace"), _("Replace this match and find the next one (Enter)"));
    s->repl_all_btn = small_button(NULL, _("Replace _All"), _("Replace every match (Ctrl+Shift+H, Ctrl+Enter)"));
    g_signal_connect(s->repl_btn, "clicked", G_CALLBACK(on_replace), s);
    g_signal_connect(s->repl_all_btn, "clicked", G_CALLBACK(on_replace_all), s);
    gtk_box_pack_start(GTK_BOX(row1), s->repl_label, FALSE, FALSE, 6);
    gtk_box_pack_start(GTK_BOX(row1), s->repl_entry, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row1), s->repl_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row1), s->repl_all_btn, FALSE, FALSE, 0);

    b = small_button(GTK_STOCK_CLOSE, NULL, _("Close (Esc)"));
    g_signal_connect(b, "clicked", G_CALLBACK(on_close), s);
    gtk_box_pack_end(GTK_BOX(row1), b, FALSE, FALSE, 0);

    /* fila 2: opciones (con Alt+letra) y la cuenta */
    s->case_cb    = gtk_check_button_new_with_mnemonic(_("_Match case"));
    s->word_cb    = gtk_check_button_new_with_mnemonic(_("Whole _word"));
    s->regex_cb   = gtk_check_button_new_with_mnemonic(_("Regular e_xpression"));
    s->alldocs_cb = gtk_check_button_new_with_mnemonic(_("In all documen_ts"));
    s->insel_cb   = gtk_check_button_new_with_mnemonic(_("In the se_lection"));
    gtk_widget_set_tooltip_text(s->regex_cb, _("Perl-compatible regular expressions (PCRE), as in GLib"));
    gtk_widget_set_tooltip_text(s->insel_cb, _("Replace All only inside the selected text"));
    gtk_box_pack_start(GTK_BOX(row2), s->case_cb, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row2), s->word_cb, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row2), s->regex_cb, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row2), s->alldocs_cb, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row2), s->insel_cb, FALSE, FALSE, 0);
    s->count_label = gtk_label_new(NULL);
    gtk_misc_set_alignment(GTK_MISC(s->count_label), 1.0, 0.5);
    gtk_box_pack_end(GTK_BOX(row2), s->count_label, FALSE, FALSE, 4);

    g_signal_connect(s->find_entry, "changed", G_CALLBACK(on_find_changed), s);
    g_signal_connect(s->find_entry, "key-press-event", G_CALLBACK(on_entry_key), s);
    g_signal_connect(s->repl_entry, "key-press-event", G_CALLBACK(on_entry_key), s);
    g_signal_connect(s->case_cb, "toggled", G_CALLBACK(on_option_toggled), s);
    g_signal_connect(s->word_cb, "toggled", G_CALLBACK(on_option_toggled), s);
    g_signal_connect(s->regex_cb, "toggled", G_CALLBACK(on_option_toggled), s);
    g_signal_connect(s->insel_cb, "toggled", G_CALLBACK(on_insel_toggled), s);
    g_signal_connect(s->alldocs_cb, "toggled", G_CALLBACK(on_option_toggled), s);
    {
        /* Tab pasa entre las dos cajas; lo demás se usa con Alt+letra o el mouse */
        GList *chain = g_list_append(g_list_append(NULL, s->find_entry), s->repl_entry);
        GtkWidget *cbs[] = { s->case_cb, s->word_cb, s->regex_cb, s->alldocs_cb, s->insel_cb,
                             s->repl_btn, s->repl_all_btn };
        unsigned i;
        gtk_container_set_focus_chain(GTK_CONTAINER(row1), chain);
        g_list_free(chain);
        gtk_container_set_focus_chain(GTK_CONTAINER(row2), NULL);
        for (i = 0; i < G_N_ELEMENTS(cbs); i++)
            gtk_widget_set_can_focus(cbs[i], FALSE);
    }

    gtk_box_pack_start(GTK_BOX(vbox), row1, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), row2, FALSE, FALSE, 0);
    gtk_widget_show_all(vbox);
    s->bar = vbox;
    gtk_widget_set_no_show_all(vbox, TRUE);
    gtk_widget_hide(vbox);
    return vbox;
}

gboolean
search_marks_on(OwlWindow *w)
{
    return w->search && w->search->marks_on;
}
