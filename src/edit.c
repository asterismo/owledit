/* edit.c - OwlEdit: herramientas de edición (comentar, mover líneas,
 * cursores, sangría, paréntesis, mayúsculas, fin de línea)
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

/* primera y última línea de la selección principal (si la selección
 * termina al principio de una línea, esa línea no cuenta) */
static void
selected_lines(OwlDoc *d, sptr_t *first, sptr_t *last)
{
    sptr_t a = SSM(d, SCI_GETSELECTIONSTART, 0, 0);
    sptr_t b = SSM(d, SCI_GETSELECTIONEND, 0, 0);

    *first = SSM(d, SCI_LINEFROMPOSITION, a, 0);
    *last  = SSM(d, SCI_LINEFROMPOSITION, b, 0);
    if (*last > *first && SSM(d, SCI_POSITIONFROMLINE, *last, 0) == b)
        (*last)--;
}

static char *
line_text(OwlDoc *d, sptr_t line)
{
    sptr_t a = SSM(d, SCI_POSITIONFROMLINE, line, 0);
    sptr_t b = SSM(d, SCI_GETLINEENDPOSITION, line, 0);
    struct Sci_TextRangeFull tr;
    char  *buf = g_malloc((gsize)(b - a) + 1);

    tr.chrg.cpMin = a;
    tr.chrg.cpMax = b;
    tr.lpstrText  = buf;
    SSM(d, SCI_GETTEXTRANGEFULL, 0, &tr);
    return buf;
}

/* ---------------------------------------------------------------------
 * comentar y descomentar (Ctrl+E, como en Geany)
 * ------------------------------------------------------------------ */

static void
toggle_line_comments(OwlDoc *d, const char *mark, sptr_t first, sptr_t last)
{
    size_t   ml = strlen(mark);
    gboolean all = TRUE, any = FALSE;
    sptr_t   l;
    int      minind = G_MAXINT;

    /* ¿están todas comentadas? (las vacías no cuentan) */
    for (l = first; l <= last; l++) {
        char *t = line_text(d, l), *p = t;
        while (*p == ' ' || *p == '\t')
            p++;
        if (*p) {
            any = TRUE;
            if (strncmp(p, mark, ml) != 0)
                all = FALSE;
            minind = MIN(minind, (int)SSM(d, SCI_GETLINEINDENTATION, l, 0));
        }
        g_free(t);
    }
    if (!any)
        return;

    SSM(d, SCI_BEGINUNDOACTION, 0, 0);
    for (l = first; l <= last; l++) {
        char  *t = line_text(d, l), *p = t;
        sptr_t start = SSM(d, SCI_POSITIONFROMLINE, l, 0);
        while (*p == ' ' || *p == '\t')
            p++;
        if (!*p) {
            g_free(t);
            continue;
        }
        if (all) {
            /* sacar la marca y un espacio, si lo hay */
            sptr_t at = start + (p - t);
            sptr_t n  = (sptr_t)ml + (p[ml] == ' ' ? 1 : 0);
            SSM(d, SCI_DELETERANGE, at, n);
        } else {
            /* todas a la misma columna, la de la menos sangrada */
            sptr_t at = SSM(d, SCI_FINDCOLUMN, l, minind);
            char  *ins = g_strconcat(mark, " ", NULL);
            SSM(d, SCI_INSERTTEXT, at, ins);
            g_free(ins);
        }
        g_free(t);
    }
    SSM(d, SCI_ENDUNDOACTION, 0, 0);
}

