#include "icons.h"
#include <fcntl.h>
#include <glib.h>
#include <png.h>
#include <resvg/resvg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

// A fixed slot table bounds disk use without a directory scan. The digest
// covers source identity, render size and pixels. Collisions are cache misses.
struct thumbnail {
  char *path;
  char *key;
};

static struct thumbnail thumbnail_for(const char *file, int fd, int size) {
  struct stat st;
  if (size > 168 || fstat(fd, &st) || !S_ISREG(st.st_mode))
    return (struct thumbnail){0};
  g_autofree char *dir =
      g_build_filename(g_get_user_cache_dir(), "lunch", "icons", NULL);
  unsigned slot = (g_str_hash(file) + size) % 256;
  return (struct thumbnail){
      g_strdup_printf("%s/%02x", dir, slot),
      g_strdup_printf("v1:%d:%lu:%lu:%ld:%ld:%ld:%ld:%ld:%s", size,
                      (unsigned long)st.st_dev, (unsigned long)st.st_ino,
                      (long)st.st_size, (long)st.st_mtim.tv_sec,
                      st.st_mtim.tv_nsec, (long)st.st_ctim.tv_sec,
                      st.st_ctim.tv_nsec, file)};
}

static void digest(const char *key, const guint8 *pixels, size_t bytes,
                   guint8 out[32]) {
  g_autoptr(GChecksum) sum = g_checksum_new(G_CHECKSUM_SHA256);
  g_checksum_update(sum, (const guint8 *)key, strlen(key));
  g_checksum_update(sum, pixels, bytes);
  gsize len = 32;
  g_checksum_get_digest(sum, out, &len);
}

