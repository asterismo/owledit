/* document.c - OwlEdit: un documento (Scintilla), abrir y guardar
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 *
 * Este programa es software libre: podés redistribuirlo y/o modificarlo
 * bajo los términos de la Licencia Pública General GNU publicada por la
 * Free Software Foundation, versión 3 o (a tu elección) cualquier
 * versión posterior. Se distribuye SIN NINGUNA GARANTÍA. Ver COPYING.
 */
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <glib/gstdio.h>
#include "owledit.h"

/* Scintilla usa colores 0xBBGGRR */
#define RGB(r, g, b) ((r) | ((g) << 8) | ((b) << 16))

GQuark
owl_doc_error_quark(void)
{
    return g_quark_from_static_string("owl-doc-error");
}

sptr_t
doc_send(OwlDoc *d, unsigned int msg, uptr_t wp, sptr_t lp)
{
    return scintilla_send_message(SCINTILLA(d->sci), msg, wp, lp);
}

/* Fuente de las preferencias («Monospace 10») y estilos fijos. */
void
doc_apply_font(OwlDoc *d)
{
    PangoFontDescription *fd = pango_font_description_from_string(prefs.font);
    const char           *family = pango_font_description_get_family(fd);
    int                   size = pango_font_description_get_size(fd);
    char                 *name;

    if (!family || !*family)
        family = "Monospace";
    if (size <= 0)
        size = 10 * PANGO_SCALE;
    /* «!» le dice a Scintilla que es un nombre de Pango */
    name = g_strconcat("!", family, NULL);
    SSM(d, SCI_STYLESETFONT, STYLE_DEFAULT, name);
    SSM(d, SCI_STYLESETSIZEFRACTIONAL, STYLE_DEFAULT, size * SC_FONT_SIZE_MULTIPLIER / PANGO_SCALE);
    SSM(d, SCI_STYLESETFORE, STYLE_DEFAULT, prefs.dark ? RGB(0xee, 0xee, 0xec) : RGB(0x1c, 0x1c, 0x1c));
    SSM(d, SCI_STYLESETBACK, STYLE_DEFAULT, prefs.dark ? RGB(0x2e, 0x34, 0x36) : RGB(0xff, 0xff, 0xff));
    SSM(d, SCI_STYLECLEARALL, 0, 0);
    /* números de línea en gris, al estilo de Geany con Clearlooks */
    SSM(d, SCI_STYLESETFORE, STYLE_LINENUMBER, prefs.dark ? RGB(0x88, 0x8a, 0x85) : RGB(0x6a, 0x6a, 0x6a));
    SSM(d, SCI_STYLESETBACK, STYLE_LINENUMBER, prefs.dark ? RGB(0x25, 0x2a, 0x2b) : RGB(0xed, 0xec, 0xeb));
    SSM(d, SCI_STYLESETFORE, STYLE_CONTROLCHAR, RGB(0xff, 0xff, 0xff));
    /* paréntesis: el compañero en azul y negrita; sin compañero, en rojo */
    SSM(d, SCI_STYLESETFORE, STYLE_BRACELIGHT, prefs.dark ? RGB(0xfc, 0xe9, 0x4f) : RGB(0x00, 0x30, 0xc0));
    SSM(d, SCI_STYLESETBACK, STYLE_BRACELIGHT, prefs.dark ? RGB(0x4a, 0x55, 0x3a) : RGB(0xd8, 0xe6, 0xf8));
    SSM(d, SCI_STYLESETBOLD, STYLE_BRACELIGHT, 1);
    SSM(d, SCI_STYLESETFORE, STYLE_BRACEBAD, RGB(0xff, 0xff, 0xff));
    SSM(d, SCI_STYLESETBACK, STYLE_BRACEBAD, RGB(0xd0, 0x30, 0x30));
    SSM(d, SCI_STYLESETFORE, STYLE_INDENTGUIDE, prefs.dark ? RGB(0x55, 0x57, 0x53) : RGB(0xc8, 0xc8, 0xc8));
    /* lo que no es un estilo: línea del cursor, selección, espacios… */
    SSM(d, SCI_SETCARETLINEBACK, prefs.dark ? RGB(0x38, 0x3f, 0x42) : RGB(0xf1, 0xf4, 0xf8), 0);
    SSM(d, SCI_SETCARETFORE, prefs.dark ? RGB(0xee, 0xee, 0xec) : RGB(0x00, 0x00, 0x00), 0);
    SSM(d, SCI_SETSELBACK, prefs.dark, RGB(0x4a, 0x5d, 0x75));     /* claro: el de siempre */
    SSM(d, SCI_SETADDITIONALSELBACK, prefs.dark ? RGB(0x3d, 0x4f, 0x63) : RGB(0xd4, 0xdd, 0xea), 0);
    SSM(d, SCI_SETWHITESPACEFORE, 1, prefs.dark ? RGB(0x5c, 0x63, 0x66) : RGB(0xb4, 0xb4, 0xb4));
    SSM(d, SCI_SETEDGECOLOUR, prefs.dark ? RGB(0x48, 0x50, 0x52) : RGB(0xe0, 0xdc, 0xd6), 0);
    /* el margen del plegado y sus cajitas */
    {
        static const int folders[] = {
            SC_MARKNUM_FOLDEROPEN, SC_MARKNUM_FOLDER, SC_MARKNUM_FOLDERSUB, SC_MARKNUM_FOLDERTAIL,
            SC_MARKNUM_FOLDEREND, SC_MARKNUM_FOLDEROPENMID, SC_MARKNUM_FOLDERMIDTAIL,
        };
        int  bg = prefs.dark ? RGB(0x25, 0x2a, 0x2b) : RGB(0xf6, 0xf5, 0xf4);
        int  fg = prefs.dark ? RGB(0x88, 0x8a, 0x85) : RGB(0x8a, 0x8a, 0x8a);
        unsigned i;
        SSM(d, SCI_SETFOLDMARGINCOLOUR, 1, bg);
        SSM(d, SCI_SETFOLDMARGINHICOLOUR, 1, bg);
        for (i = 0; i < G_N_ELEMENTS(folders); i++) {
            SSM(d, SCI_MARKERSETFORE, folders[i], prefs.dark ? RGB(0x2e, 0x34, 0x36) : RGB(0xff, 0xff, 0xff));
            SSM(d, SCI_MARKERSETBACK, folders[i], fg);
        }
    }
    /* interlineado: los píxeles de más, mitad arriba y mitad abajo */
    SSM(d, SCI_SETEXTRAASCENT, prefs.line_spacing / 2, 0);
    SSM(d, SCI_SETEXTRADESCENT, prefs.line_spacing - prefs.line_spacing / 2, 0);
    g_free(name);
    pango_font_description_free(fd);
    d->margin_digits = 0;    /* que se vuelva a medir */
    ft_apply_styles(d);
}