static void
toggle_block_comment(OwlDoc *d, const char *open, const char *close, sptr_t first, sptr_t last)
{
    sptr_t a = SSM(d, SCI_GETLINEINDENTPOSITION, first, 0);
    sptr_t b = SSM(d, SCI_GETLINEENDPOSITION, last, 0);
    size_t ol = strlen(open), cl = strlen(close);
    char  *t;
    struct Sci_TextRangeFull tr;

    while (b > a) {   /* sin los espacios del final */
        int c = (int)SSM(d, SCI_GETCHARAT, b - 1, 0);
        if (c != ' ' && c != '\t')
            break;
        b--;
    }
    if (b <= a)
        return;
    t = g_malloc((gsize)(b - a) + 1);
    tr.chrg.cpMin = a;
    tr.chrg.cpMax = b;
    tr.lpstrText  = t;
    SSM(d, SCI_GETTEXTRANGEFULL, 0, &tr);

    SSM(d, SCI_BEGINUNDOACTION, 0, 0);
    if ((size_t)(b - a) >= ol + cl && strncmp(t, open, ol) == 0 &&
        strcmp(t + (b - a) - cl, close) == 0) {
        /* sacar «<!-- » y « -->» (con sus espacios, si están) */
        sptr_t cn = (sptr_t)cl, on = (sptr_t)ol;
        if ((size_t)(b - a) > ol + cl + 1 && t[(b - a) - cl - 1] == ' ')
            cn++;
        if (t[ol] == ' ')
            on++;
        SSM(d, SCI_DELETERANGE, b - cn, cn);
        SSM(d, SCI_DELETERANGE, a, on);
    } else {
        char *c = g_strconcat(" ", close, NULL);
        char *o = g_strconcat(open, " ", NULL);
        SSM(d, SCI_INSERTTEXT, b, c);
        SSM(d, SCI_INSERTTEXT, a, o);
        g_free(c);
        g_free(o);
    }
    SSM(d, SCI_ENDUNDOACTION, 0, 0);
    g_free(t);
}

void
edit_toggle_comment(OwlDoc *d)
{
    sptr_t first, last;

    if (!d->ft || (!d->ft->comment_line && !d->ft->comment_open)) {
        gdk_beep();
        return;
    }
    selected_lines(d, &first, &last);
    if (d->ft->comment_line)
        toggle_line_comments(d, d->ft->comment_line, first, last);
    else
        toggle_block_comment(d, d->ft->comment_open, d->ft->comment_close, first, last);
}

/* ---------------------------------------------------------------------
 * mover líneas, cursores, mayúsculas, fin de línea
 * ------------------------------------------------------------------ */

void
edit_move_lines(OwlDoc *d, int dir)
{
    SSM(d, dir < 0 ? SCI_MOVESELECTEDLINESUP : SCI_MOVESELECTEDLINESDOWN, 0, 0);
    SSM(d, SCI_SCROLLCARET, 0, 0);
}

/* Agrega un cursor en la línea de arriba o de abajo, en la misma columna
 * (lo que se escribe después va a todos los cursores; Esc deja uno solo). */
void
edit_add_caret(OwlDoc *d, int dir)
{
    sptr_t n = SSM(d, SCI_GETSELECTIONS, 0, 0), i;
    sptr_t edge = -1, edge_line = -1, col, target, pos;

    /* desde el cursor que está más arriba (o más abajo) */
    for (i = 0; i < n; i++) {
        sptr_t c = SSM(d, SCI_GETSELECTIONNCARET, i, 0);
        sptr_t l = SSM(d, SCI_LINEFROMPOSITION, c, 0);
        if (edge < 0 || (dir < 0 ? l < edge_line : l > edge_line)) {
            edge = c;
            edge_line = l;
        }
    }
    col    = SSM(d, SCI_GETCOLUMN, edge, 0);
    target = edge_line + dir;
    if (target < 0 || target >= SSM(d, SCI_GETLINECOUNT, 0, 0)) {
        gdk_beep();
        return;
    }
    pos = SSM(d, SCI_FINDCOLUMN, target, col);
    if (n == 1 && SSM(d, SCI_GETSELECTIONEMPTY, 0, 0) == 0) {
        /* con una selección común, primero queda solo el cursor */
        SSM(d, SCI_SETEMPTYSELECTION, edge, 0);
    }
    SSM(d, SCI_ADDSELECTION, pos, pos);
    SSM(d, SCI_SCROLLCARET, 0, 0);
}

