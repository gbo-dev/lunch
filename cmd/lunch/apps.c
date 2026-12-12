#include "ui.h"
#include <gio/gdesktopappinfo.h>
#include <pixman.h>
#include <png.h>
#include <resvg/resvg.h>
#include <stdlib.h>
#include <string.h>

// The list and its strings live for this single invocation.
application *applications(void) {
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
    app->keywords =
        g_strjoin(" ", tags ? tags : "", g_app_info_get_executable(info),
                  g_desktop_app_info_get_generic_name(desktop), NULL);
    g_free(tags);
    app->icon = g_desktop_app_info_get_string(desktop, "Icon");
    if (!app->icon)
      app->icon = g_strdup("");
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

static pixman_image_t *decode(const char *file, int size) {
  pixman_image_t *image = NULL;
  if (g_str_has_suffix(file, ".svg")) {
    resvg_options *opts = resvg_options_create();
    resvg_render_tree *tree = NULL;
    if (!resvg_parse_tree_from_file(file, opts, &tree)) {
      resvg_size s = resvg_get_image_size(tree);
      float scale = size / MAX(s.width, s.height);
      resvg_transform t = {scale,
                           0,
                           0,
                           scale,
                           (size - s.width * scale) / 2,
                           (size - s.height * scale) / 2};
      image = pixman_image_create_bits(PIXMAN_a8b8g8r8, size, size, NULL, 0);
      resvg_render(tree, t, size, size, (char *)pixman_image_get_data(image));
      resvg_tree_destroy(tree);
    }
    resvg_options_destroy(opts);
  } else {
    png_image png = {.version = PNG_IMAGE_VERSION};
    if (!png_image_begin_read_from_file(&png, file))
      return NULL;
    if (png.width <= 1024 && png.height <= 1024) {
      png.format = PNG_FORMAT_RGBA;
      uint8_t *rgba = g_malloc(PNG_IMAGE_SIZE(png));
      if (png_image_finish_read(&png, NULL, rgba, 0, NULL)) {
        for (size_t i = 0; i < png.width * png.height * 4; i += 4)
          for (int c = 0; c < 3; c++)
            rgba[i + c] = (rgba[i + c] * rgba[i + 3] + 127) / 255;
        pixman_image_t *src =
            pixman_image_create_bits(PIXMAN_a8b8g8r8, png.width, png.height,
                                     (uint32_t *)rgba, png.width * 4);
        pixman_transform_t t;
        pixman_transform_init_scale(
            &t, pixman_double_to_fixed((double)png.width / size),
            pixman_double_to_fixed((double)png.height / size));
        pixman_image_set_transform(src, &t);
        // Large desktop PNGs can be 1024 px. Average the source footprint
        // instead of sampling four pixels from each large block.
        int count = 0;
        pixman_fixed_t *filter = NULL;
        if (png.width > 2 * size || png.height > 2 * size)
          filter = pixman_filter_create_separable_convolution(
              &count, t.matrix[0][0], t.matrix[1][1], PIXMAN_KERNEL_BOX,
              PIXMAN_KERNEL_BOX, PIXMAN_KERNEL_BOX, PIXMAN_KERNEL_BOX, 3, 3);
        if (filter) {
          pixman_image_set_filter(src, PIXMAN_FILTER_SEPARABLE_CONVOLUTION,
                                  filter, count);
          free(filter);
        } else
          pixman_image_set_filter(src, PIXMAN_FILTER_BILINEAR, NULL, 0);
        image = pixman_image_create_bits(PIXMAN_a8b8g8r8, size, size, NULL, 0);
        pixman_image_composite32(PIXMAN_OP_SRC, src, NULL, image, 0, 0, 0, 0, 0,
                                 0, size, size);
        pixman_image_unref(src);
      }
      g_free(rgba);
    }
    png_image_free(&png);
  }
  return image;
}

static pixman_image_t *lookup(const char *dir, const char *name, int size) {
  const char *extensions[] = {".png", ".svg", NULL};
  for (int i = 0; extensions[i]; i++) {
    char *path = g_strconcat(dir, "/", name, extensions[i], NULL);
    pixman_image_t *result =
        g_file_test(path, G_FILE_TEST_IS_REGULAR) ? decode(path, size) : NULL;
    g_free(path);
    if (result)
      return result;
  }
  return NULL;
}
static GPtrArray *icon_dirs(int size) {
  GPtrArray *paths = g_ptr_array_new();
  const char *dirs[] = {
      "icons",
      "pixmaps",
      size <= 32 ? "icons/hicolor/32x32/apps" : "icons/hicolor/48x48/apps",
      size <= 32 ? "icons/hicolor/48x48/apps" : "icons/hicolor/32x32/apps",
      "icons/hicolor/64x64/apps",
      "icons/hicolor/scalable/apps",
      "icons/hicolor/24x24/apps",
      "icons/hicolor/128x128/apps",
      "icons/hicolor/256x256/apps",
      "icons/hicolor/512x512/apps",
      "icons/hicolor/1024x1024/apps",
      "icons/hicolor/16x16/apps",
      NULL};
  const char *const *system = g_get_system_data_dirs();
  for (int i = -1; i < 0 || system[i]; i++) {
    const char *root = i < 0 ? g_get_user_data_dir() : system[i];
    for (int j = 0; dirs[j]; j++) {
      char *dir = g_build_filename(root, dirs[j], NULL);
      if (g_file_test(dir, G_FILE_TEST_IS_DIR) &&
          !g_ptr_array_find_with_equal_func(paths, dir, g_str_equal, NULL))
        g_ptr_array_add(paths, dir);
      else
        g_free(dir);
    }
  }
  return paths;
}
// On a miss, try common app and preference directories from installed
// themes. Never require a desktop settings service or a particular theme.
static GPtrArray *fallback_dirs(void) {
  GPtrArray *paths = g_ptr_array_new();
  const char *dirs[] = {"scalable/apps",  "apps/48",    "apps/32",
                        "preferences/32", "devices/48", NULL};
  const char *const *system = g_get_system_data_dirs();
  for (int i = -1; i < 0 || system[i]; i++) {
    char *base = g_build_filename(i < 0 ? g_get_user_data_dir() : system[i],
                                  "icons", NULL);
    GDir *themes = g_dir_open(base, 0, NULL);
    if (themes) {
      const char *theme;
      while ((theme = g_dir_read_name(themes))) {
        if (!strcmp(theme, "hicolor"))
          continue;
        for (int j = 0; dirs[j]; j++) {
          char *path = g_build_filename(base, theme, dirs[j], NULL);
          if (g_file_test(path, G_FILE_TEST_IS_DIR) &&
              !g_ptr_array_find_with_equal_func(paths, path, g_str_equal, NULL))
            g_ptr_array_add(paths, path);
          else
            g_free(path);
        }
      }
      g_dir_close(themes);
    }
    g_free(base);
  }
  return paths;
}
static pixman_image_t *resolve(const char *name, int size) {
  if (!*name)
    return NULL;
  if (g_path_is_absolute(name))
    return decode(name, size);
  if (strchr(name, '/'))
    return NULL;
  static GPtrArray *paths[2];
  for (int pass = 0; pass < 2; pass++) {
    if (!paths[pass])
      paths[pass] = pass == 0 ? icon_dirs(size) : fallback_dirs();
    for (unsigned i = 0; i < paths[pass]->len; i++) {
      pixman_image_t *image = lookup(paths[pass]->pdata[i], name, size);
      if (image)
        return image;
    }
  }
  return NULL;
}
int draw_icon(pixman_image_t *dst, const char *name, int x, int y, int size) {
  static GHashTable *cache;
  if (!cache)
    cache = g_hash_table_new(g_str_hash, g_str_equal);
  if (!g_hash_table_contains(cache, name))
    g_hash_table_insert(cache, (void *)name, resolve(name, size));
  pixman_image_t *icon = g_hash_table_lookup(cache, name);
  if (icon)
    pixman_image_composite32(PIXMAN_OP_OVER, icon, NULL, dst, 0, 0, 0, 0, x, y,
                             size, size);
  return icon != NULL;
}