static pixman_image_t *load_thumbnail(struct thumbnail t, int size) {
  if (!t.path)
    return NULL;
  int fd = open(t.path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
  if (fd < 0)
    return NULL;
  size_t bytes = size * size * 4;
  guint8 expected[32], actual[32];
  struct stat st;
  pixman_image_t *image = NULL;
  if (!fstat(fd, &st) && S_ISREG(st.st_mode) &&
      st.st_size == bytes + sizeof expected &&
      read(fd, expected, sizeof expected) == sizeof expected) {
    image = pixman_image_create_bits(PIXMAN_a8b8g8r8, size, size, NULL, 0);
    guint8 *pixels = (guint8 *)pixman_image_get_data(image);
    if (read(fd, pixels, bytes) == bytes) {
      digest(t.key, pixels, bytes, actual);
      if (!memcmp(expected, actual, sizeof actual)) {
        close(fd);
        return image;
      }
    }
    pixman_image_unref(image);
  }
  close(fd);
  return NULL;
}

static void save_thumbnail(struct thumbnail t, pixman_image_t *image) {
  g_autofree char *dir = g_path_get_dirname(t.path);
  if (g_mkdir_with_parents(dir, 0700))
    return;
  size_t bytes =
      pixman_image_get_stride(image) * pixman_image_get_height(image);
  g_autofree guint8 *data = g_malloc(bytes + 32);
  memcpy(data + 32, pixman_image_get_data(image), bytes);
  digest(t.key, data + 32, bytes, data);
  // Only publish complete files. Cache writes never need a durable sync.
  g_autofree char *tmp = g_strconcat(t.path, ".XXXXXX", NULL);
  int fd = g_mkstemp_full(tmp, O_WRONLY | O_CLOEXEC, 0600);
  if (fd < 0)
    return;
  ssize_t written = write(fd, data, bytes + 32);
  if (close(fd) || written != bytes + 32 || rename(tmp, t.path))
    unlink(tmp);
}

static pixman_image_t *resize_png(png_image *png, int size) {
  pixman_image_t *image = NULL;
  png->format = PNG_FORMAT_RGBA;
  uint8_t *rgba = g_malloc(PNG_IMAGE_SIZE(*png));
  if (png_image_finish_read(png, NULL, rgba, 0, NULL)) {
    for (size_t i = 0; i < png->width * png->height * 4; i += 4)
      for (int c = 0; c < 3; c++)
        rgba[i + c] = (rgba[i + c] * rgba[i + 3] + 127) / 255;
    pixman_image_t *src =
        pixman_image_create_bits(PIXMAN_a8b8g8r8, png->width, png->height,
                                 (uint32_t *)rgba, png->width * 4);
    pixman_transform_t t;
    pixman_transform_init_scale(
        &t, pixman_double_to_fixed((double)png->width / size),
        pixman_double_to_fixed((double)png->height / size));
    pixman_image_set_transform(src, &t);
    // Large desktop PNGs can be 1024 px. Average the source footprint
    // instead of sampling four pixels from each large block.
    int count = 0;
    pixman_fixed_t *filter = NULL;
    if (png->width > 2 * size || png->height > 2 * size)
      filter = pixman_filter_create_separable_convolution(
          &count, t.matrix[0][0], t.matrix[1][1], PIXMAN_KERNEL_BOX,
          PIXMAN_KERNEL_BOX, PIXMAN_KERNEL_BOX, PIXMAN_KERNEL_BOX, 3, 3);
    if (filter) {
      pixman_image_set_filter(src, PIXMAN_FILTER_SEPARABLE_CONVOLUTION, filter,
                              count);
      free(filter);
    } else
      pixman_image_set_filter(src, PIXMAN_FILTER_BILINEAR, NULL, 0);
    image = pixman_image_create_bits(PIXMAN_a8b8g8r8, size, size, NULL, 0);
    pixman_image_composite32(PIXMAN_OP_SRC, src, NULL, image, 0, 0, 0, 0, 0, 0,
                             size, size);
    pixman_image_unref(src);
  }
  g_free(rgba);
  return image;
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
    return image;
  }
  FILE *fp = fopen(file, "rbe");
  if (!fp)
    return NULL;
  png_image png = {.version = PNG_IMAGE_VERSION};
  if (png_image_begin_read_from_stdio(&png, fp) && png.width <= 1024 &&
      png.height <= 1024) {
    struct thumbnail t = {0};
    if (png.width > 2 * size || png.height > 2 * size)
      t = thumbnail_for(file, fileno(fp), size);
    image = load_thumbnail(t, size);
    if (!image) {
      image = resize_png(&png, size);
      if (image && t.path)
        save_thumbnail(t, image);
    }
    g_free(t.path);
    g_free(t.key);
  }
  png_image_free(&png);
  fclose(fp);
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
static void add_icon_dir(GPtrArray *paths, char *path) {
  if (g_file_test(path, G_FILE_TEST_IS_DIR) &&
      !g_ptr_array_find_with_equal_func(paths, path, g_str_equal, NULL))
    g_ptr_array_add(paths, path);
  else
    g_free(path);
}

static char *icon_theme;

void set_icon_theme(const char *name) { icon_theme = g_strdup(name); }

struct icon_dir {
  char *path;
  int distance;
};

static int compare_distance(const void *a, const void *b) {
  const struct icon_dir *left = a, *right = b;
  return left->distance - right->distance;
}

static int distance_to_size(GKeyFile *index, const char *dir, int size) {
  int nominal = g_key_file_get_integer(index, dir, "Size", NULL);
  int scale = g_key_file_get_integer(index, dir, "Scale", NULL);
  gint64 min = nominal, max = nominal;
  g_autofree char *type = g_key_file_get_string(index, dir, "Type", NULL);
  if (!g_strcmp0(type, "Scalable")) {
    if (g_key_file_has_key(index, dir, "MinSize", NULL))
      min = g_key_file_get_integer(index, dir, "MinSize", NULL);
    if (g_key_file_has_key(index, dir, "MaxSize", NULL))
      max = g_key_file_get_integer(index, dir, "MaxSize", NULL);
  } else if (g_strcmp0(type, "Fixed")) {
    int delta = g_key_file_has_key(index, dir, "Threshold", NULL)
                    ? g_key_file_get_integer(index, dir, "Threshold", NULL)
                    : 2;
    min -= delta;
    max += delta;
  }
  scale = MAX(1, scale);
  return CLAMP(MAX(min * scale - size, size - max * scale), 0, G_MAXINT);
}

static char *desktop_theme(void) {
  const char *desktop = g_getenv("XDG_CURRENT_DESKTOP");
  const char *files[] = {"gtk-4.0/settings.ini", "gtk-3.0/settings.ini",
                         "kdeglobals"};
  int first = desktop && strstr(desktop, "KDE") ? 2 : 0;
  for (int i = 0; i < 3; i++) {
    int n = (first + i) % 3;
    g_autofree char *file =
        g_build_filename(g_get_user_config_dir(), files[n], NULL);
    g_autoptr(GKeyFile) settings = g_key_file_new();
    if (!g_key_file_load_from_file(settings, file, G_KEY_FILE_NONE, NULL))
      continue;
    char *value = n == 2
                      ? g_key_file_get_string(settings, "Icons", "Theme", NULL)
                      : g_key_file_get_string(settings, "Settings",
                                              "gtk-icon-theme-name", NULL);
    if (value && *g_strstrip(value))
      return value;
    g_free(value);
  }
  return NULL;
}

// One menu uses one rendered size. Resume the directory search after the
// last hit, replaying only known existing directories for subsequent icons.
struct theme_search {
  GPtrArray *roots, *paths;
  GHashTable *seen;
  GQueue pending;
  char *name;
  GArray *dirs;
  unsigned dir, root;
};

static void start_search(struct theme_search *search, const char *name) {
  search->paths = g_ptr_array_new();
  search->seen = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
  search->roots = g_ptr_array_new();
  add_icon_dir(search->roots,
               g_build_filename(g_get_home_dir(), ".icons", NULL));
  add_icon_dir(search->roots,
               g_build_filename(g_get_user_data_dir(), "icons", NULL));
  for (const char *const *dir = g_get_system_data_dirs(); *dir; dir++)
    add_icon_dir(search->roots, g_build_filename(*dir, "icons", NULL));
  g_queue_push_tail(&search->pending, g_strdup(name));
  g_queue_push_tail(&search->pending, g_strdup("hicolor"));
}

// A theme can be split across roots. The first index describes all of them.
static void load_theme(struct theme_search *search, int size) {
  const char *name = search->name;
  GPtrArray *roots = search->roots;
  g_autoptr(GKeyFile) index = g_key_file_new();
  g_key_file_set_list_separator(index, ',');
  for (unsigned i = 0; i < roots->len; i++) {
    g_autofree char *file =
        g_build_filename(roots->pdata[i], name, "index.theme", NULL);
    if (g_key_file_load_from_file(index, file, G_KEY_FILE_NONE, NULL))
      break;
  }
  GArray *dirs = g_array_new(FALSE, FALSE, sizeof(struct icon_dir));
  const char *keys[] = {"Directories", "ScaledDirectories"};
  for (unsigned k = 0; k < G_N_ELEMENTS(keys); k++) {
    g_auto(GStrv) names =
        g_key_file_get_string_list(index, "Icon Theme", keys[k], NULL, NULL);
    for (int i = 0; names && names[i]; i++) {
      char *dir = g_strstrip(names[i]);
      if (!*dir || *dir == '/' || strstr(dir, ".."))
        continue;
      struct icon_dir entry = {g_strdup(dir),
                               distance_to_size(index, dir, size)};
      g_array_append_val(dirs, entry);
    }
  }
  g_array_sort(dirs, compare_distance);
  search->dirs = dirs;
  search->dir = search->root = 0;
  gsize count = 0;
  g_auto(GStrv) parents =
      g_key_file_get_string_list(index, "Icon Theme", "Inherits", &count, NULL);
  while (count) {
    char *parent = g_strstrip(parents[--count]);
    if (strcmp(parent, "hicolor"))
      g_queue_push_head(&search->pending, g_strdup(parent));
  }
}

static const char *next_dir(struct theme_search *search, int size) {
  for (;;) {
    while (search->dirs && search->dir < search->dirs->len) {
      char *dir =
          g_array_index(search->dirs, struct icon_dir, search->dir).path;
      while (search->root < search->roots->len) {
        char *root = search->roots->pdata[search->root++];
        char *path = g_build_filename(root, search->name, dir, NULL);
        if (g_file_test(path, G_FILE_TEST_IS_DIR)) {
          g_ptr_array_add(search->paths, path);
          return path;
        }
        g_free(path);
      }
      g_free(dir);
      search->dir++;
      search->root = 0;
    }
    g_clear_pointer(&search->dirs, g_array_unref);
    g_free(search->name);
    search->name = g_queue_pop_head(&search->pending);
    const char *name = search->name;
    if (!name)
      return NULL;
    if (*name && !strchr(name, '/') && strcmp(name, ".") &&
        strcmp(name, "..") && g_hash_table_add(search->seen, g_strdup(name)))
      load_theme(search, size);
  }
}

static pixman_image_t *themed_icon(const char *name, int size) {
  static struct theme_search search;
  static int initialized;
  if (!initialized) {
    initialized = 1;
    if (!icon_theme)
      icon_theme = desktop_theme();
    if (icon_theme)
      start_search(&search, icon_theme);
  }
  if (!search.paths)
    return NULL;
  for (unsigned i = 0;; i++) {
    const char *dir = i < search.paths->len ? search.paths->pdata[i]
                                            : next_dir(&search, size);
    if (!dir)
      return NULL;
    pixman_image_t *image = lookup(dir, name, size);
    if (image)
      return image;
  }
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
      add_icon_dir(paths, g_build_filename(root, dirs[j], NULL));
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
          add_icon_dir(paths, g_build_filename(base, theme, dirs[j], NULL));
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
  pixman_image_t *themed = themed_icon(name, size);
  if (themed)
    return themed;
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
  // Keep the most recent pages of icons even when browsing a large catalog.
  static struct {
    const char *name;
    pixman_image_t *image;
  } cache[64];
  static unsigned next;
  unsigned i = 0;
  while (i < G_N_ELEMENTS(cache) && cache[i].name &&
         strcmp(cache[i].name, name))
    i++;
  if (i == G_N_ELEMENTS(cache) || !cache[i].name) {
    i = next++ % G_N_ELEMENTS(cache);
    if (cache[i].image)
      pixman_image_unref(cache[i].image);
    cache[i].name = name;
    cache[i].image = resolve(name, size);
  }
  pixman_image_t *icon = cache[i].image;
  if (icon)
    pixman_image_composite32(PIXMAN_OP_OVER, icon, NULL, dst, 0, 0, 0, 0, x, y,
                             size, size);
  return icon != NULL;
}