/* Ver: ajuste de línea, fin de línea y espacios visibles (los números
 * de línea los maneja la ventana, porque el ancho depende del texto) */
void
doc_apply_view(OwlDoc *d)
{
    /* en archivos grandes, sin ajuste de línea: obligaría a medir todo */
    SSM(d, SCI_SETWRAPMODE, prefs.wrap && !d->large ? SC_WRAP_WORD : SC_WRAP_NONE, 0);
    SSM(d, SCI_SETVIEWEOL, prefs.show_eol, 0);
    SSM(d, SCI_SETVIEWWS, prefs.show_ws ? SCWS_VISIBLEALWAYS : SCWS_INVISIBLE, 0);
    SSM(d, SCI_SETINDENTATIONGUIDES, prefs.indent_guides ? SC_IV_LOOKBOTH : SC_IV_NONE, 0);
    SSM(d, SCI_SETEDGEMODE, prefs.edge_column > 0 ? EDGE_LINE : EDGE_NONE, 0);
    SSM(d, SCI_SETEDGECOLUMN, prefs.edge_column, 0);
    doc_fold_margin(d);
    d->margin_digits = 0;
}

/* El margen del plegado: solo si está prendido y el tipo de archivo tiene
 * bloques (en texto plano y en los archivos grandes no hay lexer). */
void
doc_fold_margin(OwlDoc *d)
{
    gboolean on = prefs.folding && !d->large && d->ft && !g_str_equal(d->ft->id, "text");
    SSM(d, SCI_SETMARGINWIDTHN, 2, on ? 14 : 0);
    if (!on)
        SSM(d, SCI_FOLDALL, SC_FOLDACTION_EXPAND, 0);
}

/* sangría y tabulación de las preferencias, para lo que no dice otra cosa */
void
doc_apply_indent_defaults(OwlDoc *d)
{
    SSM(d, SCI_SETTABWIDTH, prefs.tab_width, 0);
    SSM(d, SCI_SETUSETABS, prefs.indent_tabs, 0);
    SSM(d, SCI_SETINDENT, prefs.indent_tabs ? 0 : prefs.indent_width, 0);
}