void
edit_change_case(OwlDoc *d, gboolean upper)
{
    if (SSM(d, SCI_GETSELECTIONEMPTY, 0, 0)) {
        /* sin selección: la palabra donde está el cursor */
        sptr_t pos = SSM(d, SCI_GETCURRENTPOS, 0, 0);
        sptr_t a = SSM(d, SCI_WORDSTARTPOSITION, pos, 1);
        sptr_t b = SSM(d, SCI_WORDENDPOSITION, pos, 1);
        if (a == b)
            return;
        SSM(d, SCI_SETSELECTION, b, a);
        SSM(d, upper ? SCI_UPPERCASE : SCI_LOWERCASE, 0, 0);
        SSM(d, SCI_SETEMPTYSELECTION, pos, 0);
        return;
    }
    SSM(d, upper ? SCI_UPPERCASE : SCI_LOWERCASE, 0, 0);
}

/* convierte todo el texto (se puede deshacer) y lo usa de ahí en más */
void
edit_set_eol(OwlDoc *d, int mode)
{
    if (SSM(d, SCI_GETEOLMODE, 0, 0) == mode)
        return;
    SSM(d, SCI_CONVERTEOLS, mode, 0);
    SSM(d, SCI_SETEOLMODE, mode, 0);
}

/* ---------------------------------------------------------------------
 * sangría
 * ------------------------------------------------------------------ */

/* Mira las primeras líneas: ¿tabulaciones o espacios, y de a cuántos? */
void
edit_detect_indent(OwlDoc *d)
{
    sptr_t lines = MIN(SSM(d, SCI_GETLINECOUNT, 0, 0), 2000), l;
    int    tabs = 0, spaces = 0, steps[9] = { 0 }, prev = 0, best = 0, i;
    int    def  = d->ft ? d->ft->indent : 0;

    for (l = 0; l < lines; l++) {
        sptr_t a = SSM(d, SCI_POSITIONFROMLINE, l, 0);
        int    c = (int)SSM(d, SCI_GETCHARAT, a, 0);
        int    ind;
        if (SSM(d, SCI_GETLINEINDENTPOSITION, l, 0) == SSM(d, SCI_GETLINEENDPOSITION, l, 0))
            continue;                       /* línea vacía o solo espacios */
        if (c == '\t')
            tabs++;
        else if (c == ' ') {
            /* un espacio solo suele ser el « *» de un comentario de C */
            if ((int)SSM(d, SCI_GETCHARAT, a + 1, 0) == ' ')
                spaces++;
        }
        ind = (int)SSM(d, SCI_GETLINEINDENTATION, l, 0);
        if (c != '\t' && ind > prev && ind - prev <= 8)
            steps[ind - prev]++;
        prev = ind;
    }
    if (tabs == 0 && spaces == 0) {
        /* sin sangrías en el archivo: lo de ese tipo de archivo, o lo
         * de las preferencias */
        if (def == 0) {
            SSM(d, SCI_SETUSETABS, prefs.indent_tabs, 0);
            SSM(d, SCI_SETINDENT, prefs.indent_tabs ? 0 : prefs.indent_width, 0);
            return;
        }
        SSM(d, SCI_SETUSETABS, def < 0, 0);
        SSM(d, SCI_SETINDENT, def > 0 ? def : 0, 0);
        return;
    }
    if (tabs >= spaces) {
        SSM(d, SCI_SETUSETABS, 1, 0);
        SSM(d, SCI_SETINDENT, 0, 0);       /* 0: lo que mide una tabulación */
        return;
    }
    for (i = 2; i <= 8; i++)
        if (steps[i] > steps[best])
            best = i;
    SSM(d, SCI_SETUSETABS, 0, 0);
    SSM(d, SCI_SETINDENT, best >= 2 ? best : 4, 0);
}

/* Al apretar Enter, la línea nueva arranca con la sangría de la de
 * arriba; después de «{» (o de «:» en Python), un nivel más. */
