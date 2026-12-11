/* single.c - OwlEdit: una sola ventana; los archivos nuevos van como pestañas
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 *
 * Este programa es software libre: podés redistribuirlo y/o modificarlo
 * bajo los términos de la Licencia Pública General GNU publicada por la
 * Free Software Foundation, versión 3 o (a tu elección) cualquier
 * versión posterior. Se distribuye SIN NINGUNA GARANTÍA. Ver COPYING.
 *
 * El primer OwlEdit de cada pantalla (DISPLAY) escucha en un socket Unix:
 *   $XDG_RUNTIME_DIR/owledit/owledit-<pantalla>.sock
 *   (o ~/.cache/owledit/ si no hay XDG_RUNTIME_DIR)
 * Los siguientes se conectan, le mandan las rutas absolutas de los
 * archivos y terminan; el primero los abre como pestañas y se pone al
 * frente. Mensaje: "OWLEDIT1\0", opcionalmente "startup=<id>\0", y cada
 * ruta seguida de "\0".
 *
 * Si el socket quedó de un OwlEdit que se colgó, nadie contesta: se borra
 * y este pasa a ser el primero. Un archivo «lock» con flock() evita que
 * dos que arrancan juntos se crean los dos el primero.
 *
 * «owledit --new-window» no usa nada de esto: abre su propia ventana. */
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <glib/gstdio.h>
#include <gdk/gdkx.h>
#include "owledit.h"

#define MAGIC "OWLEDIT1"

static char *sock_path;
static int   listen_fd = -1;

static char *
socket_dir(void)
{
    const char *run = g_getenv("XDG_RUNTIME_DIR");
    char       *dir;
    if (run && *run && g_file_test(run, G_FILE_TEST_IS_DIR))
        dir = g_build_filename(run, "owledit", NULL);
    else
        dir = g_build_filename(g_get_user_cache_dir(), "owledit", NULL);
    g_mkdir_with_parents(dir, 0700);
    return dir;
}

/* «:0.0» → «_0.0»: un socket por pantalla */
static char *
display_name(void)
{
    const char *d = gdk_display_get_name(gdk_display_get_default());
    char       *s = g_strdup(d && *d ? d : "default"), *p;
    for (p = s; *p; p++)
        if (*p == '/' || *p == ':')
            *p = '_';
    return s;
}

static int
connect_to(const char *path)
{
    struct sockaddr_un a;
    int                fd;

    if (strlen(path) >= sizeof a.sun_path)
        return -1;
    fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0)
        return -1;
    memset(&a, 0, sizeof a);
    a.sun_family = AF_UNIX;
    strcpy(a.sun_path, path);
    if (connect(fd, (struct sockaddr *)&a, sizeof a) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static gboolean
send_files(int fd, int argc, char **argv)
{
    GString    *m = g_string_new(NULL);
    const char *startup = g_getenv("DESKTOP_STARTUP_ID");
    gboolean    only_files = FALSE, ok;
    int         i;

    g_string_append_len(m, MAGIC, strlen(MAGIC) + 1);
    if (startup && *startup)
        g_string_append_printf(m, "startup=%s%c", startup, 0);
    for (i = 1; i < argc; i++) {
        char *abs;
        if (!only_files && g_str_equal(argv[i], "--")) {
            only_files = TRUE;
            continue;
        }
        if (!only_files && argv[i][0] == '-')
            continue;    /* opciones como -n ya se miraron */
        /* relativo a la carpeta de este, no a la del primero */
        abs = g_canonicalize_filename(argv[i], NULL);
        g_string_append_len(m, abs, strlen(abs) + 1);
        g_free(abs);
    }
    ok = util_write_all(fd, m->str, m->len);
    g_string_free(m, TRUE);
    return ok;
}

/* ---- el primero: recibe ---------------------------------------------- */

typedef struct {
    OwlWindow *w;
    GString   *buf;
} Client;

static void
handle_message(OwlWindow *w, const char *data, gsize len)
{
    const char *p = data, *end = data + len;
    char       *startup = NULL;
    OwlDoc     *first = NULL;

    if (len < strlen(MAGIC) + 1 || strcmp(p, MAGIC) != 0)
        return;
    p += strlen(MAGIC) + 1;
    while (p < end) {
        gsize n = strnlen(p, end - p);
        if (p + n >= end)
            break;      /* sin el \0 final: cortado, se ignora */
        if (g_str_has_prefix(p, "startup=")) {
            g_free(startup);
            startup = g_strdup(p + 8);
        } else if (*p == '/') {
            OwlDoc *d = owl_window_open(w, p, TRUE);
            if (d && !first)
                first = d;
        }
        p += n + 1;
    }
    if (first) {
        gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook),
            gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), first->page));
        gtk_widget_grab_focus(first->sci);
    }
    /* al frente: con el id de arranque del menú, o con la hora del servidor X
     * (si no, XFCE solo hace titilar la ventana en el panel) */
    if (startup)
        gtk_window_set_startup_id(GTK_WINDOW(w->win), startup);
    else
        gtk_window_present_with_time(GTK_WINDOW(w->win),
                                     gdk_x11_get_server_time(w->win->window));
    g_free(startup);
}

