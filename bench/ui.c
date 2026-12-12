#define _GNU_SOURCE
#include "ui.h"
#include "layer.h"
#include <fcft/fcft.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon.h>

enum { W = 560, H = 372, SIZE = W * H * 4 };
static struct wl_display *display;
static struct wl_compositor *compositor;
static struct wl_shm *shm;
static struct wl_surface *surface;
static struct zwlr_layer_shell_v1 *shell;
static struct wl_seat *seat;
static struct xkb_state *state;
static struct fcft_font *font;
static pixman_image_t *ink;
static int ready, keys[128], head, tail;
struct frame {
  struct wl_buffer *buffer;
  pixman_image_t *image;
  int busy;
};
static struct frame frames[2], *current;

static void dispatch(void) {
  if (wl_display_dispatch(display) < 0)
    exit(2);
}
static void global(void *d, struct wl_registry *r, uint32_t id,
                   const char *name, uint32_t version) {
#define BIND(var, type)                                                        \
  if (!strcmp(name, type##_interface.name))                                    \
  var = wl_registry_bind(r, id, &type##_interface, 1)
  BIND(compositor, wl_compositor);
  BIND(shm, wl_shm);
  BIND(shell, zwlr_layer_shell_v1);
  BIND(seat, wl_seat);
}
static void removed(void *d, struct wl_registry *r, uint32_t id) {}
static void keymap(void *d, struct wl_keyboard *k, uint32_t fmt, int fd,
                   uint32_t size) {
  if (!fmt) {
    close(fd);
    return;
  }
  char *map = mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0);
  close(fd);
  if (map == MAP_FAILED || fmt != WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1)
    exit(2);
  struct xkb_context *ctx = xkb_context_new(0);
  struct xkb_keymap *km =
      xkb_keymap_new_from_string(ctx, map, XKB_KEYMAP_FORMAT_TEXT_V1, 0);
  if (!km)
    exit(2);
  xkb_state_unref(state);
  state = xkb_state_new(km);
  xkb_keymap_unref(km);
  xkb_context_unref(ctx);
  munmap(map, size);
}
static void key(void *d, struct wl_keyboard *k, uint32_t serial, uint32_t time,
                uint32_t code, uint32_t down) {
  if (!down || !state)
    return;
  int sym = xkb_state_key_get_one_sym(state, code + 8);
  if (tail - head >= 128)
    exit(2);
  keys[tail++ % 128] = sym;
}
static void enter(void *d, struct wl_keyboard *k, uint32_t s,
                  struct wl_surface *w, struct wl_array *a) {}
static void leave(void *d, struct wl_keyboard *k, uint32_t s,
                  struct wl_surface *w) {
  exit(1);
}
static void mods(void *d, struct wl_keyboard *k, uint32_t s, uint32_t a,
                 uint32_t b, uint32_t c, uint32_t g) {
  if (state)
    xkb_state_update_mask(state, a, b, c, 0, 0, g);
}
static void caps(void *d, struct wl_seat *s, uint32_t flags) {
  static const struct wl_keyboard_listener listener = {.keymap = keymap,
                                                       .key = key,
                                                       .enter = enter,
                                                       .leave = leave,
                                                       .modifiers = mods};
  static struct wl_keyboard *kbd;
  if (!kbd && (flags & WL_SEAT_CAPABILITY_KEYBOARD)) {
    kbd = wl_seat_get_keyboard(s);
    wl_keyboard_add_listener(kbd, &listener, NULL);
  }
}
static void configure(void *d, struct zwlr_layer_surface_v1 *l, uint32_t serial,
                      uint32_t w, uint32_t h) {
  zwlr_layer_surface_v1_ack_configure(l, serial);
  ready = 1;
}
static void closed(void *d, struct zwlr_layer_surface_v1 *l) { exit(1); }
static void release(void *d, struct wl_buffer *b) {
  ((struct frame *)d)->busy = 0;
}
void open_menu(void) {
  static const struct wl_registry_listener reg = {global, removed};
  static const struct wl_seat_listener seats = {.capabilities = caps};
  static const struct zwlr_layer_surface_v1_listener layers = {configure,
                                                               closed};
  static const struct wl_buffer_listener buffers = {release};
  display = wl_display_connect(NULL);
  if (!display)
    exit(2);
  struct wl_registry *r = wl_display_get_registry(display);
  wl_registry_add_listener(r, &reg, NULL);
  if (wl_display_roundtrip(display) < 0 || !seat || !shm || !compositor ||
      !shell)
    exit(2);
  wl_seat_add_listener(seat, &seats, NULL);
  surface = wl_compositor_create_surface(compositor);
  struct zwlr_layer_surface_v1 *l = zwlr_layer_shell_v1_get_layer_surface(
      shell, surface, NULL, ZWLR_LAYER_SHELL_V1_LAYER_TOP, "lunch-bench");
  zwlr_layer_surface_v1_add_listener(l, &layers, NULL);
  zwlr_layer_surface_v1_set_size(l, W, H);
  zwlr_layer_surface_v1_set_keyboard_interactivity(l, 1);
  wl_surface_commit(surface);
  wl_display_flush(display);
  int fd = memfd_create("picker", MFD_CLOEXEC);
  if (fd < 0 || ftruncate(fd, SIZE * 2))
    exit(2);
  char *pixels =
      mmap(NULL, SIZE * 2, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  if (pixels == MAP_FAILED)
    exit(2);
  struct wl_shm_pool *pool = wl_shm_create_pool(shm, fd, SIZE * 2);
  close(fd);
  for (int i = 0; i < 2; i++) {
    frames[i].buffer = wl_shm_pool_create_buffer(pool, i * SIZE, W, H, W * 4,
                                                 WL_SHM_FORMAT_XRGB8888);
    wl_buffer_add_listener(frames[i].buffer, &buffers, &frames[i]);
    frames[i].image = pixman_image_create_bits(
        PIXMAN_x8r8g8b8, W, H, (uint32_t *)(pixels + i * SIZE), W * 4);
  }
  wl_shm_pool_destroy(pool);
  if (!fcft_init(FCFT_LOG_COLORIZE_NEVER, false, FCFT_LOG_CLASS_ERROR))
    exit(2);
  const char *name = "monospace:pixelsize=16";
  font = fcft_from_name(1, &name, NULL);
  if (!font)
    exit(2);
  ink = pixman_image_create_solid_fill(
      &(pixman_color_t){65535, 65535, 65535, 65535});
  while (!ready)
    dispatch();
}
int next_key(void) {
  while (head == tail)
    dispatch();
  return keys[head++ % 128];
}
void line(int row, const char *text, int len, int selected) {
  if (!row) {
    while (frames[0].busy && frames[1].busy)
      dispatch();
    current = frames[0].busy ? &frames[1] : &frames[0];
    memset(pixman_image_get_data(current->image), 32, SIZE);
  }
  int y = row ? 52 + (row - 1) * 40 : 0;
  if (selected)
    pixman_image_fill_rectangles(PIXMAN_OP_SRC, current->image,
                                 &(pixman_color_t){14000, 19000, 27000, 65535},
                                 1, &(pixman_rectangle16_t){0, y, W, 40});
  for (int i = 0, x = 16; i < len && x < W; i++) {
    const struct fcft_glyph *g = fcft_rasterize_char_utf32(
        font, (unsigned char)text[i], FCFT_SUBPIXEL_NONE);
    if (!g)
      continue;
    pixman_image_composite32(PIXMAN_OP_OVER, ink, g->pix, current->image, 0, 0,
                             0, 0, x + g->x, y + 26 - g->y, g->width,
                             g->height);
    x += g->advance.x;
  }
}
void present(void) {
  current->busy = 1;
  wl_surface_attach(surface, current->buffer, 0, 0);
  wl_surface_damage(surface, 0, 0, W, H);
  wl_surface_commit(surface);
  wl_display_flush(display);
}
