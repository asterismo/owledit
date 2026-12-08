/* util.c - OwlEdit: guardado atómico y nombres para mostrar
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
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <glib/gstdio.h>
#include "owledit.h"

static gboolean
write_all(int fd, const char *data, gsize len)
{
    while (len > 0) {
        ssize_t n = write(fd, data, len > 1048576 ? 1048576 : len);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            return FALSE;
        }
        data += n;
        len  -= (gsize)n;
    }
    return TRUE;
}

static void
set_errno_error(GError **err, int e, const char *what, const char *path)
{
    char *disp = g_filename_display_name(path);
    g_set_error(err, G_FILE_ERROR, g_file_error_from_errno(e),
                "%s «%s»: %s", what, disp, g_strerror(e));
    g_free(disp);
}

/* Escribe directo sobre el archivo (cuando no se puede hacer un temporal
 * al lado, o para no romper enlaces duros). */
static gboolean
write_in_place(const char *path, const char *data, gsize len, GError **err)
{
    int fd = g_open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0) {
        set_errno_error(err, errno, _("Could not write"), path);
        return FALSE;
    }
    if (!write_all(fd, data, len) || fsync(fd) != 0) {
        int e = errno;
        close(fd);
        set_errno_error(err, e, _("Could not write"), path);
        return FALSE;
    }
    if (close(fd) != 0) {
        set_errno_error(err, errno, _("Could not write"), path);
        return FALSE;
    }
    return TRUE;
}

/* Guarda sin riesgo: se escribe un temporal en la misma carpeta, se
 * fuerza al disco (fsync), se le ponen los permisos del original y recién
 * ahí se renombra encima. Si se corta la luz a mitad de camino, queda el
 * archivo viejo entero o el nuevo entero, nunca uno a medias. */
gboolean
util_write_atomic(const char *path, const char *data, gsize len, GError **err)
{
    char        real[PATH_MAX];
    const char *target = path;
    struct stat st;
    gboolean    exists;
    mode_t      mode;
    char       *dir, *base, *tmp;
    int         fd, dfd;

    /* un enlace simbólico se sigue: se guarda en el archivo al que apunta */
    if (g_file_test(path, G_FILE_TEST_IS_SYMLINK) && realpath(path, real))
        target = real;

    exists = g_stat(target, &st) == 0;
    if (exists && !S_ISREG(st.st_mode)) {
        g_set_error(err, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                    _("«%s» is not a regular file"), target);
        return FALSE;
    }
    /* con enlaces duros, renombrar separaría los nombres; si el archivo es
     * de otro usuario (y nos deja escribir), renombrar nos haría dueños:
     * en esos dos casos se escribe encima */
    if (exists && (st.st_nlink > 1 || st.st_uid != geteuid()))
        return write_in_place(target, data, len, err);

    if (exists) {
        mode = st.st_mode & 07777;
    } else {
        mode_t um = umask(0);
        umask(um);
        mode = 0666 & ~um;
    }

    dir  = g_path_get_dirname(target);
    base = g_path_get_basename(target);
    tmp  = g_strdup_printf("%s/.%s.owledit-XXXXXX", dir, base);
    fd = g_mkstemp_full(tmp, O_WRONLY, 0600);
    if (fd < 0) {
        int e = errno;
        g_free(tmp); g_free(base);
        /* carpeta sin permiso de escritura pero archivo escribible */
        if ((e == EACCES || e == EPERM || e == EROFS) && exists && access(target, W_OK) == 0) {
            g_free(dir);
            return write_in_place(target, data, len, err);
        }
        set_errno_error(err, e, _("Could not write in"), dir);
        g_free(dir);
        return FALSE;
    }

    if (!write_all(fd, data, len) || fsync(fd) != 0) {
        int e = errno;
        close(fd);
        g_unlink(tmp);
        set_errno_error(err, e, _("Could not write"), target);
        g_free(tmp); g_free(base); g_free(dir);
        return FALSE;
    }
    if (fchmod(fd, mode) != 0) { /* no debería fallar en un archivo nuestro */ }
    /* conservar dueño y grupo; sin ser root, al menos el grupo si se puede */
    if (exists && fchown(fd, st.st_uid, st.st_gid) != 0 && fchown(fd, (uid_t)-1, st.st_gid) != 0) { }
    if (close(fd) != 0) {
        int e = errno;
        g_unlink(tmp);
        set_errno_error(err, e, _("Could not write"), target);
        g_free(tmp); g_free(base); g_free(dir);
        return FALSE;
    }
    if (g_rename(tmp, target) != 0) {
        int e = errno;
        g_unlink(tmp);
        set_errno_error(err, e, _("Could not replace"), target);
        g_free(tmp); g_free(base); g_free(dir);
        return FALSE;
    }
    /* que el cambio de nombre también quede en el disco */
    dfd = g_open(dir, O_RDONLY, 0);
    if (dfd >= 0) {
        if (fsync(dfd) != 0) { }
        close(dfd);
    }
    g_free(tmp); g_free(base); g_free(dir);
    return TRUE;
}

char *
util_display_name(const char *path)
{
    char *base = g_path_get_basename(path);
    char *disp = g_filename_display_name(base);
    g_free(base);
    return disp;
}

/* «/home/ana/src» -> «~/src» */
char *
util_display_dir(const char *path)
{
    char       *dir  = g_path_get_dirname(path);
    char       *disp = g_filename_display_name(dir);
    const char *home = g_get_home_dir();
    size_t      hl   = strlen(home);
    char       *res;

    if (hl > 1 && g_str_has_prefix(disp, home) && (disp[hl] == '/' || disp[hl] == '\0'))
        res = g_strconcat("~", disp + hl, NULL);
    else
        res = g_strdup(disp);
    g_free(dir);
    g_free(disp);
    return res;
}