OwlDoc *
doc_new(OwlWindow *w)
{
    OwlDoc *d = g_new0(OwlDoc, 1);

    d->win = w;
    d->sci = scintilla_new();
    d->encoding = g_strdup("UTF-8");
    g_object_set_data(G_OBJECT(d->sci), "owl-doc", d);

    SSM(d, SCI_SETCODEPAGE, SC_CP_UTF8, 0);
    SSM(d, SCI_USEPOPUP, SC_POPUP_NEVER, 0);   /* el menú es el nuestro, traducido */
    doc_apply_font(d);

    SSM(d, SCI_SETMARGINTYPEN, 0, SC_MARGIN_NUMBER);
    /* margen de los marcadores (Ctrl+M o un clic acá) */
    SSM(d, SCI_SETMARGINTYPEN, 1, SC_MARGIN_SYMBOL);
    SSM(d, SCI_SETMARGINMASKN, 1, 1 << OWL_MARK);
    SSM(d, SCI_SETMARGINWIDTHN, 1, 14);
    SSM(d, SCI_SETMARGINSENSITIVEN, 1, 1);
    SSM(d, SCI_SETMARGINCURSORN, 1, SC_CURSORARROW);
    SSM(d, SCI_MARKERDEFINE, OWL_MARK, SC_MARK_BOOKMARK);
    SSM(d, SCI_MARKERSETFORE, OWL_MARK, RGB(0x1f, 0x4f, 0x86));
    SSM(d, SCI_MARKERSETBACK, OWL_MARK, RGB(0x5b, 0x9b, 0xd9));
    SSM(d, SCI_MARKERSETBACKSELECTED, OWL_MARK, RGB(0x5b, 0x9b, 0xd9));
    /* margen del plegado (Ver → Plegado de código): las cajitas [-] y [+] */
    SSM(d, SCI_SETMARGINTYPEN, 2, SC_MARGIN_SYMBOL);
    SSM(d, SCI_SETMARGINMASKN, 2, SC_MASK_FOLDERS);
    SSM(d, SCI_SETMARGINSENSITIVEN, 2, 1);
    SSM(d, SCI_SETMARGINCURSORN, 2, SC_CURSORARROW);
    SSM(d, SCI_MARKERDEFINE, SC_MARKNUM_FOLDEROPEN, SC_MARK_BOXMINUS);
    SSM(d, SCI_MARKERDEFINE, SC_MARKNUM_FOLDER, SC_MARK_BOXPLUS);
    SSM(d, SCI_MARKERDEFINE, SC_MARKNUM_FOLDERSUB, SC_MARK_VLINE);
    SSM(d, SCI_MARKERDEFINE, SC_MARKNUM_FOLDERTAIL, SC_MARK_LCORNER);
    SSM(d, SCI_MARKERDEFINE, SC_MARKNUM_FOLDEREND, SC_MARK_BOXPLUSCONNECTED);
    SSM(d, SCI_MARKERDEFINE, SC_MARKNUM_FOLDEROPENMID, SC_MARK_BOXMINUSCONNECTED);
    SSM(d, SCI_MARKERDEFINE, SC_MARKNUM_FOLDERMIDTAIL, SC_MARK_TCORNER);
    SSM(d, SCI_SETAUTOMATICFOLD, SC_AUTOMATICFOLD_SHOW | SC_AUTOMATICFOLD_CLICK | SC_AUTOMATICFOLD_CHANGE, 0);
    SSM(d, SCI_SETFOLDFLAGS, SC_FOLDFLAG_LINEAFTER_CONTRACTED, 0);
    SSM(d, SCI_SETMARGINWIDTHN, 2, 0);
    SSM(d, SCI_SETMARGINLEFT, 0, 3);
    SSM(d, SCI_SETCARETLINEVISIBLE, 1, 0);
    SSM(d, SCI_SETCARETLINEVISIBLEALWAYS, 1, 0);
    SSM(d, SCI_SETSCROLLWIDTH, 1, 0);
    SSM(d, SCI_SETSCROLLWIDTHTRACKING, 1, 0);
    SSM(d, SCI_SETEOLMODE, SC_EOL_LF, 0);
    /* con el ajuste de línea, una flechita marca dónde se partió */
    SSM(d, SCI_SETWRAPVISUALFLAGS, SC_WRAPVISUALFLAG_END, 0);
    SSM(d, SCI_SETWRAPINDENTMODE, SC_WRAPINDENT_SAME, 0);
    doc_apply_view(d);

    /* Varias columnas, como en Geany: rectángulo con Ctrl+arrastrar (en
     * XFCE, Alt+arrastrar mueve la ventana) o con Alt+Mayús+flechas; lo
     * que se escribe va a todas las líneas del rectángulo. */
    SSM(d, SCI_SETRECTANGULARSELECTIONMODIFIER, SCMOD_CTRL, 0);
    SSM(d, SCI_SETADDITIONALSELECTIONTYPING, 1, 0);
    SSM(d, SCI_SETMULTIPASTE, SC_MULTIPASTE_EACH, 0);
    SSM(d, SCI_SETVIRTUALSPACEOPTIONS, SCVS_RECTANGULARSELECTION, 0);

    /* coincidencias de la búsqueda: recuadro amarillo (indicador 8) */
    SSM(d, SCI_INDICSETSTYLE, 8, INDIC_ROUNDBOX);
    SSM(d, SCI_INDICSETFORE, 8, RGB(0xf5, 0xc2, 0x11));
    SSM(d, SCI_INDICSETALPHA, 8, 110);
    SSM(d, SCI_INDICSETOUTLINEALPHA, 8, 220);
    SSM(d, SCI_INDICSETUNDER, 8, 1);
    /* rango de «en la selección»: fondo celeste suave (indicador 9) */
    SSM(d, SCI_INDICSETSTYLE, 9, INDIC_STRAIGHTBOX);
    SSM(d, SCI_INDICSETFORE, 9, RGB(0x4a, 0x90, 0xd9));
    SSM(d, SCI_INDICSETALPHA, 9, 50);
    SSM(d, SCI_INDICSETOUTLINEALPHA, 9, 0);
    SSM(d, SCI_INDICSETUNDER, 9, 1);

    /* Alt+Retroceso deshace en Scintilla: sorprende, como en Geany se quita */
    SSM(d, SCI_CLEARCMDKEY, SCK_BACK | (SCMOD_ALT << 16), 0);
    ft_apply(d, ft_by_id("text"));
    doc_apply_indent_defaults(d);
    /* Ctrl+L es «Ir a la línea», como en Geany (en Scintilla cortaba la línea) */
    SSM(d, SCI_CLEARCMDKEY, 'L' | (SCMOD_CTRL << 16), 0);
    return d;
}

void
doc_free(OwlDoc *d)
{
    backup_doc_forget(d);
    g_free(d->path);
    g_free(d->name);
    g_free(d->dir);
    g_free(d->encoding);
    g_free(d);
}

void
doc_set_path(OwlDoc *d, const char *path)
{
    char *p = g_strdup(path);     /* antes de liberar: path puede ser d->path */
    g_free(d->path);
    g_free(d->name);
    g_free(d->dir);
    d->path = p;
    d->name = util_display_name(p);
    d->dir  = util_display_dir(p);
    d->untitled = 0;
}

/* Cómo está el archivo en el disco: para darse cuenta si otro programa lo
 * cambia o lo borra mientras está abierto. */
static gint64
mtime_ns(const struct stat *st)
{
    return (gint64)st->st_mtim.tv_sec * 1000000000 + st->st_mtim.tv_nsec;
}

