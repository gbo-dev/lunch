// Run in an isolated XDG tree. A missing parent and a cycle must not
// prevent lookup from reaching the final hicolor fallback.
#include "../cmd/lunch/icons.c"

static void theme(const char *name, const char *parents) {
  g_autofree char *index =
      g_strdup_printf("[Icon Theme]\nDirectories=large,small\nInherits=%s\n"
                      "[large]\nSize=64\n[small]\nSize=32\n",
                      parents);
  g_autofree char *file = g_build_filename("icons", name, "index.theme", NULL);
  g_autofree char *large = g_build_filename("icons", name, "large", NULL);
  g_autofree char *small = g_build_filename("icons", name, "small", NULL);
  g_assert_cmpint(g_mkdir_with_parents(large, 0700), ==, 0);
  g_assert_cmpint(g_mkdir_with_parents(small, 0700), ==, 0);
  g_assert_true(g_file_set_contents(file, index, -1, NULL));
}

static void write_icon(guint8 value) {
  png_image png = {.version = PNG_IMAGE_VERSION,
                   .width = 256,
                   .height = 256,
                   .format = PNG_FORMAT_RGB};
  g_autofree guint8 *rgb = g_malloc(PNG_IMAGE_SIZE(png));
  memset(rgb, value, PNG_IMAGE_SIZE(png));
  g_assert_true(png_image_write_to_file(&png, "source.png", 0, rgb, 0, NULL));
}

static void check_cache(void) {
  write_icon(255);
  pixman_image_t *original = decode("source.png", 28);
  g_assert_nonnull(original);
  int fd = open("source.png", O_RDONLY);
  struct thumbnail t = thumbnail_for("source.png", fd, 28);
  close(fd);
  pixman_image_t *larger = decode("source.png", 42);
  g_assert_cmpint(pixman_image_get_width(larger), ==, 42);
  pixman_image_unref(larger);
  pixman_image_t *hit = load_thumbnail(t, 28);
  g_assert_nonnull(hit);
  g_assert_cmpmem(pixman_image_get_data(original), 28 * 28 * 4,
                  pixman_image_get_data(hit), 28 * 28 * 4);
  pixman_image_unref(hit);
  pixman_image_unref(original);

  // Damaged files are ignored and repaired from the original.
  g_assert_true(g_file_set_contents(t.path, "broken", -1, NULL));
  g_assert_null(load_thumbnail(t, 28));
  pixman_image_unref(decode("source.png", 28));
  hit = load_thumbnail(t, 28);
  g_assert_nonnull(hit);
  pixman_image_unref(hit);

  g_assert_cmpint(unlink("source.png"), ==, 0);
  write_icon(0);
  pixman_image_t *fresh = decode("source.png", 28);
  g_assert_cmphex(pixman_image_get_data(fresh)[28 * 14 + 14], ==, 0xff000000);
  pixman_image_unref(fresh);
  g_free(t.key);
  g_free(t.path);
}

int main(void) {
  check_cache();
  theme("child", "missing,parent");
  theme("hicolor", "");
  g_assert_true(
      g_file_set_contents("kdeglobals", "[Icons]\nTheme=child\n", -1, NULL));
  g_autofree char *name = desktop_theme();
  g_assert_cmpstr(name, ==, "child");
  struct theme_search search = {0};
  start_search(&search, name);
  g_assert_true(g_str_has_suffix(next_dir(&search, 28), "/child/small"));
  // The parent index should only be opened once the child is exhausted.
  theme("parent", "child");
  g_assert_true(g_str_has_suffix(next_dir(&search, 28), "/child/large"));
  g_assert_true(g_str_has_suffix(next_dir(&search, 28), "/parent/small"));
  g_assert_true(g_str_has_suffix(next_dir(&search, 28), "/parent/large"));
  g_assert_true(g_str_has_suffix(next_dir(&search, 28), "/hicolor/small"));
  g_assert_true(g_str_has_suffix(next_dir(&search, 28), "/hicolor/large"));
  g_assert_null(next_dir(&search, 28));
}