void
edit_auto_indent(OwlDoc *d, int ch)
{
    sptr_t pos  = SSM(d, SCI_GETCURRENTPOS, 0, 0);
    sptr_t line = SSM(d, SCI_LINEFROMPOSITION, pos, 0);
    sptr_t prev_end;
    int    ind, last = 0;
    int    eol = (int)SSM(d, SCI_GETEOLMODE, 0, 0);

    if ((eol == SC_EOL_CR && ch != '\r') || (eol != SC_EOL_CR && ch != '\n'))
        return;
    if (line == 0 || SSM(d, SCI_GETSELECTIONS, 0, 0) > 1)
        return;
    ind = (int)SSM(d, SCI_GETLINEINDENTATION, line - 1, 0);
    /* último carácter que no es espacio de la línea de arriba */
    prev_end = SSM(d, SCI_GETLINEENDPOSITION, line - 1, 0);
    while (prev_end > SSM(d, SCI_POSITIONFROMLINE, line - 1, 0)) {
        last = (int)SSM(d, SCI_GETCHARAT, prev_end - 1, 0);
        if (last != ' ' && last != '\t')
            break;
        prev_end--;
        last = 0;
    }
    if (d->ft && ((last == '{' && d->ft->comment_open && g_str_equal(d->ft->comment_open, "/*")) ||
                  (last == ':' && g_str_equal(d->ft->id, "python")))) {
        int step = (int)SSM(d, SCI_GETINDENT, 0, 0);
        ind += step > 0 ? step : (int)SSM(d, SCI_GETTABWIDTH, 0, 0);
    }
    if (ind <= 0)
        return;
    SSM(d, SCI_SETLINEINDENTATION, line, ind);
    SSM(d, SCI_GOTOPOS, SSM(d, SCI_GETLINEINDENTPOSITION, line, 0), 0);
}

/* ---------------------------------------------------------------------
 * paréntesis: resalta el compañero del que está al lado del cursor
 * ------------------------------------------------------------------ */

static gboolean
is_brace(int c)
{
    return c && strchr("()[]{}", c) != NULL;
}

void
edit_brace_match(OwlDoc *d)
{
    sptr_t pos = SSM(d, SCI_GETCURRENTPOS, 0, 0);
    sptr_t at  = -1, other;

    if (pos > 0 && is_brace((int)SSM(d, SCI_GETCHARAT, pos - 1, 0)))
        at = pos - 1;
    else if (is_brace((int)SSM(d, SCI_GETCHARAT, pos, 0)))
        at = pos;
    if (at < 0) {
        SSM(d, SCI_BRACEHIGHLIGHT, -1, -1);
        return;
    }
    other = SSM(d, SCI_BRACEMATCH, at, 0);
    if (other < 0)
        SSM(d, SCI_BRACEBADLIGHT, at, 0);
    else
        SSM(d, SCI_BRACEHIGHLIGHT, at, other);
}

/* ---------------------------------------------------------------------
 * sangrar y desangrar (Ctrl+I, Ctrl+Mayús+I), unir líneas (Ctrl+J)
 * ------------------------------------------------------------------ */

void
edit_indent(OwlDoc *d, int dir)
{
    sptr_t n = SSM(d, SCI_GETSELECTIONS, 0, 0), i, first = -1, last = -1, l;
    int    step = (int)SSM(d, SCI_GETINDENT, 0, 0);

    if (step <= 0)
        step = (int)SSM(d, SCI_GETTABWIDTH, 0, 0);
    /* todas las líneas tocadas por alguna selección o cursor */
    for (i = 0; i < n; i++) {
        sptr_t a = SSM(d, SCI_GETSELECTIONNSTART, i, 0), b = SSM(d, SCI_GETSELECTIONNEND, i, 0);
        sptr_t la = SSM(d, SCI_LINEFROMPOSITION, a, 0), lb = SSM(d, SCI_LINEFROMPOSITION, b, 0);
        if (lb > la && SSM(d, SCI_POSITIONFROMLINE, lb, 0) == b)
            lb--;
        if (first < 0 || la < first)
            first = la;
        if (lb > last)
            last = lb;
    }
    SSM(d, SCI_BEGINUNDOACTION, 0, 0);
    for (l = first; l <= last; l++) {
        int ind = (int)SSM(d, SCI_GETLINEINDENTATION, l, 0);
        if (dir > 0) {
            if (SSM(d, SCI_GETLINEINDENTPOSITION, l, 0) == SSM(d, SCI_GETLINEENDPOSITION, l, 0) && first != last)
                continue;          /* las líneas vacías quedan vacías */
            ind = (ind / step + 1) * step;
        } else {
            ind = ind % step ? (ind / step) * step : MAX(0, ind - step);
        }
        SSM(d, SCI_SETLINEINDENTATION, l, ind);
    }
    SSM(d, SCI_ENDUNDOACTION, 0, 0);
}