void
doc_remember_disk(OwlDoc *d)
{
    struct stat st;
    d->disk_known = d->path && g_stat(d->path, &st) == 0;
    if (d->disk_known) {
        d->disk_ino   = (guint64)st.st_ino;
        d->disk_size  = (guint64)st.st_size;
        d->disk_mtime = mtime_ns(&st);
    }
}

int
doc_disk_state(OwlDoc *d)
{
    struct stat st;
    if (!d->path || !d->disk_known)
        return OWL_DISK_SAME;
    if (g_stat(d->path, &st) != 0)
        return errno == ENOENT ? OWL_DISK_GONE : OWL_DISK_SAME;
    if ((guint64)st.st_ino != d->disk_ino || (guint64)st.st_size != d->disk_size ||
        mtime_ns(&st) != d->disk_mtime)
        return OWL_DISK_CHANGED;
    return OWL_DISK_SAME;
}

gboolean
doc_is_pristine(OwlDoc *d)
{
    return d->path == NULL && !d->modified && SSM(d, SCI_GETLENGTH, 0, 0) == 0;
}

/* la primera línea del texto (para reconocer «#!/bin/sh» o «<?xml») */
static char *
first_line(OwlDoc *d)
{
    sptr_t end = MIN(SSM(d, SCI_GETLINEENDPOSITION, 0, 0), 200);
    struct Sci_TextRangeFull tr;
    char  *buf = g_malloc((gsize)end + 1);
    tr.chrg.cpMin = 0;
    tr.chrg.cpMax = end;
    tr.lpstrText  = buf;
    SSM(d, SCI_GETTEXTRANGEFULL, 0, &tr);
    return buf;
}

/* tipo de archivo y sangría según el nombre y el contenido */
void
doc_detect(OwlDoc *d)
{
    char *fl = first_line(d);
    ft_apply(d, ft_detect(d->path, fl));
    edit_detect_indent(d);
    g_free(fl);
}

gboolean
doc_same_file(OwlDoc *d, const char *path)
{
    struct stat a, b;

    if (!d->path)
        return FALSE;
    if (g_stat(d->path, &a) == 0 && g_stat(path, &b) == 0)
        return a.st_dev == b.st_dev && a.st_ino == b.st_ino;
    return g_strcmp0(d->path, path) == 0;
}

const char *
doc_eol_name(OwlDoc *d)
{
    switch (SSM(d, SCI_GETEOLMODE, 0, 0)) {
    case SC_EOL_CRLF: return "CRLF";
    case SC_EOL_CR:   return "CR";
    default:          return "LF";
    }
}

const char *
doc_encoding_label(OwlDoc *d)
{
    static char buf[64];
    /* «WINDOWS-1252» -> «Windows-1252» */
    if (g_ascii_strncasecmp(d->encoding, "WINDOWS-", 8) == 0)
        g_snprintf(buf, sizeof buf, "Windows-%s%s", d->encoding + 8, d->bom ? " (BOM)" : "");
    else
        g_snprintf(buf, sizeof buf, "%s%s", d->encoding, d->bom ? " (BOM)" : "");
    return buf;
}

/* ¿UTF-8 válido? Como g_utf8_validate, pero aceptando bytes nulos. */
static gboolean
valid_utf8(const char *buf, gsize len)
{
    const char *p = buf, *end = buf + len;

    while (p < end) {
        const char *stop;
        const char *nul = memchr(p, '\0', (gsize)(end - p));
        gsize       seg = nul ? (gsize)(nul - p) : (gsize)(end - p);
        if (seg && !g_utf8_validate(p, (gssize)seg, &stop))
            return FALSE;
        p += seg + 1;
    }
    return TRUE;
}

/* Fin de línea que más aparece. */
static int
detect_eol(const char *buf, gsize len)
{
    gsize i, lf = 0, crlf = 0, cr = 0;

    for (i = 0; i < len; i++) {
        if (buf[i] == '\r') {
            if (i + 1 < len && buf[i + 1] == '\n') {
                crlf++;
                i++;
            } else {
                cr++;
            }
        } else if (buf[i] == '\n') {
            lf++;
        }
    }
    if (crlf > lf && crlf >= cr)
        return SC_EOL_CRLF;
    if (cr > lf && cr > crlf)
        return SC_EOL_CR;
    return SC_EOL_LF;
}

/* Pasa el contenido del archivo a UTF-8. Devuelve el texto (que puede ser
 * el mismo buf) y anota la codificación en el documento. */
