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

int main(void) {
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
