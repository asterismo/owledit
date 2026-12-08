/* overview.c - OwlEdit: franja con marcas al lado de la barra de
 * desplazamiento
 *
 * Una columna angosta a la derecha del texto, del alto de la barra de
 * desplazamiento de Scintilla: cada coincidencia de la búsqueda deja una
 * marca naranja, cada marcador una azul y la línea del cursor una gris.
 * Un clic lleva a esa altura del archivo.
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 *
 * Este programa es software libre: podés redistribuirlo y/o modificarlo
 * bajo los términos de la Licencia Pública General GNU publicada por la
 * Free Software Foundation, versión 3 o (a tu elección) cualquier
 * versión posterior. Se distribuye SIN NINGUNA GARANTÍA. Ver COPYING.
 */
#include "owledit.h"

#define STRIP_WIDTH 10
#define IND_FIND    8

/* la barra vertical de Scintilla (es un hijo interno del widget) */
static void
find_vscroll(GtkWidget *child, gpointer data)
{
    GtkWidget **out = data;
    if (GTK_IS_VSCROLLBAR(child))
        *out = child;
}

/* Dónde está el riel de la barra (sin las flechas), en coordenadas de la
 * franja: así las marcas quedan a la misma altura que la barra. */
static void
track_bounds(OwlDoc *d, int height, int *top, int *bottom)
{
    GtkWidget *vs = NULL;
    gint       stepper = 0, trough = 0;
    gboolean   back = TRUE, fwd = TRUE, sec_back = FALSE, sec_fwd = FALSE;

    *top = 0;
    *bottom = height;
    gtk_container_forall(GTK_CONTAINER(d->sci), find_vscroll, &vs);
    if (!vs || !gtk_widget_get_visible(vs))
        return;
    gtk_widget_style_get(vs, "stepper-size", &stepper, "trough-border", &trough,
                         "has-backward-stepper", &back, "has-forward-stepper", &fwd,
                         "has-secondary-backward-stepper", &sec_back,
                         "has-secondary-forward-stepper", &sec_fwd, NULL);
    {
        /* con ventana propia, la barra está en coordenadas de Scintilla */
        int base = gtk_widget_get_has_window(d->sci) ? 0 : d->sci->allocation.y;
        *top = vs->allocation.y - base + trough
               + stepper * ((back ? 1 : 0) + (sec_fwd ? 1 : 0));
        *bottom = vs->allocation.y - base + vs->allocation.height - trough
                  - stepper * ((fwd ? 1 : 0) + (sec_back ? 1 : 0));
    }
    if (*bottom <= *top + 4) {
        *top = 0;
        *bottom = height;
    }
}

/* líneas en pantalla de todo el documento (con el ajuste de línea, una
 * línea larga ocupa varias) */
static sptr_t
display_lines(OwlDoc *d)
{
    sptr_t n = SSM(d, SCI_GETLINECOUNT, 0, 0);
    return SSM(d, SCI_VISIBLEFROMDOCLINE, n - 1, 0) + SSM(d, SCI_WRAPCOUNT, n - 1, 0);
}

static int
y_of_line(OwlDoc *d, sptr_t line, sptr_t total, int top, int bottom)
{
    double f = (double)SSM(d, SCI_VISIBLEFROMDOCLINE, line, 0) / (double)MAX(total, 1);
    return top + (int)(f * (bottom - top - 2));
}

static gboolean
on_expose(GtkWidget *wid, GdkEventExpose *ev, OwlDoc *d)
{
    cairo_t *cr = gdk_cairo_create(wid->window);
    int      w = wid->allocation.width, h = wid->allocation.height, top, bottom;
    int      last_y = -10;
    sptr_t   total = display_lines(d), len = SSM(d, SCI_GETLENGTH, 0, 0), pos, line;

    track_bounds(d, h, &top, &bottom);
    /* fondo, como el riel de la barra; un filo a la izquierda */
    cairo_set_source_rgb(cr, 0.93, 0.93, 0.92);
    cairo_rectangle(cr, 0, 0, w, h);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, 0.75, 0.75, 0.74);
    cairo_rectangle(cr, 0, 0, 1, h);
    cairo_fill(cr);

    /* coincidencias: los tramos del indicador de búsqueda */
    cairo_set_source_rgb(cr, 0.93, 0.56, 0.05);
    pos = 0;
    while (pos < len) {
        sptr_t end;
        if (SSM(d, SCI_INDICATORVALUEAT, IND_FIND, pos)) {
            int y = y_of_line(d, SSM(d, SCI_LINEFROMPOSITION, pos, 0), total, top, bottom);
            if (y != last_y) {           /* una sola marca por fila de píxeles */
                cairo_rectangle(cr, 2, y, w - 3, 2);
                last_y = y;
            }
        }
        end = SSM(d, SCI_INDICATOREND, IND_FIND, pos);
        if (end <= pos)
            break;
        pos = end;
    }
    cairo_fill(cr);

    /* marcadores (Ctrl+M) */
    cairo_set_source_rgb(cr, 0.12, 0.40, 0.75);
    line = -1;
    while ((line = SSM(d, SCI_MARKERNEXT, line + 1, 1 << OWL_MARK)) >= 0) {
        int y = y_of_line(d, line, total, top, bottom);
        cairo_rectangle(cr, 2, y - 1, w - 3, 3);
    }
    cairo_fill(cr);

    /* la línea del cursor */
    cairo_set_source_rgb(cr, 0.25, 0.25, 0.25);
    line = SSM(d, SCI_LINEFROMPOSITION, SSM(d, SCI_GETCURRENTPOS, 0, 0), 0);
    cairo_rectangle(cr, 1, y_of_line(d, line, total, top, bottom), w - 1, 1);
    cairo_fill(cr);

    cairo_destroy(cr);
    return TRUE;
}

/* clic: a esa altura del archivo (la línea queda en el medio) */
static gboolean
on_press(GtkWidget *wid, GdkEventButton *ev, OwlDoc *d)
{
    int    top, bottom;
    sptr_t total = display_lines(d), vis, line;
    double f;

    if (ev->button != 1)
        return FALSE;
    track_bounds(d, wid->allocation.height, &top, &bottom);
    f = ((double)ev->y - top) / MAX(1, bottom - top);
    f = CLAMP(f, 0.0, 1.0);
    vis = (sptr_t)(f * (double)total);
    line = SSM(d, SCI_DOCLINEFROMVISIBLE, vis, 0);
    SSM(d, SCI_GOTOLINE, line, 0);
    SSM(d, SCI_SETFIRSTVISIBLELINE, MAX(0, vis - SSM(d, SCI_LINESONSCREEN, 0, 0) / 2), 0);
    gtk_widget_grab_focus(d->sci);
    return TRUE;
}

GtkWidget *
overview_new(OwlDoc *d)
{
    GtkWidget *da = gtk_drawing_area_new();
    gtk_widget_set_size_request(da, STRIP_WIDTH, -1);
    gtk_widget_add_events(da, GDK_BUTTON_PRESS_MASK);
    gtk_widget_set_tooltip_text(da, _("Search matches (orange), markers (blue) and the cursor line. "
                                      "Click to go there."));
    g_signal_connect(da, "expose-event", G_CALLBACK(on_expose), d);
    g_signal_connect(da, "button-press-event", G_CALLBACK(on_press), d);
    return da;
}

void
overview_update(OwlDoc *d)
{
    if (d->overview && gtk_widget_get_visible(d->overview))
        gtk_widget_queue_draw(d->overview);
}
