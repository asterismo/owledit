/* prefs.c - OwlEdit: preferencias en ~/.config/owledit/owledit.conf
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 *
 * Este programa es software libre: podés redistribuirlo y/o modificarlo
 * bajo los términos de la Licencia Pública General GNU publicada por la
 * Free Software Foundation, versión 3 o (a tu elección) cualquier
 * versión posterior. Se distribuye SIN NINGUNA GARANTÍA. Ver COPYING.
 */
#include "owledit.h"

OwlPrefs prefs;

static char *
conf_path(void)
{
    return g_build_filename(g_get_user_config_dir(), "owledit", "owledit.conf", NULL);
}

static int
get_int(GKeyFile *kf, const char *key, int def, int min, int max)
{
    GError *e = NULL;
    int     v = g_key_file_get_integer(kf, "General", key, &e);
    if (e) {
        g_error_free(e);
        return def;
    }
    return CLAMP(v, min, max);
}

static gboolean
get_bool(GKeyFile *kf, const char *key, gboolean def)
{
    GError  *e = NULL;
    gboolean v = g_key_file_get_boolean(kf, "General", key, &e);
    if (e) {
        g_error_free(e);
        return def;
    }
    return v;
}

void
prefs_load(void)
{
    GKeyFile *kf   = g_key_file_new();
    char     *path = conf_path();

    g_key_file_load_from_file(kf, path, G_KEY_FILE_KEEP_COMMENTS, NULL);
    prefs.side_tabs  = get_bool(kf, "side_tabs", FALSE);
    prefs.win_w      = get_int(kf, "window_width", 800, 200, 10000);
    prefs.win_h      = get_int(kf, "window_height", 600, 150, 10000);
    prefs.maximized  = get_bool(kf, "window_maximized", FALSE);
    prefs.side_width = get_int(kf, "side_width", 180, 60, 2000);
    prefs.line_numbers = get_bool(kf, "line_numbers", TRUE);
    prefs.wrap       = get_bool(kf, "wrap", FALSE);
    prefs.show_eol   = get_bool(kf, "show_eol", FALSE);
    prefs.show_ws    = get_bool(kf, "show_whitespace", FALSE);
    prefs.indent_guides = get_bool(kf, "indent_guides", FALSE);
    prefs.overview   = get_bool(kf, "overview", TRUE);
    prefs.backup_delay = get_int(kf, "backup_delay", 10, 0, 3600);
    g_free(prefs.font);
    prefs.font = g_key_file_get_string(kf, "General", "font", NULL);
    if (!prefs.font || !*prefs.font) {
        g_free(prefs.font);
        prefs.font = g_strdup("Monospace 10");
    }
    g_key_file_free(kf);
    g_free(path);
}

void
prefs_save(void)
{
    GKeyFile *kf   = g_key_file_new();
    char     *path = conf_path();
    char     *dir  = g_path_get_dirname(path);
    char     *data;
    gsize     len;

    /* se relee para conservar comentarios y claves de versiones futuras */
    g_key_file_load_from_file(kf, path, G_KEY_FILE_KEEP_COMMENTS, NULL);
    g_key_file_set_boolean(kf, "General", "side_tabs", prefs.side_tabs);
    g_key_file_set_integer(kf, "General", "window_width", prefs.win_w);
    g_key_file_set_integer(kf, "General", "window_height", prefs.win_h);
    g_key_file_set_boolean(kf, "General", "window_maximized", prefs.maximized);
    g_key_file_set_integer(kf, "General", "side_width", prefs.side_width);
    g_key_file_set_string(kf, "General", "font", prefs.font);
    g_key_file_set_boolean(kf, "General", "line_numbers", prefs.line_numbers);
    g_key_file_set_boolean(kf, "General", "wrap", prefs.wrap);
    g_key_file_set_boolean(kf, "General", "show_eol", prefs.show_eol);
    g_key_file_set_boolean(kf, "General", "show_whitespace", prefs.show_ws);
    g_key_file_set_boolean(kf, "General", "indent_guides", prefs.indent_guides);
    g_key_file_set_boolean(kf, "General", "overview", prefs.overview);
    g_key_file_set_integer(kf, "General", "backup_delay", prefs.backup_delay);
    data = g_key_file_to_data(kf, &len, NULL);
    g_mkdir_with_parents(dir, 0700);
    util_write_atomic(path, data, len, NULL);
    g_free(data);
    g_free(dir);
    g_free(path);
    g_key_file_free(kf);
}
