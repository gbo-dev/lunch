#include "ui.h"
#include <gio/gdesktopappinfo.h>
#include <stdlib.h>

// Go copies the metadata. Icon names stay alive for the native icon cache.
application *next_application(application *app) {
  application *next = app->next;
  g_free(app->path);
  g_free(app->id);
  g_free(app->name);
  g_free(app->keywords);
  g_free(app);
  return next;
}

application *applications(int icons) {
  application *head = NULL;
  GList *apps = g_app_info_get_all();
  for (GList *node = apps; node; node = node->next) {
    GAppInfo *info = node->data;
    if (!G_IS_DESKTOP_APP_INFO(info) || !g_app_info_should_show(info))
      continue;
    GDesktopAppInfo *desktop = G_DESKTOP_APP_INFO(info);
    const char *path = g_desktop_app_info_get_filename(desktop);
    if (!path || g_desktop_app_info_get_is_hidden(desktop))
      continue;
    application *app = g_new0(application, 1);
    app->path = g_strdup(path);
    app->id = g_strdup(g_app_info_get_id(info));
    app->name = g_strdup(g_app_info_get_name(info));
    const char *const *words = g_desktop_app_info_get_keywords(desktop);
    char *tags = words ? g_strjoinv(" ", (char **)words) : NULL;
    const char *exec = g_app_info_get_executable(info);
    // A D-Bus-only entry may omit Exec. A NULL in the middle of
    // g_strjoin would also discard its generic name.
    app->keywords = g_strjoin(" ", tags ? tags : "", exec ? exec : "",
                              g_desktop_app_info_get_generic_name(desktop), NULL);
    g_free(tags);
    if (icons) {
      app->icon = g_desktop_app_info_get_string(desktop, "Icon");
      if (!app->icon)
        app->icon = g_strdup("");
    }
    app->next = head;
    head = app;
  }
  g_list_free_full(apps, g_object_unref);
  return head;
}

void launch_application(const char *path) {
  g_autoptr(GDesktopAppInfo) app = g_desktop_app_info_new_from_filename(path);
  if (!app) {
    g_printerr("lunch: cannot load %s\n", path);
    exit(2);
  }
  g_autoptr(GAppLaunchContext) context = g_app_launch_context_new();
  g_autoptr(GError) error = NULL;
  if (!g_app_info_launch(G_APP_INFO(app), NULL, context, &error)) {
    g_printerr("lunch: cannot launch %s: %s\n", path, error->message);
    exit(2);
  }
}