static char *
to_utf8(OwlDoc *d, char *buf, gsize len, gsize *out_len)
{
    const char *locale_cs = NULL;
    const char *tries[4];
    int         i, n = 0;

    d->bom = FALSE;
    if (len >= 3 && (guchar)buf[0] == 0xEF && (guchar)buf[1] == 0xBB && (guchar)buf[2] == 0xBF) {
        d->bom = TRUE;
        g_free(d->encoding);
        d->encoding = g_strdup("UTF-8");
        *out_len = len - 3;
        memmove(buf, buf + 3, len - 3);
        buf[len - 3] = '\0';
        return buf;
    }
    if (len >= 2 && (((guchar)buf[0] == 0xFF && (guchar)buf[1] == 0xFE) ||
                     ((guchar)buf[0] == 0xFE && (guchar)buf[1] == 0xFF))) {
        const char *cs = (guchar)buf[0] == 0xFF ? "UTF-16LE" : "UTF-16BE";
        char       *u  = g_convert(buf + 2, (gssize)(len - 2), "UTF-8", cs, NULL, out_len, NULL);
        if (u) {
            d->bom = TRUE;
            g_free(d->encoding);
            d->encoding = g_strdup(cs);
            g_free(buf);
            return u;
        }
    }
    if (valid_utf8(buf, len)) {
        g_free(d->encoding);
        d->encoding = g_strdup("UTF-8");
        *out_len = len;
        return buf;
    }
    /* No es UTF-8: el juego de caracteres del sistema (si no es UTF-8),
     * después Windows-1252 (el Latin-1 de los archivos de Windows, con «€»)
     * y por último ISO-8859-1, que acepta cualquier byte. */
    if (!g_get_charset(&locale_cs) && locale_cs)
        tries[n++] = locale_cs;
    tries[n++] = "WINDOWS-1252";
    tries[n++] = "ISO-8859-1";
    for (i = 0; i < n; i++) {
        char *u = g_convert(buf, (gssize)len, "UTF-8", tries[i], NULL, out_len, NULL);
        if (u) {
            g_free(d->encoding);
            d->encoding = g_strdup(tries[i]);
            g_free(buf);
            return u;
        }
    }
    /* no debería pasar (ISO-8859-1 acepta todo) */
    *out_len = len;
    return buf;
}

/* Lee buf con una codificación elegida a mano (sacando su BOM, si lo
 * tiene). NULL si los bytes no son válidos en esa codificación. */
static char *
forced_utf8(OwlDoc *d, char *buf, gsize len, const char *enc, gboolean bom, gsize *out_len, GError **err)
{
    gsize  skip = 0;
    char  *u;

    if (!g_ascii_strcasecmp(enc, "UTF-8") && len >= 3 && !memcmp(buf, "\xEF\xBB\xBF", 3))
        skip = 3;
    else if (!g_ascii_strcasecmp(enc, "UTF-16LE") && len >= 2 && !memcmp(buf, "\xFF\xFE", 2))
        skip = 2;
    else if (!g_ascii_strcasecmp(enc, "UTF-16BE") && len >= 2 && !memcmp(buf, "\xFE\xFF", 2))
        skip = 2;
    if (!g_ascii_strcasecmp(enc, "UTF-8")) {
        if (!valid_utf8(buf + skip, len - skip)) {
            g_set_error(err, OWL_DOC_ERROR, OWL_DOC_ERROR_ENCODING,
                        _("The file is not valid %s."), enc);
            return NULL;
        }
        u = g_memdup2(buf + skip, len - skip + 1);
        u[len - skip] = '\0';
        *out_len = len - skip;
    } else {
        GError *ce = NULL;
        u = g_convert(buf + skip, (gssize)(len - skip), "UTF-8", enc, NULL, out_len, &ce);
        if (!u) {
            g_set_error(err, OWL_DOC_ERROR, OWL_DOC_ERROR_ENCODING,
                        _("The file is not valid %s."), enc);
            g_error_free(ce);
            return NULL;
        }
    }
    g_free(d->encoding);
    d->encoding = g_strdup(enc);
    d->bom = bom;
    g_free(buf);
    return u;
}

/* ---------------------------------------------------------------------
 * archivos grandes: leer por partes
 * ------------------------------------------------------------------ */

#define CHUNK      ((gsize)4 * 1024 * 1024)
/* lugar libre que se deja al final para editar sin que Scintilla tenga
 * que agrandar (y copiar) el bloque entero */
#define EDIT_SLACK ((gsize)16 * 1024 * 1024)

/* funciones de loader.cxx */
int   owl_loader_add(void *loader, const char *data, ptrdiff_t length);
void *owl_loader_finish(void *loader);
void  owl_loader_release(void *loader);

static OwlProgress progress_cb;
static gpointer    progress_data;

void
doc_set_progress_hook(OwlProgress cb, gpointer data)
{
    progress_cb = cb;
    progress_data = data;
}

/* Cuántos bytes del principio de p son caracteres UTF-8 completos; lo que
 * queda es un carácter cortado por el tramo (se junta con el siguiente).
 * -1 si hay algo que no es UTF-8. Los bytes nulos valen. */
static gssize
utf8_complete(const guchar *p, gsize len, gboolean at_end)
{
    gsize i = 0;

    while (i < len) {
        guchar c = p[i];
        int    need, k;
        if (c < 0x80) {
            i++;
            continue;
        }
        if (c >= 0xC2 && c <= 0xDF)
            need = 1;
        else if (c >= 0xE0 && c <= 0xEF)
            need = 2;
        else if (c >= 0xF0 && c <= 0xF4)
            need = 3;
        else
            return -1;
        for (k = 1; k <= need; k++) {
            if (i + k >= len)
                return at_end ? -1 : (gssize)i;     /* cortado: sigue en el próximo tramo */
            if ((p[i + k] & 0xC0) != 0x80)
                return -1;
        }
        i += (gsize)need + 1;
    }
    return (gssize)i;
}

typedef enum { LOAD_OK, LOAD_NOT_UTF8, LOAD_BAD_BYTES, LOAD_FAILED } LoadResult;

/* Lee fd (desde skip) y lo pasa a un documento nuevo de Scintilla. Con enc
 * NULL, el archivo tiene que ser UTF-8 (si no, LOAD_NOT_UTF8); con enc, se
 * convierte por partes. */