void
edit_join_lines(OwlDoc *d)
{
    sptr_t first, last, l;

    selected_lines(d, &first, &last);
    if (first == last) {             /* sin selección: con la de abajo */
        if (last + 1 >= SSM(d, SCI_GETLINECOUNT, 0, 0))
            return;
        last++;
    }
    /* cada salto de línea, con la sangría de la línea siguiente y los
     * espacios del final de la anterior, pasa a ser un solo espacio */
    SSM(d, SCI_BEGINUNDOACTION, 0, 0);
    for (l = first; l < last; l++) {
        sptr_t a = SSM(d, SCI_GETLINEENDPOSITION, first, 0);
        sptr_t b = SSM(d, SCI_GETLINEINDENTPOSITION, first + 1, 0);
        while (a > SSM(d, SCI_POSITIONFROMLINE, first, 0)) {
            int c = (int)SSM(d, SCI_GETCHARAT, a - 1, 0);
            if (c != ' ' && c != '\t')
                break;
            a--;
        }
        SSM(d, SCI_SETTARGETRANGE, a, b);
        SSM(d, SCI_REPLACETARGET, 1, " ");
    }
    SSM(d, SCI_ENDUNDOACTION, 0, 0);
}

/* ---------------------------------------------------------------------
 * pegar en varias líneas a la vez
 *
 * Con varios cursores (o un rectángulo de varias líneas) y una sola línea
 * copiada, esa línea va en cada cursor, aunque al copiarla se haya llevado
 * el salto de línea. Si lo copiado tiene varias líneas, pega Scintilla
 * (un rectángulo copiado se pega línea por línea).
 * ------------------------------------------------------------------ */

typedef struct { sptr_t start, end, vspace; } Range;

static int
cmp_range(const void *a, const void *b)
{
    const Range *x = a, *y = b;
    return x->start < y->start ? -1 : x->start > y->start;
}

void
edit_paste(OwlDoc *d)
{
    sptr_t  n = SSM(d, SCI_GETSELECTIONS, 0, 0), i, off = 0;
    char   *text, *ins;
    size_t  len;
    Range  *r;
    sptr_t *carets;

    if (n <= 1 || SSM(d, SCI_GETREADONLY, 0, 0)) {
        SSM(d, SCI_PASTE, 0, 0);
        return;
    }
    text = gtk_clipboard_wait_for_text(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD));
    if (!text) {
        SSM(d, SCI_PASTE, 0, 0);
        return;
    }
    len = strlen(text);
    if (len && text[len - 1] == '\n')
        text[--len] = '\0';
    if (len && text[len - 1] == '\r')
        text[--len] = '\0';
    if (strchr(text, '\n') || strchr(text, '\r')) {
        g_free(text);
        SSM(d, SCI_PASTE, 0, 0);       /* varias líneas: lo de siempre */
        return;
    }

    r = g_new(Range, n);
    carets = g_new(sptr_t, n);
    for (i = 0; i < n; i++) {
        sptr_t c  = SSM(d, SCI_GETSELECTIONNCARET, i, 0);
        sptr_t a  = SSM(d, SCI_GETSELECTIONNANCHOR, i, 0);
        sptr_t cv = SSM(d, SCI_GETSELECTIONNCARETVIRTUALSPACE, i, 0);
        sptr_t av = SSM(d, SCI_GETSELECTIONNANCHORVIRTUALSPACE, i, 0);
        if (c < a || (c == a && cv < av)) {
            r[i].start = c; r[i].end = a; r[i].vspace = cv;
        } else {
            r[i].start = a; r[i].end = c; r[i].vspace = av;
        }
    }
    qsort(r, (size_t)n, sizeof *r, cmp_range);

    SSM(d, SCI_BEGINUNDOACTION, 0, 0);
    for (i = 0; i < n; i++) {
        sptr_t s = r[i].start + off, e = r[i].end + off;
        /* en un rectángulo que pasa el final de una línea corta, se
         * completa con espacios hasta la columna */
        char  *pad = g_strnfill((gsize)r[i].vspace, ' ');
        ins = g_strconcat(pad, text, NULL);
        SSM(d, SCI_SETTARGETRANGE, s, e);
        SSM(d, SCI_REPLACETARGET, (uptr_t)strlen(ins), ins);
        carets[i] = s + (sptr_t)strlen(ins);
        off += (sptr_t)strlen(ins) - (e - s);
        g_free(ins);
        g_free(pad);
    }
    SSM(d, SCI_ENDUNDOACTION, 0, 0);

    /* un cursor después de cada pegado */
    SSM(d, SCI_SETSELECTION, carets[n - 1], carets[n - 1]);
    for (i = 0; i < n - 1; i++)
        SSM(d, SCI_ADDSELECTION, carets[i], carets[i]);
    SSM(d, SCI_SCROLLCARET, 0, 0);
    g_free(r);
    g_free(carets);
    g_free(text);
}

