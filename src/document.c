/* document.c - OwlEdit: un documento (Scintilla), abrir y guardar
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 *
 * Este programa es software libre: podés redistribuirlo y/o modificarlo
 * bajo los términos de la Licencia Pública General GNU publicada por la
 * Free Software Foundation, versión 3 o (a tu elección) cualquier
 * versión posterior. Se distribuye SIN NINGUNA GARANTÍA. Ver COPYING.
 */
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
    SSM(d, SCI_STYLESETFORE, STYLE_DEFAULT, RGB(0x1c, 0x1c, 0x1c));
    SSM(d, SCI_STYLESETBACK, STYLE_DEFAULT, RGB(0xff, 0xff, 0xff));
    SSM(d, SCI_STYLECLEARALL, 0, 0);
    /* números de línea en gris, al estilo de Geany con Clearlooks */
    SSM(d, SCI_STYLESETFORE, STYLE_LINENUMBER, RGB(0x6a, 0x6a, 0x6a));
    SSM(d, SCI_STYLESETBACK, STYLE_LINENUMBER, RGB(0xed, 0xec, 0xeb));
    SSM(d, SCI_STYLESETFORE, STYLE_CONTROLCHAR, RGB(0xff, 0xff, 0xff));
    /* paréntesis: el compañero en azul y negrita; sin compañero, en rojo */
    SSM(d, SCI_STYLESETFORE, STYLE_BRACELIGHT, RGB(0x00, 0x30, 0xc0));
    SSM(d, SCI_STYLESETBACK, STYLE_BRACELIGHT, RGB(0xd8, 0xe6, 0xf8));
    SSM(d, SCI_STYLESETBOLD, STYLE_BRACELIGHT, 1);
    SSM(d, SCI_STYLESETFORE, STYLE_BRACEBAD, RGB(0xff, 0xff, 0xff));
    SSM(d, SCI_STYLESETBACK, STYLE_BRACEBAD, RGB(0xd0, 0x30, 0x30));
    SSM(d, SCI_STYLESETFORE, STYLE_INDENTGUIDE, RGB(0xc8, 0xc8, 0xc8));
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
    SSM(d, SCI_SETWRAPMODE, prefs.wrap ? SC_WRAP_WORD : SC_WRAP_NONE, 0);
    SSM(d, SCI_SETVIEWEOL, prefs.show_eol, 0);
    SSM(d, SCI_SETVIEWWS, prefs.show_ws ? SCWS_VISIBLEALWAYS : SCWS_INVISIBLE, 0);
    SSM(d, SCI_SETINDENTATIONGUIDES, prefs.indent_guides ? SC_IV_LOOKBOTH : SC_IV_NONE, 0);
    d->margin_digits = 0;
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
    SSM(d, SCI_SETMARGINWIDTHN, 2, 0);
    SSM(d, SCI_SETMARGINLEFT, 0, 3);
    SSM(d, SCI_SETCARETLINEVISIBLE, 1, 0);
    SSM(d, SCI_SETCARETLINEVISIBLEALWAYS, 1, 0);
    SSM(d, SCI_SETCARETLINEBACK, RGB(0xf1, 0xf4, 0xf8), 0);
    SSM(d, SCI_SETSCROLLWIDTH, 1, 0);
    SSM(d, SCI_SETSCROLLWIDTHTRACKING, 1, 0);
    SSM(d, SCI_SETTABWIDTH, 4, 0);
    SSM(d, SCI_SETEOLMODE, SC_EOL_LF, 0);
    /* con el ajuste de línea, una flechita marca dónde se partió */
    SSM(d, SCI_SETWRAPVISUALFLAGS, SC_WRAPVISUALFLAG_END, 0);
    SSM(d, SCI_SETWRAPINDENTMODE, SC_WRAPINDENT_SAME, 0);
    SSM(d, SCI_SETWHITESPACEFORE, 1, RGB(0xb4, 0xb4, 0xb4));
    doc_apply_view(d);

    /* Varias columnas, como en Geany: rectángulo con Ctrl+arrastrar (en
     * XFCE, Alt+arrastrar mueve la ventana) o con Alt+Mayús+flechas; lo
     * que se escribe va a todas las líneas del rectángulo. */
    SSM(d, SCI_SETRECTANGULARSELECTIONMODIFIER, SCMOD_CTRL, 0);
    SSM(d, SCI_SETADDITIONALSELECTIONTYPING, 1, 0);
    SSM(d, SCI_SETMULTIPASTE, SC_MULTIPASTE_EACH, 0);
    SSM(d, SCI_SETVIRTUALSPACEOPTIONS, SCVS_RECTANGULARSELECTION, 0);
    SSM(d, SCI_SETADDITIONALSELBACK, RGB(0xd4, 0xdd, 0xea), 0);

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
    SSM(d, SCI_SETUSETABS, 1, 0);
    /* Ctrl+L es «Ir a la línea», como en Geany (en Scintilla cortaba la línea) */
    SSM(d, SCI_CLEARCMDKEY, 'L' | (SCMOD_CTRL << 16), 0);
    return d;
}