static LoadResult
load_stream(int fd, goffset size, gsize skip, const char *enc, void **out_doc, int *eol, GError **err)
{
    void    *loader;
    guchar  *buf = g_malloc(CHUNK + 8);
    gsize    carry = 0, out_cap = CHUNK * 3 + 16;
    char    *out = enc ? g_malloc(out_cap) : NULL;
    GIConv   cd = (GIConv)-1;
    goffset  done = (goffset)skip;
    gboolean first = TRUE;
    LoadResult res = LOAD_OK;
    gsize    hint = (gsize)size + EDIT_SLACK;

    if (enc) {
        cd = g_iconv_open("UTF-8", enc);
        if (cd == (GIConv)-1) {
            g_set_error(err, G_CONVERT_ERROR, G_CONVERT_ERROR_NO_CONVERSION,
                        _("Conversion from %s is not supported"), enc);
            g_free(buf);
            g_free(out);
            return LOAD_FAILED;
        }
        hint = hint + (gsize)size / 8;        /* los acentos ocupan más en UTF-8 */
    }
    if (lseek(fd, (off_t)skip, SEEK_SET) < 0) {
        g_set_error(err, G_FILE_ERROR, g_file_error_from_errno(errno), "%s", g_strerror(errno));
        res = LOAD_FAILED;
        goto out;
    }
    {
        /* un Scintilla cualquiera sirve para pedir el cargador */
        GtkWidget *tmp = scintilla_new();
        g_object_ref_sink(tmp);
        loader = (void *)scintilla_send_message(SCINTILLA(tmp), SCI_CREATELOADER, hint,
                                                SC_DOCUMENTOPTION_STYLES_NONE);
        gtk_widget_destroy(tmp);
        g_object_unref(tmp);
    }
    if (!loader) {
        g_set_error(err, G_FILE_ERROR, G_FILE_ERROR_NOMEM, "%s", _("Not enough memory"));
        res = LOAD_FAILED;
        goto out;
    }

    for (;;) {
        ssize_t n = read(fd, buf + carry, CHUNK);
        gsize   avail;
        gboolean at_end;
        if (n < 0) {
            if (errno == EINTR)
                continue;
            g_set_error(err, G_FILE_ERROR, g_file_error_from_errno(errno), "%s", g_strerror(errno));
            res = LOAD_FAILED;
            break;
        }
        avail  = carry + (gsize)n;
        at_end = n == 0;
        done  += n;
        if (enc) {
            /* convertir; lo que quede cortado al final pasa al próximo tramo */
            char  *in = (char *)buf, *o = out;
            gsize  inleft = avail, outleft = out_cap;
            gsize  r = g_iconv(cd, &in, &inleft, &o, &outleft);
            if (r == (gsize)-1 && errno == EILSEQ) {
                res = LOAD_BAD_BYTES;
                break;
            }
            if (r == (gsize)-1 && errno == EINVAL && at_end) {
                res = LOAD_BAD_BYTES;
                break;
            }
            if (first)
                *eol = detect_eol(out, (gsize)(o - out));
            if (o > out && owl_loader_add(loader, out, (ptrdiff_t)(o - out)) != SC_STATUS_OK) {
                g_set_error(err, G_FILE_ERROR, G_FILE_ERROR_NOMEM, "%s", _("Not enough memory"));
                res = LOAD_FAILED;
                break;
            }
            carry = inleft;
            memmove(buf, in, carry);
        } else {
            gssize ok = utf8_complete(buf, avail, at_end);
            if (ok < 0) {
                res = LOAD_NOT_UTF8;
                break;
            }
            if (first)
                *eol = detect_eol((const char *)buf, (gsize)ok);
            if (ok > 0 && owl_loader_add(loader, (const char *)buf, ok) != SC_STATUS_OK) {
                g_set_error(err, G_FILE_ERROR, G_FILE_ERROR_NOMEM, "%s", _("Not enough memory"));
                res = LOAD_FAILED;
                break;
            }
            carry = avail - (gsize)ok;
            memmove(buf, buf + ok, carry);
        }
        first = FALSE;
        if (at_end)
            break;
        if (progress_cb && !progress_cb(size > 0 ? (double)done / (double)size : 1.0, progress_data)) {
            g_set_error(err, OWL_DOC_ERROR, OWL_DOC_ERROR_CANCELLED, "%s", _("Cancelled"));
            res = LOAD_FAILED;
            break;
        }
    }
    if (res == LOAD_OK)
        *out_doc = owl_loader_finish(loader);
    else
        owl_loader_release(loader);
out:
    if (cd != (GIConv)-1)
        g_iconv_close(cd);
    g_free(buf);
    g_free(out);
    return res;
}

/* Lee un archivo grande por partes: sin la copia del archivo entero en
 * memoria y sin los bytes de color de Scintilla (≈ la mitad de memoria). */