static gboolean
on_client(GIOChannel *ch, GIOCondition cond, gpointer data)
{
    Client *c = data;
    char    buf[4096];
    ssize_t n = 0;
    int     fd = g_io_channel_unix_get_fd(ch);

    if (cond & G_IO_IN) {
        n = read(fd, buf, sizeof buf);
        if (n > 0) {
            g_string_append_len(c->buf, buf, n);
            if (c->buf->len < 1024 * 1024)
                return TRUE;    /* sigue: hasta que el otro cierre */
        } else if (n < 0 && (errno == EINTR || errno == EAGAIN)) {
            return TRUE;
        }
    }
    /* terminó de mandar (o algo salió mal) */
    handle_message(c->w, c->buf->str, c->buf->len);
    g_string_free(c->buf, TRUE);
    g_free(c);
    close(fd);
    return FALSE;
}

static gboolean
on_accept(GIOChannel *ch, GIOCondition cond, gpointer data)
{
    int         fd = accept(listen_fd, NULL, NULL);
    GIOChannel *cc;
    Client     *c;

    if (fd < 0)
        return TRUE;
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
    fcntl(fd, F_SETFD, FD_CLOEXEC);
    c = g_new0(Client, 1);
    c->w = data;
    c->buf = g_string_new(NULL);
    cc = g_io_channel_unix_new(fd);
    g_io_add_watch(cc, G_IO_IN | G_IO_HUP | G_IO_ERR, on_client, c);
    g_io_channel_unref(cc);
    return TRUE;
}

/* ---- arranque -------------------------------------------------------- */

/* TRUE: había otro OwlEdit y ya le pasamos los archivos (este termina). */
gboolean
single_forward(int argc, char **argv)
{
    char   *dir = socket_dir(), *disp = display_name(), *name, *lock;
    int     lock_fd, fd;
    gboolean done = FALSE;

    name = g_strdup_printf("owledit-%s.sock", disp);
    sock_path = g_build_filename(dir, name, NULL);
    lock = g_strdup_printf("%s.lock", sock_path);
    g_free(name);
    g_free(disp);
    g_free(dir);

    lock_fd = g_open(lock, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (lock_fd >= 0)
        flock(lock_fd, LOCK_EX);    /* si otro está arrancando, se espera */

    fd = connect_to(sock_path);
    if (fd >= 0) {
        done = send_files(fd, argc, argv);
        close(fd);
    }
    if (!done) {
        /* somos el primero: el socket viejo (de uno que se colgó) se borra */
        struct sockaddr_un a;
        g_unlink(sock_path);
        listen_fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
        memset(&a, 0, sizeof a);
        a.sun_family = AF_UNIX;
        if (listen_fd >= 0 && strlen(sock_path) < sizeof a.sun_path) {
            strcpy(a.sun_path, sock_path);
            if (bind(listen_fd, (struct sockaddr *)&a, sizeof a) != 0 || listen(listen_fd, 8) != 0) {
                close(listen_fd);
                listen_fd = -1;
            }
        } else if (listen_fd >= 0) {
            close(listen_fd);
            listen_fd = -1;
        }
    }
    if (lock_fd >= 0)
        close(lock_fd);    /* suelta el bloqueo */
    g_free(lock);
    return done;
}

/* Con la ventana ya armada, empezar a atender a los que vengan después. */
void
single_listen(OwlWindow *w)
{
    GIOChannel *ch;
    if (listen_fd < 0)
        return;
    ch = g_io_channel_unix_new(listen_fd);
    g_io_add_watch(ch, G_IO_IN, on_accept, w);
    g_io_channel_unref(ch);
}

/* Al salir: que el próximo OwlEdit sea el primero. */
void
single_end(void)
{
    if (listen_fd >= 0) {
        close(listen_fd);
        listen_fd = -1;
        if (sock_path)
            g_unlink(sock_path);
    }
}