void
doc_free(OwlDoc *d)
{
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

/* Carga el archivo. Con keep_undo (Recargar), el cambio se puede deshacer.
 * Con enc, se lee con esa codificación en vez de adivinarla. */
gboolean
doc_load_as(OwlDoc *d, const char *path, gboolean keep_undo, const char *enc, gboolean bom, GError **err)
{
    char  *buf, *text;
    gsize  len, tlen;
    int    line = 0, first = 0;

    if (!g_file_get_contents(path, &buf, &len, err))
        return FALSE;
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
    return TRUE;
}

gboolean
doc_load(OwlDoc *d, const char *path, gboolean keep_undo, GError **err)
{
    return doc_load_as(d, path, keep_undo, NULL, FALSE, err);
}

/* Guarda en path (que puede ser otro, con «Guardar como»). Al guardar no
 * se pierde el historial de deshacer: solo se marca el punto de guardado. */
gboolean
doc_save(OwlDoc *d, const char *path, GError **err)
{
    gsize       len  = (gsize)SSM(d, SCI_GETLENGTH, 0, 0);
    const char *text = (const char *)SSM(d, SCI_GETCHARACTERPOINTER, 0, 0);
    char       *conv = NULL, *data;
    gsize       clen = len;
    gboolean    ok;

    if (g_ascii_strcasecmp(d->encoding, "UTF-8") != 0) {
        GError *ce = NULL;
        conv = g_convert(text, (gssize)len, d->encoding, "UTF-8", NULL, &clen, &ce);
        if (!conv) {
            g_set_error(err, OWL_DOC_ERROR, OWL_DOC_ERROR_ENCODING, "%s", ce->message);
            g_error_free(ce);
            return FALSE;
        }
        text = conv;
    }
    if (d->bom) {
        static const char bom8[]  = "\xEF\xBB\xBF";
        static const char bomle[] = "\xFF\xFE";
        static const char bombe[] = "\xFE\xFF";
        const char *bom = bom8;
        gsize       bl  = 3;
        if (!g_ascii_strcasecmp(d->encoding, "UTF-16LE")) { bom = bomle; bl = 2; }
        if (!g_ascii_strcasecmp(d->encoding, "UTF-16BE")) { bom = bombe; bl = 2; }
        data = g_malloc(clen + bl);
        memcpy(data, bom, bl);
        memcpy(data + bl, text, clen);
        ok = util_write_atomic(path, data, clen + bl, err);
        g_free(data);
    } else {
        ok = util_write_atomic(path, text, clen, err);
    }
    g_free(conv);
    if (!ok)
        return FALSE;

    if (g_strcmp0(path, d->path) != 0) {
        doc_set_path(d, path);
        /* «sin título» guardado como «algo.py»: ahora sí se sabe el tipo */
        if (!d->ft || g_str_equal(d->ft->id, "text"))
            doc_detect(d);
    }
    d->meta_changed = FALSE;
    SSM(d, SCI_SETSAVEPOINT, 0, 0);
    d->modified = FALSE;
    d->readonly = FALSE;
    return TRUE;
}