static gboolean
doc_load_big(OwlDoc *d, const char *path, const char *enc, gboolean bom, GError **err)
{
    int         fd = g_open(path, O_RDONLY, 0);
    struct stat st;
    guchar      head[4] = { 0 };
    ssize_t     hn;
    void       *doc = NULL;
    int         eol = SC_EOL_LF;
    LoadResult  r = LOAD_FAILED;
    const char *used = NULL;
    gboolean    used_bom = FALSE;

    if (fd < 0) {
        g_set_error(err, G_FILE_ERROR, g_file_error_from_errno(errno), "%s", g_strerror(errno));
        return FALSE;
    }
    if (fstat(fd, &st) != 0) {
        g_set_error(err, G_FILE_ERROR, g_file_error_from_errno(errno), "%s", g_strerror(errno));
        close(fd);
        return FALSE;
    }
    hn = read(fd, head, sizeof head);
    if (hn < 0)
        hn = 0;

    if (enc) {
        /* codificación elegida a mano (Volver a leer con esta codificación) */
        gsize skip = 0;
        if (bom && !g_ascii_strcasecmp(enc, "UTF-8") && hn >= 3 && !memcmp(head, "\xEF\xBB\xBF", 3))
            skip = 3;
        else if (bom && g_str_has_prefix(enc, "UTF-16") && hn >= 2)
            skip = 2;
        r = load_stream(fd, st.st_size, skip, g_ascii_strcasecmp(enc, "UTF-8") ? enc : NULL, &doc, &eol, err);
        if (r == LOAD_NOT_UTF8 || r == LOAD_BAD_BYTES)
            g_set_error(err, OWL_DOC_ERROR, OWL_DOC_ERROR_ENCODING, _("The file is not valid %s."), enc);
        used = enc;
        used_bom = bom;
    } else if (hn >= 3 && !memcmp(head, "\xEF\xBB\xBF", 3)) {
        r = load_stream(fd, st.st_size, 3, NULL, &doc, &eol, err);
        used = "UTF-8";
        used_bom = TRUE;
    } else if (hn >= 2 && ((head[0] == 0xFF && head[1] == 0xFE) || (head[0] == 0xFE && head[1] == 0xFF))) {
        used = head[0] == 0xFF ? "UTF-16LE" : "UTF-16BE";
        used_bom = TRUE;
        r = load_stream(fd, st.st_size, 2, used, &doc, &eol, err);
    } else {
        /* UTF-8; si no lo es, el juego del sistema, Windows-1252 e ISO-8859-1 */
        const char *locale_cs = NULL;
        const char *tries[3];
        int         n = 0, i;
        r = load_stream(fd, st.st_size, 0, NULL, &doc, &eol, err);
        used = "UTF-8";
        if (r == LOAD_NOT_UTF8) {
            if (!g_get_charset(&locale_cs) && locale_cs)
                tries[n++] = locale_cs;
            tries[n++] = "WINDOWS-1252";
            tries[n++] = "ISO-8859-1";
            for (i = 0; i < n; i++) {
                r = load_stream(fd, st.st_size, 0, tries[i], &doc, &eol, err);
                used = tries[i];
                if (r != LOAD_BAD_BYTES)
                    break;
            }
        }
    }
    close(fd);
    if (r != LOAD_OK) {
        if (err && !*err)
            g_set_error(err, OWL_DOC_ERROR, OWL_DOC_ERROR_ENCODING, _("The file is not valid %s."), used);
        return FALSE;
    }

    /* el documento nuevo reemplaza al de la pestaña (y el viejo se libera) */
    SSM(d, SCI_SETDOCPOINTER, 0, doc);
    SSM(d, SCI_RELEASEDOCUMENT, 0, doc);
    d->large = TRUE;
    /* lo que es de cada documento (no de la vista) hay que ponerlo de nuevo */
    SSM(d, SCI_SETCODEPAGE, SC_CP_UTF8, 0);
    SSM(d, SCI_SETTABWIDTH, prefs.tab_width, 0);
    SSM(d, SCI_SETEOLMODE, eol, 0);
    SSM(d, SCI_SETUNDOCOLLECTION, 1, 0);
    SSM(d, SCI_EMPTYUNDOBUFFER, 0, 0);
    SSM(d, SCI_SETSAVEPOINT, 0, 0);
    SSM(d, SCI_GOTOPOS, 0, 0);
    g_free(d->encoding);
    d->encoding = g_strdup(used);
    d->bom = used_bom;
    doc_set_path(d, path);
    d->modified = FALSE;
    d->meta_changed = FALSE;
    d->readonly = access(d->path, W_OK) != 0;
    ft_apply(d, ft_by_id("text"));
    doc_apply_view(d);
    edit_detect_indent(d);
    doc_remember_disk(d);
    backup_doc_reset(d);
    return TRUE;
}

/* Carga el archivo. Con keep_undo (Recargar), el cambio se puede deshacer.
 * Con enc, se lee con esa codificación en vez de adivinarla. */
gboolean
doc_load_as(OwlDoc *d, const char *path, gboolean keep_undo, const char *enc, gboolean bom, GError **err)
{
    char  *buf, *text;
    gsize  len, tlen;
    int    line = 0, first = 0;
    struct stat st;

    /* los grandes, por partes (Recargar no se puede deshacer ahí: el
     * historial ocuparía otro tanto de memoria) */
    if (g_stat(path, &st) == 0 && S_ISREG(st.st_mode) && st.st_size >= OWL_LARGE_FILE)
        return doc_load_big(d, path, enc, bom, err);
    if (!g_file_get_contents(path, &buf, &len, err))
        return FALSE;
    if (d->large) {
        /* era grande y ya no: un documento común otra vez (con colores) */
        void *nd = (void *)SSM(d, SCI_CREATEDOCUMENT, 0, SC_DOCUMENTOPTION_DEFAULT);
        SSM(d, SCI_SETDOCPOINTER, 0, nd);
        SSM(d, SCI_RELEASEDOCUMENT, 0, nd);
        SSM(d, SCI_SETCODEPAGE, SC_CP_UTF8, 0);
        SSM(d, SCI_SETTABWIDTH, prefs.tab_width, 0);
        d->large = FALSE;
        keep_undo = FALSE;
    }
    if (enc) {
        text = forced_utf8(d, buf, len, enc, bom, &tlen, err);
        if (!text) {
            g_free(buf);
            return FALSE;
        }
    } else {
        text = to_utf8(d, buf, len, &tlen);
    }

    if (keep_undo) {
        line  = (int)SSM(d, SCI_LINEFROMPOSITION, SSM(d, SCI_GETCURRENTPOS, 0, 0), 0);
        first = (int)SSM(d, SCI_GETFIRSTVISIBLELINE, 0, 0);
        SSM(d, SCI_BEGINUNDOACTION, 0, 0);
    } else {
        SSM(d, SCI_SETUNDOCOLLECTION, 0, 0);
    }
    SSM(d, SCI_CLEARALL, 0, 0);
    SSM(d, SCI_APPENDTEXT, tlen, text);
    if (keep_undo) {
        SSM(d, SCI_ENDUNDOACTION, 0, 0);
        SSM(d, SCI_GOTOLINE, MIN(line, (int)SSM(d, SCI_GETLINECOUNT, 0, 0) - 1), 0);
        SSM(d, SCI_SETFIRSTVISIBLELINE, first, 0);
    } else {
        SSM(d, SCI_SETUNDOCOLLECTION, 1, 0);
        SSM(d, SCI_EMPTYUNDOBUFFER, 0, 0);
        SSM(d, SCI_GOTOPOS, 0, 0);
    }
    SSM(d, SCI_SETEOLMODE, detect_eol(text, tlen), 0);
    SSM(d, SCI_SETSAVEPOINT, 0, 0);
    g_free(text);

    doc_set_path(d, path);
    d->modified = FALSE;
    d->meta_changed = FALSE;
    d->readonly = access(d->path, W_OK) != 0;   /* path puede ser el d->path viejo, ya liberado */
    if (!keep_undo)
        doc_detect(d);
    doc_remember_disk(d);
    backup_doc_reset(d);
    return TRUE;
}