/* Antes de guardar, según las preferencias: sacar los espacios y
 * tabulaciones del final de cada línea, y que el archivo termine con un
 * salto de línea. Todo en un solo paso de deshacer. En los archivos
 * grandes no (recorrer millones de líneas al guardar sería lento). */
void
edit_before_save(OwlDoc *d)
{
    sptr_t lines, l, len;

    if (d->large || (!prefs.strip_trailing && !prefs.final_newline))
        return;
    SSM(d, SCI_BEGINUNDOACTION, 0, 0);
    if (prefs.strip_trailing) {
        lines = SSM(d, SCI_GETLINECOUNT, 0, 0);
        for (l = 0; l < lines; l++) {
            sptr_t a = SSM(d, SCI_POSITIONFROMLINE, l, 0);
            sptr_t e = SSM(d, SCI_GETLINEENDPOSITION, l, 0), p = e;
            while (p > a) {
                int c = (int)SSM(d, SCI_GETCHARAT, p - 1, 0);
                if (c != ' ' && c != '\t')
                    break;
                p--;
            }
            if (p < e)
                SSM(d, SCI_DELETERANGE, p, e - p);
        }
    }
    len = SSM(d, SCI_GETLENGTH, 0, 0);
    if (prefs.final_newline && len > 0) {
        int c = (int)SSM(d, SCI_GETCHARAT, len - 1, 0);
        if (c != '\n' && c != '\r') {
            static const char *eols[] = { "\r\n", "\r", "\n" };
            int m = (int)SSM(d, SCI_GETEOLMODE, 0, 0);
            SSM(d, SCI_APPENDTEXT, strlen(eols[m]), eols[m]);
        }
    }
    SSM(d, SCI_ENDUNDOACTION, 0, 0);
}

/* Plegado: -1 pliega todo, 1 despliega todo, 0 el bloque donde está el
 * cursor (o el que lo contiene, si la línea no abre uno). */
void
edit_fold(OwlDoc *d, int how)
{
    sptr_t line;

    if (!prefs.folding || d->large)
        return;
    if (how) {
        SSM(d, SCI_FOLDALL, how < 0 ? SC_FOLDACTION_CONTRACT : SC_FOLDACTION_EXPAND, 0);
        SSM(d, SCI_SCROLLCARET, 0, 0);
        return;
    }
    line = SSM(d, SCI_LINEFROMPOSITION, SSM(d, SCI_GETCURRENTPOS, 0, 0), 0);
    if (!(SSM(d, SCI_GETFOLDLEVEL, line, 0) & SC_FOLDLEVELHEADERFLAG))
        line = SSM(d, SCI_GETFOLDPARENT, line, 0);
    if (line < 0) {
        gdk_beep();
        return;
    }
    SSM(d, SCI_TOGGLEFOLD, line, 0);
    /* si el cursor quedó adentro de lo plegado, a la línea que lo abre */
    if (!SSM(d, SCI_GETLINEVISIBLE, SSM(d, SCI_LINEFROMPOSITION, SSM(d, SCI_GETCURRENTPOS, 0, 0), 0), 0))
        SSM(d, SCI_SETEMPTYSELECTION, SSM(d, SCI_POSITIONFROMLINE, line, 0), 0);
}