gboolean
doc_load(OwlDoc *d, const char *path, gboolean keep_undo, GError **err)
{
    return doc_load_as(d, path, keep_undo, NULL, FALSE, err);
}

/* Guarda en path (que puede ser otro, con «Guardar como»). Al guardar no
 * se pierde el historial de deshacer: solo se marca el punto de guardado. */
/* Escribe el texto de Scintilla tal cual (UTF-8) o convertido por partes
 * con iconv, sin armar otra copia entera en memoria. */
typedef struct {
    const char *text;
    gsize       len;
    const char *bom;
    gsize       bom_len;
    const char *enc;        /* NULL: UTF-8 */
} SaveJob;

static gboolean
write_doc(int fd, gpointer p, GError **err)
{
    SaveJob *j = p;
    GIConv   cd;
    char    *in, *out;
    gsize    inleft, out_cap = 4 * 1024 * 1024;
    gboolean ok = TRUE;

    if (j->bom_len && !util_write_all(fd, j->bom, j->bom_len))
        return FALSE;
    if (!j->enc)
        return util_write_all(fd, j->text, j->len);

    cd = g_iconv_open(j->enc, "UTF-8");
    if (cd == (GIConv)-1) {
        g_set_error(err, OWL_DOC_ERROR, OWL_DOC_ERROR_ENCODING,
                    _("Conversion to %s is not supported"), j->enc);
        return FALSE;
    }
    in = (char *)j->text;
    inleft = j->len;
    out = g_malloc(out_cap);
    while (ok && inleft > 0) {
        char  *o = out;
        gsize  outleft = out_cap;
        gsize  r = g_iconv(cd, &in, &inleft, &o, &outleft);
        if (o > out && !util_write_all(fd, out, (gsize)(o - out)))
            ok = FALSE;
        else if (r == (gsize)-1 && errno != E2BIG) {
            /* un carácter que no existe en esa codificación */
            g_set_error(err, OWL_DOC_ERROR, OWL_DOC_ERROR_ENCODING,
                        _("Some characters cannot be written in %s"), j->enc);
            ok = FALSE;
        }
    }
    g_free(out);
    g_iconv_close(cd);
    return ok;
}

/* Guarda en path (que puede ser otro, con «Guardar como»). Al guardar no
 * se pierde el historial de deshacer: solo se marca el punto de guardado. */
gboolean
doc_save(OwlDoc *d, const char *path, GError **err)
{
    SaveJob j = { 0 };
    gboolean ok;

    j.len  = (gsize)SSM(d, SCI_GETLENGTH, 0, 0);
    j.text = (const char *)SSM(d, SCI_GETCHARACTERPOINTER, 0, 0);
    if (g_ascii_strcasecmp(d->encoding, "UTF-8") != 0)
        j.enc = d->encoding;
    if (d->bom) {
        if (!g_ascii_strcasecmp(d->encoding, "UTF-16LE")) { j.bom = "\xFF\xFE"; j.bom_len = 2; }
        else if (!g_ascii_strcasecmp(d->encoding, "UTF-16BE")) { j.bom = "\xFE\xFF"; j.bom_len = 2; }
        else { j.bom = "\xEF\xBB\xBF"; j.bom_len = 3; }
    }
    ok = util_write_atomic_with(path, write_doc, &j, err);
    if (!ok)
        return FALSE;

    if (g_strcmp0(path, d->path) != 0) {
        doc_set_path(d, path);
        /* «sin título» guardado como «algo.py»: ahora sí se sabe el tipo */
        if (!d->ft || g_str_equal(d->ft->id, "text"))
            doc_detect(d);
    }
    d->meta_changed = FALSE;
    /* antes del punto de guardado: el aviso de Scintilla borra la copia */
    doc_remember_disk(d);
    SSM(d, SCI_SETSAVEPOINT, 0, 0);
    d->modified = FALSE;
    d->readonly = FALSE;
    backup_doc_reset(d);
    return TRUE;
}
