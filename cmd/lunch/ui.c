#define _GNU_SOURCE
#include "ui.h"
#include "cursor.h"
#include "fractional.h"
#include "icons.h"
#include "layer.h"
#include "viewport.h"
#include <errno.h>
#include <fcntl.h>
#include <fcft/fcft.h>
#include <glib.h>
#include <linux/input-event-codes.h>
#include <locale.h>
#include <math.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon-compose.h>
#include <xkbcommon/xkbcommon.h>

// Avoid faulting whole 2 MiB pages for sparse startup allocations. This
// must run before the Go heap is initialized. Respect inherited policies.
static int restore_thp;
__attribute__((constructor)) static void small_pages(void) {
  if (prctl(PR_GET_THP_DISABLE, 0, 0, 0, 0) == 0)
    restore_thp = prctl(PR_SET_THP_DISABLE, 1, 0, 0, 0) == 0;
}

static struct wp_viewporter *viewporter;
static struct wp_fractional_scale_manager_v1 *fractional;
static double density = 1, unit;
static int W, H;
static layout panel;
static int panel_height(int rows) {
  return 68 + (rows ? 2 * panel.padding + 48 * rows : 0);
}
static int px(double n) { return (int)lround(n * unit); }
static struct wl_display *display;
static struct wl_compositor *compositor;
static struct wl_shm *shm;
static struct wl_subcompositor *subcompositor;
static struct wp_cursor_shape_manager_v1 *shapes;
static struct wp_cursor_shape_device_v1 *cursor;
static bool mouse_enabled;
static int hovered = -1;
static struct wl_surface *surface;
static struct zwlr_layer_shell_v1 *shell;
static struct wl_seat *seat;
static struct wl_data_device_manager *clipboard;
static struct xkb_state *state;
static struct fcft_font *label_font, *query_font;
static pixman_image_t *ink, *secondary;
static palette colors;
static struct xkb_compose_state *compose;
static void die(const char *msg) {
  fprintf(stderr, "lunch: %s\n", msg);
  exit(2);
}
static int ready;
static bool lost_focus;
static GQueue keys = G_QUEUE_INIT;
struct frame {
  struct wl_buffer *buffer;
  pixman_image_t *image;
  int busy, painted_height;
};
static struct frame frames[2], *current;

static void dispatch(void) {
  if (wl_display_dispatch(display) < 0)
    die("Wayland client failure");
  // Sway can leave and re-enter the same surface in a single pointer update.
  if (lost_focus)
    exit(1);
}
static void global(void *d, struct wl_registry *r, uint32_t id,
                   const char *name, uint32_t version) {
#define BIND(var, type)                                                        \
  if (!strcmp(name, type##_interface.name))                                    \
  var = wl_registry_bind(r, id, &type##_interface, 1)
  BIND(compositor, wl_compositor);
  BIND(shm, wl_shm);
  if (mouse_enabled) {
    BIND(subcompositor, wl_subcompositor);
    BIND(shapes, wp_cursor_shape_manager_v1);
  }
  BIND(clipboard, wl_data_device_manager);
  BIND(viewporter, wp_viewporter);
  BIND(fractional, wp_fractional_scale_manager_v1);
  if (!strcmp(name, zwlr_layer_shell_v1_interface.name))
    shell = wl_registry_bind(r, id, &zwlr_layer_shell_v1_interface,
                             version < 4 ? version : 4);
  if (!strcmp(name, wl_seat_interface.name) && !seat)
    seat =
        wl_registry_bind(r, id, &wl_seat_interface, version < 4 ? version : 4);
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
    die("Wayland client failure");
  struct xkb_context *ctx = xkb_context_new(0);
  struct xkb_keymap *km =
      xkb_keymap_new_from_string(ctx, map, XKB_KEYMAP_FORMAT_TEXT_V1, 0);
  if (!km)
    die("Wayland client failure");
  xkb_state_unref(state);
  state = xkb_state_new(km);
  xkb_keymap_unref(km);
  if (!compose) {
    struct xkb_compose_table *table =
        xkb_compose_table_new_from_locale(ctx, setlocale(LC_CTYPE, NULL), 0);
    if (table) {
      compose = xkb_compose_state_new(table, 0);
      xkb_compose_table_unref(table);
    }
  }
  xkb_context_unref(ctx);
  munmap(map, size);
}
static int repeat_key, delay_ms, interval_ms;
static gint64 repeat_at;
static uint32_t repeat_code;
static void repeat_info(void *d, struct wl_keyboard *k, int32_t rate,
                        int32_t delay) {
  interval_ms = rate > 0 && rate <= 1000 ? 1000 / rate : 0;
  delay_ms = delay;
  repeat_key = 0;
}
static void key(void *d, struct wl_keyboard *k, uint32_t serial, uint32_t time,
                uint32_t code, uint32_t down) {
  if (down || code == repeat_code)
    repeat_key = 0;
  if (!down || !state)
    return;
  xkb_keysym_t sym = xkb_state_key_get_one_sym(state, code + 8);
  if (compose &&
      xkb_compose_state_feed(compose, sym) == XKB_COMPOSE_FEED_ACCEPTED) {
    switch (xkb_compose_state_get_status(compose)) {
    case XKB_COMPOSE_COMPOSING:
      return;
    case XKB_COMPOSE_COMPOSED:
      sym = xkb_compose_state_get_one_sym(compose);
      break;
    case XKB_COMPOSE_CANCELLED:
      xkb_compose_state_reset(compose);
      if (sym != XKB_KEY_Escape)
        return;
      break;
    default:
      break;
    }
  }
  int value;
  if (sym == XKB_KEY_KP_Enter)
    sym = XKB_KEY_Return;
  bool ctrl = xkb_state_mod_name_is_active(state, XKB_MOD_NAME_CTRL,
                                           XKB_STATE_MODS_EFFECTIVE) > 0;
  if (ctrl &&
      (sym == XKB_KEY_BackSpace || xkb_keysym_to_lower(sym) == XKB_KEY_w))
    sym = DELETE_WORD;
  if (ctrl && sym == XKB_KEY_Delete)
    sym = DELETE_NEXT_WORD;
  switch (sym) {
  case DELETE_NEXT_WORD:
  case DELETE_WORD:
  case XKB_KEY_Escape:
  case XKB_KEY_Return:
  case XKB_KEY_Up:
  case XKB_KEY_Down:
  case XKB_KEY_Left:
  case XKB_KEY_Right:
  case XKB_KEY_BackSpace:
  case XKB_KEY_Delete:
  case XKB_KEY_Home:
  case XKB_KEY_End:
  case XKB_KEY_Page_Up:
  case XKB_KEY_Page_Down:
    value = -(int)sym;
    break;
  default:
    if (ctrl) {
      switch (xkb_keysym_to_lower(sym)) {
      case XKB_KEY_v:
        value = -XKB_KEY_XF86Paste;
        break;
      case XKB_KEY_a:
        value = -XKB_KEY_Select;
        break;
      case XKB_KEY_n:
        value = -XKB_KEY_Down;
        break;
      case XKB_KEY_p:
        value = -XKB_KEY_Up;
        break;
      case XKB_KEY_u:
        value = -XKB_KEY_Clear;
        break;
      default:
        return;
      }
    } else {
      value = xkb_keysym_to_utf32(sym);
      if (value < 32)
        return;
    }
  }
  if (ctrl && sym == XKB_KEY_Left)
    value = -WORD_LEFT;
  if (ctrl && sym == XKB_KEY_Right)
    value = -WORD_RIGHT;
  if ((sym == XKB_KEY_Left || sym == XKB_KEY_Right || sym == XKB_KEY_Home ||
       sym == XKB_KEY_End) &&
      xkb_state_mod_name_is_active(state, XKB_MOD_NAME_SHIFT,
                                   XKB_STATE_MODS_EFFECTIVE) > 0)
    value -= SHIFT_MASK;
  if (interval_ms && value != -XKB_KEY_XF86Paste &&
      sym != XKB_KEY_Return && sym != XKB_KEY_Escape &&
      xkb_keymap_key_repeats(xkb_state_get_keymap(state), code + 8)) {
    repeat_code = code;
    repeat_key = value;
    repeat_at = g_get_monotonic_time() + (gint64)delay_ms * 1000;
  }
  hovered = -1;
  g_queue_push_tail(&keys, GINT_TO_POINTER(value));
}
static void enter(void *d, struct wl_keyboard *k, uint32_t s,
                  struct wl_surface *w, struct wl_array *a) {
  lost_focus = false;
}
static void leave(void *d, struct wl_keyboard *k, uint32_t s,
                  struct wl_surface *w) {
  lost_focus = true;
  repeat_key = 0;
}
static void mods(void *d, struct wl_keyboard *k, uint32_t s, uint32_t a,
                 uint32_t b, uint32_t c, uint32_t g) {
  if (state)
    xkb_state_update_mask(state, a, b, c, 0, 0, g);
}
static struct wl_pointer *pointer;
static int logical_w, logical_h, visible_rows;
static int mouse_x, mouse_y, pressed = -1;
static bool on_panel;

static int row_top(int row) { return px(68 + panel.padding + 48 * row); }

static int pointer_row(void) {
  if (!on_panel || mouse_x < px(panel.padding) ||
      mouse_x >= W - px(panel.padding))
    return -1;
  for (int i = 0; i < visible_rows; i++) {
    int y = row_top(i);
    if (mouse_y >= y && mouse_y < y + px(48))
      return i;
  }
  return -1;
}

static void position(wl_fixed_t x, wl_fixed_t y) {
  mouse_x = floor(wl_fixed_to_double(x) * W / logical_w);
  mouse_y = floor(wl_fixed_to_double(y) * H / logical_h);
}

static void pointer_enter(void *d, struct wl_pointer *p, uint32_t serial,
                          struct wl_surface *target, wl_fixed_t x,
                          wl_fixed_t y) {
  if (cursor)
    wp_cursor_shape_device_v1_set_shape(
        cursor, serial, WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_DEFAULT);
  hovered = -1;
  on_panel = target == surface;
  position(x, y);
}

static void pointer_leave(void *d, struct wl_pointer *p, uint32_t serial,
                          struct wl_surface *target) {
  on_panel = false;
  pressed = -1;
}

static void motion(void *d, struct wl_pointer *p, uint32_t time, wl_fixed_t x,
                   wl_fixed_t y) {
  if (!on_panel)
    return;
  int old_x = mouse_x, old_y = mouse_y;
  position(x, y);
  if (mouse_x == old_x && mouse_y == old_y)
    return;
  int row = pointer_row();
  if (row == hovered)
    return;
  hovered = row;
  if (row < 0 || pressed >= 0)
    return;
  int last = GPOINTER_TO_INT(g_queue_peek_tail(&keys));
  if (last >= HOVER_ROW && last < CLICK_ROW)
    keys.tail->data = GINT_TO_POINTER(HOVER_ROW + row);
  else
    g_queue_push_tail(&keys, GINT_TO_POINTER(HOVER_ROW + row));
}

static void button(void *d, struct wl_pointer *p, uint32_t serial,
                   uint32_t time, uint32_t code, uint32_t state) {
  if (code != BTN_LEFT)
    return;
  int row = pointer_row();
  if (state == WL_POINTER_BUTTON_STATE_PRESSED) {
    pressed = row;
    if (!on_panel || mouse_y >= current->painted_height)
      g_queue_push_tail(&keys, GINT_TO_POINTER(OUTSIDE));
  } else {
    if (row >= 0 && row == pressed)
      g_queue_push_tail(&keys, GINT_TO_POINTER(CLICK_ROW + row));
    pressed = -1;
  }
}

// A wheel event must never move the selection.
static void axis(void *d, struct wl_pointer *p, uint32_t time, uint32_t axis,
                 wl_fixed_t amount) {}

static void caps(void *d, struct wl_seat *s, uint32_t flags) {
  static const struct wl_keyboard_listener listener = {.keymap = keymap,
                                                       .key = key,
                                                       .enter = enter,
                                                       .leave = leave,
                                                       .modifiers = mods,
                                                       .repeat_info =
                                                           repeat_info};
  static const struct wl_pointer_listener mouse = {.enter = pointer_enter,
                                                   .leave = pointer_leave,
                                                   .motion = motion,
                                                   .button = button,
                                                   .axis = axis};
  if (mouse_enabled && !pointer && (flags & WL_SEAT_CAPABILITY_POINTER)) {
    pointer = wl_seat_get_pointer(s);
    if (shapes)
      cursor = wp_cursor_shape_manager_v1_get_pointer(shapes, pointer);
    wl_pointer_add_listener(pointer, &mouse, NULL);
  } else if (pointer && !(flags & WL_SEAT_CAPABILITY_POINTER)) {
    if (cursor)
      wp_cursor_shape_device_v1_destroy(cursor);
    cursor = NULL;
    if (wl_pointer_get_version(pointer) >= WL_POINTER_RELEASE_SINCE_VERSION)
      wl_pointer_release(pointer);
    else
      wl_pointer_destroy(pointer);
    pointer = NULL;
    pointer_leave(NULL, NULL, 0, NULL);
  }
  static struct wl_keyboard *kbd;
  if (!kbd && (flags & WL_SEAT_CAPABILITY_KEYBOARD)) {
    kbd = wl_seat_get_keyboard(s);
    wl_keyboard_add_listener(kbd, &listener, NULL);
  }
}
static void seat_name(void *d, struct wl_seat *s, const char *name) {}
static int available_w, available_h;
static void preferred(void *d, struct wp_fractional_scale_v1 *f,
                      uint32_t scale) {
  if (!ready && scale >= 120 && scale <= 480)
    density = scale / 120.;
}
static void configure(void *d, struct zwlr_layer_surface_v1 *l, uint32_t serial,
                      uint32_t w, uint32_t h) {
  zwlr_layer_surface_v1_ack_configure(l, serial);
  if (!ready) {
    available_w = w ? w : 1920;
    available_h = h ? h : 1080;
    ready = 1;
  }
}
static void closed(void *d, struct zwlr_layer_surface_v1 *l) { exit(1); }
static void release(void *d, struct wl_buffer *b) {
  ((struct frame *)d)->busy = 0;
}
static pixman_image_t *solid(uint32_t rgb) {
  return pixman_image_create_solid_fill(
      &(pixman_color_t){((rgb >> 16) & 255) * 257, ((rgb >> 8) & 255) * 257,
                        (rgb & 255) * 257, 65535});
}
struct texture {
  finish effect;
  uint32_t *pixels;
  int height;
};
static struct texture search_bg, list_bg;

void apply_palette(palette theme) {
  if (ink)
    pixman_image_unref(ink);
  if (secondary)
    pixman_image_unref(secondary);
  colors = theme;
  search_bg.height = list_bg.height = 0;
  ink = solid(colors.foreground);
  secondary = solid(colors.muted);
}

void open_menu(const char *family, finish search, finish list, layout dimensions,
               bool mouse) {
  mouse_enabled = mouse;
  panel = dimensions;
  search_bg.effect = search;
  list_bg.effect = list;
  static const struct wl_registry_listener reg = {global, removed};
  static const struct wl_seat_listener seats = {.capabilities = caps,
                                                .name = seat_name};
  static const struct zwlr_layer_surface_v1_listener layers = {configure,
                                                               closed};
  static const struct wl_buffer_listener buffers = {release};
  display = wl_display_connect(NULL);
  if (!display)
    die("cannot connect to Wayland");
  struct wl_registry *r = wl_display_get_registry(display);
  wl_registry_add_listener(r, &reg, NULL);
  if (wl_display_roundtrip(display) < 0 || !seat || !shm || !compositor ||
      !shell)
    die("requires a Wayland compositor with layer-shell and a seat");
  wl_seat_add_listener(seat, &seats, NULL);
  if (clipboard)
    watch_clipboard(clipboard, seat);
  surface = wl_compositor_create_surface(compositor);
  struct zwlr_layer_surface_v1 *l = zwlr_layer_shell_v1_get_layer_surface(
      shell, surface, NULL, ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY, "lunch");
  zwlr_layer_surface_v1_add_listener(l, &layers, NULL);
  // Ask the compositor for the active output's usable logical size without
  // allocating a fullscreen buffer.
  if (viewporter && fractional) {
    static const struct wp_fractional_scale_v1_listener listener = {preferred};
    struct wp_fractional_scale_v1 *f =
        wp_fractional_scale_manager_v1_get_fractional_scale(fractional,
                                                            surface);
    wp_fractional_scale_v1_add_listener(f, &listener, NULL);
  }
  zwlr_layer_surface_v1_set_anchor(l, ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP |
                                          ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM |
                                          ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT |
                                          ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT);
  zwlr_layer_surface_v1_set_size(l, 0, 0);
  zwlr_layer_surface_v1_set_keyboard_interactivity(
      l, zwlr_layer_shell_v1_get_version(shell) >= 4
             ? ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_ON_DEMAND
             : ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_EXCLUSIVE);
  wl_surface_commit(surface);
  while (!ready)
    dispatch();
  double shorter = fmin(available_w, available_h);
  double scale = fmin(1.5, fmax(1, 1 + (shorter - 1080) / 2160));
  int full_height = panel_height(panel.rows);
  scale = fmin(scale, fmin((available_w - 24) / (double)panel.width,
                           (available_h - 24) / (double)full_height));
  if (scale < .4)
    die("output too small");
  int width = lround(panel.width * scale), height = lround(full_height * scale);
  zwlr_layer_surface_v1_set_anchor(l, 0);
  zwlr_layer_surface_v1_set_size(l, width, height);
  if (density != 1) {
    struct wp_viewport *v = wp_viewporter_get_viewport(viewporter, surface);
    wp_viewport_set_destination(v, width, height);
  }
  logical_w = width;
  logical_h = height;
  unit = scale * density;
  W = px(panel.width);
  H = px(full_height);
  const int SIZE = W * H * 4;
  // An input target behind the panel catches outside clicks without a
  // screen-sized buffer. Its transparent pixel is never repainted.
  bool backdrop = pointer && subcompositor && viewporter;
  int bytes = SIZE * 2 + (backdrop ? 4 : 0);
  int fd = memfd_create("picker", MFD_CLOEXEC);
  if (fd < 0 || ftruncate(fd, bytes))
    die("Wayland client failure");
  char *pixels =
      mmap(NULL, SIZE * 2, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  if (pixels == MAP_FAILED)
    die("Wayland client failure");
  struct wl_shm_pool *pool = wl_shm_create_pool(shm, fd, bytes);
  close(fd);
  for (int i = 0; i < 2; i++) {
    frames[i].buffer = wl_shm_pool_create_buffer(pool, i * SIZE, W, H, W * 4,
                                                 WL_SHM_FORMAT_ARGB8888);
    wl_buffer_add_listener(frames[i].buffer, &buffers, &frames[i]);
    frames[i].image = pixman_image_create_bits(
        PIXMAN_a8r8g8b8, W, H, (uint32_t *)(pixels + i * SIZE), W * 4);
  }
  if (backdrop) {
    struct wl_surface *bg = wl_compositor_create_surface(compositor);
    struct wl_subsurface *sub =
        wl_subcompositor_get_subsurface(subcompositor, bg, surface);
    wl_subsurface_place_below(sub, surface);
    int left = (available_w - width) / 2;
    int top = (available_h - height) / 2;
    wl_subsurface_set_position(sub, -left, -top);
    // Niri can route input to a below-parent subsurface before its parent.
    // Keep the two input regions disjoint in logical surface coordinates.
    struct wl_region *outside = wl_compositor_create_region(compositor);
    wl_region_add(outside, 0, 0, available_w, available_h);
    wl_region_subtract(outside, left, top, width, height);
    wl_surface_set_input_region(bg, outside);
    wl_region_destroy(outside);
    struct wp_viewport *viewport = wp_viewporter_get_viewport(viewporter, bg);
    wp_viewport_set_destination(viewport, available_w, available_h);
    struct wl_buffer *pixel = wl_shm_pool_create_buffer(pool, SIZE * 2, 1, 1, 4,
                                                        WL_SHM_FORMAT_ARGB8888);
    wl_surface_attach(bg, pixel, 0, 0);
    wl_surface_damage(bg, 0, 0, 1, 1);
    wl_surface_commit(bg);
  }
  wl_shm_pool_destroy(pool);
  if (!fcft_init(FCFT_LOG_COLORIZE_NEVER, false, FCFT_LOG_CLASS_ERROR))
    die("could not initialize fcft");
  char attrs[64];
  snprintf(attrs, sizeof attrs, "pixelsize=%d:weight=medium", px(17));
  label_font = fcft_from_name(1, &family, attrs);
  snprintf(attrs, sizeof attrs, "pixelsize=%d", px(22));
  query_font = fcft_from_name(1, &family, attrs);
  if (!label_font || !query_font)
    die("could not load sans-serif font");
}
// An abstract datagram socket exists exactly as long as the picker.
// A second invocation can queue a dismissal even during startup.
static int toggle_fd = -1;
void toggle_menu(const char *mode) {
  const char *display_name = getenv("WAYLAND_DISPLAY");
  const char *runtime = getenv("XDG_RUNTIME_DIR");
  struct sockaddr_un addr = {.sun_family = AF_UNIX};
  snprintf(addr.sun_path + 1, sizeof addr.sun_path - 1, "lunch-%u-%x-%x-%s",
           getuid(), g_str_hash(runtime ? runtime : ""),
           g_str_hash(display_name ? display_name : "wayland-0"), mode);
  toggle_fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
  int enable = 1;
  if (toggle_fd < 0 || setsockopt(toggle_fd, SOL_SOCKET, SO_PASSCRED, &enable,
                                  sizeof enable) < 0)
    die("cannot create toggle socket");
  socklen_t len =
      offsetof(struct sockaddr_un, sun_path) + 1 + strlen(addr.sun_path + 1);
  if (bind(toggle_fd, (struct sockaddr *)&addr, len) == 0)
    return;
  if (errno != EADDRINUSE)
    die("cannot bind toggle socket");
  if (sendto(toggle_fd, "x", 1, 0, (struct sockaddr *)&addr, len) == 1)
    exit(0);
  if (errno == ECONNREFUSED &&
      bind(toggle_fd, (struct sockaddr *)&addr, len) == 0)
    return;
  die("cannot dismiss existing menu");
}

static void receive_toggle(void) {
  union {
    struct cmsghdr align;
    char data[CMSG_SPACE(sizeof(struct ucred))];
  } control;
  char byte;
  struct iovec vec = {&byte, 1};
  struct msghdr msg = {.msg_iov = &vec,
                       .msg_iovlen = 1,
                       .msg_control = control.data,
                       .msg_controllen = sizeof control.data};
  if (recvmsg(toggle_fd, &msg, 0) != 1 || byte != 'x')
    return;
  struct cmsghdr *c = CMSG_FIRSTHDR(&msg);
  if (c && c->cmsg_level == SOL_SOCKET && c->cmsg_type == SCM_CREDENTIALS &&
      ((struct ucred *)CMSG_DATA(c))->uid == getuid())
    exit(1);
}

// Keep dispatching focus and dismissal events during a transfer. Queue
// subsequent keystrokes in order so Enter sees the pasted query.
static int read_line(int fd, char *data, int capacity) {
  struct pollfd fds[] = {{fd, POLLIN, 0},
                         {wl_display_get_fd(display), POLLIN, 0},
                         {toggle_fd, POLLIN, 0}};
  gint64 deadline = g_get_monotonic_time() + 50000;
  int used = 0;
  while (used < capacity) {
    if (GPOINTER_TO_INT(g_queue_peek_head(&keys)) == -(int)XKB_KEY_Escape)
      break;
    gint64 left = deadline - g_get_monotonic_time();
    if (left <= 0)
      break;
    int ready = poll(fds, 3, (left + 999) / 1000);
    if (ready < 0 && errno == EINTR)
      continue;
    if (ready <= 0)
      break;
    if (fds[2].revents)
      receive_toggle();
    if (fds[1].revents)
      dispatch();
    if (fds[0].revents) {
      ssize_t n = read(fd, data + used, capacity - used);
      if (n < 0 && errno == EINTR)
        continue;
      if (n < 0)
        break;
      if (!n)
        return used;
      char *end = memchr(data + used, '\n', n);
      if (end)
        return end - data;
      used += n;
    }
  }
  return 0;
}

int paste_clipboard(char *data, int capacity) {
  int pipefd[2];
  if (pipe2(pipefd, O_CLOEXEC) < 0)
    return 0;
  int sent = receive_clipboard(pipefd[1]);
  close(pipefd[1]);
  int len = sent && wl_display_flush(display) >= 0
                ? read_line(pipefd[0], data, capacity)
                : 0;
  close(pipefd[0]);
  return len;
}

int next_key(void) {
  while (g_queue_is_empty(&keys)) {
    if (repeat_key || toggle_fd >= 0) {
      if (wl_display_flush(display) < 0 && errno != EAGAIN)
        die("Wayland flush failed");
      struct pollfd fds[] = {
          {.fd = wl_display_get_fd(display), .events = POLLIN},
          {.fd = toggle_fd, .events = POLLIN}};
      // Buffer releases and other display events must not restart the delay.
      int timeout = -1;
      if (repeat_key) {
        gint64 left = repeat_at - g_get_monotonic_time();
        timeout = MAX(0, (left + 999) / 1000);
      }
      int ret = poll(fds, 2, timeout);
      if (ret < 0 && errno == EINTR)
        continue;
      if (ret < 0)
        die("keyboard poll failed");
      if (ret == 0) {
        repeat_at = g_get_monotonic_time() + interval_ms * 1000;
        return repeat_key;
      }
      if (fds[1].revents) {
        receive_toggle();
        continue;
      }
    }
    dispatch();
  }
  return GPOINTER_TO_INT(g_queue_pop_head(&keys));
}
void present(int remap) {
  // A queued click belongs to the rows visible at the time of the press.
  if (mouse_enabled && remap) {
    hovered = -1;
    pressed = -1;
    for (GList *link = keys.head, *next; link; link = next) {
      next = link->next;
      int k = GPOINTER_TO_INT(link->data);
      if (k >= HOVER_ROW && k < OUTSIDE)
        g_queue_delete_link(&keys, link);
    }
  }
  current->busy = 1;
  wl_surface_attach(surface, current->buffer, 0, 0);
  wl_surface_damage(surface, 0, 0, INT32_MAX, INT32_MAX);
  wl_surface_commit(surface);
  wl_display_flush(display);
}

void close_menu(void) {
  g_queue_clear(&keys);
  g_free(search_bg.pixels);
  g_free(list_bg.pixels);
  if (toggle_fd >= 0)
    close(toggle_fd);
  wl_display_disconnect(display);
  // Both desktop activation and direct exec inherit the launcher's policy.
  if (restore_thp)
    prctl(PR_SET_THP_DISABLE, 0, 0, 0, 0);
}

// Cache only textured areas. The search field survives list height changes.
static void prepare_texture(struct texture *bg, int top, int height) {
  finish f = bg->effect;
  // Grain alone is independent of panel height. Repeat a small strip.
  if (height && !f.glow)
    height = 64;
  if (!height || height == bg->height || (!f.glow && !f.grain))
    return;
  bg->pixels = g_realloc_n(bg->pixels, W * height, sizeof(uint32_t));
  bg->height = height;

  // Preblend the 64 levels of glow and grain into a temporary color table.
  uint32_t table[64][64];
  static const uint32_t tints[] = {[PLAIN] = 0,
                                   [GRAPHITE] = 0xffffff,
                                   [DUSK] = 0x8996e4,
                                   [VIOLET] = 0xab8ce7};
  for (int i = 0; i < 64; i++) {
    for (int j = 0; j < 64; j++) {
      float grain = f.grain * j / 63;
      uint32_t pixel = 0xff000000;
      for (int shift = 0; shift < 24; shift += 8) {
        int base = (colors.background >> shift) & 255;
        int tint = (tints[f.style] >> shift) & 255;
        float glow = f.glow * i / 63 * tint / 255;
        float value = 255 - (255 - base) * (1 - glow) * (1 - grain);
        pixel |= (uint32_t)(value + .5f) << shift;
      }
      table[i][j] = pixel;
    }
  }

  for (int i = 0; i < height; i++) {
    uint32_t *row = bg->pixels + i * W;
    float v = (float)i / height;
    float dy = f.style == VIOLET ? (1 - v) / .92f : v / 1.5f;
    float origin = f.style == VIOLET ? 1 : .04f;
    float step = 1 / (W * (f.style == VIOLET ? .90f : .96f));
    // Seed by position so typing and changing the list height never reshuffle
    // grain.
    uint32_t seed = (uint32_t)(top + i) * 2654435761u;
    for (int x = 0; x < W; x++) {
      seed ^= seed << 13;
      seed ^= seed >> 17;
      seed ^= seed << 5;
      float intensity = 0;
      if (f.glow) {
        intensity = 1 - v;
        if (f.style != GRAPHITE) {
          float dx = (x - origin * W) * step;
          intensity = 1 - sqrtf(dx * dx + dy * dy);
        }
      }
      unsigned noise = seed >> 24;
      row[x] =
          table[MAX(0, (int)(intensity * 63 + .5f))][noise * noise >> 10];
    }
  }
}

// Fill the middle spans directly. Only the corner pixels need coverage.
enum fill { SOLID, BORDER, BACKGROUND };
static void fill_rounded(int x, int y, int w, int h, int radius, uint32_t color,
                         enum fill fill) {
  uint32_t *pixels = pixman_image_get_data(current->image);
  int split = px(68);
  for (int i = 0; i < h; i++) {
    int edge = i < h - i - 1 ? i : h - i - 1;
    // The panel fill covers the interior of the straight border spans.
    if (fill == BORDER && edge >= MAX(1, radius)) {
      pixels[i * W] = pixels[i * W + W - 1] = color;
      continue;
    }
    double inset = 0;
    if (edge < radius) {
      double dy = radius - edge - .5;
      inset = radius - sqrt(radius * radius - dy * dy);
    }
    int off = (int)inset;
    uint32_t *row = pixels + (y + i) * W + x;
    int last = w - off - 1;
    uint32_t edges[] = {row[off], row[last]};
    int line = y + i;
    const struct texture *bg = line < split ? &search_bg : &list_bg;
    if (fill == BACKGROUND && bg->pixels) {
      int index = line < split ? line : line - split;
      memcpy(row + off, bg->pixels + (index % bg->height) * W + off,
             (last - off + 1) * sizeof(uint32_t));
    } else
      for (int k = off; k <= last; k++)
        row[k] = color;
    if (inset == off)
      continue;
    int a = (int)((1 - (inset - off)) * 255);
    for (int side = 0; side < 2; side++) {
      int k = side ? last : off;
      uint32_t mixed = 0;
      for (int shift = 0; shift < 32; shift += 8) {
        unsigned src = (row[k] >> shift) & 255,
                 dst = (edges[side] >> shift) & 255;
        mixed |= ((src * a + dst * (255 - a)) / 255) << shift;
      }
      row[k] = mixed;
    }
  }
}

static void rounded(int x, int y, int w, int h, int radius, uint32_t color) {
  fill_rounded(x, y, w, h, radius, color, SOLID);
}

void begin(int rows) {
  while (frames[0].busy && frames[1].busy)
    dispatch();
  visible_rows = rows;
  current = frames[0].busy ? &frames[1] : &frames[0];
  int h = px(panel_height(rows));
  int split = px(68);
  prepare_texture(&search_bg, 0, split);
  prepare_texture(&list_bg, split, h - split);
  int border = 1;
  // Only the rounded ends and rows exposed by shrinking need clearing.
  uint32_t *pixels = pixman_image_get_data(current->image);
  int radius = px(panel.radius);
  memset(pixels, 0, W * radius * sizeof(*pixels));
  memset(pixels + W * (h - radius), 0,
         W * (MAX(h, current->painted_height) - h + radius) * sizeof(*pixels));
  current->painted_height = h;
  fill_rounded(0, 0, W, h, radius, colors.border, BORDER);
  fill_rounded(border, border, W - 2 * border, h - 2 * border,
               MAX(0, radius - border), colors.background, BACKGROUND);
  if (rows)
    rounded(1, px(68), W - 2, 1, 0, colors.divider);
}

static void highlight(int y) {
  int inset = px(panel.padding);
  rounded(inset, y + px(1), W - 2 * inset, px(46), px(MIN(panel.radius, 10)),
          colors.highlight);
  // A compact return key on the active row.
  int x = W - px(panel.padding + 46);
  rounded(x, y + px(13), px(32), px(22), px(6), colors.keycap);
  uint32_t line = colors.symbol;
  int stroke = px(1.5);
  rounded(x + px(9), y + px(25), px(14), stroke, 0, line);
  rounded(x + px(23) - stroke, y + px(19), stroke, px(7), 0, line);
  for (int i = 0; i < px(4); i++) {
    rounded(x + px(9) + i, y + px(25) - i, stroke, stroke, 0, line);
    rounded(x + px(9) + i, y + px(25) + i, stroke, stroke, 0, line);
  }
}

static int advance_to(const struct fcft_text_run *run, int cursor) {
  int width = 0;
  for (size_t i = 0; i < run->count && run->cluster[i] < cursor; i++)
    width += run->glyphs[i]->advance.x;
  return width;
}

void draw_text(int row, const uint32_t *text, int len, int cursor, int anchor,
               int selected, int muted, const char *icon) {
  int y = row ? row_top(row - 1) : 0;
  int center = row ? y + px(24) : px(34);
  int x = px(panel.padding + 16);
  if (selected)
    highlight(y);
  if (icon) {
    int size = px(28);
    if (!draw_icon(current->image, icon, x, center - size / 2, size)) {
      for (int i = 0; i < 4; i++)
        rounded(x + px(3 + 12 * (i % 2)), center + px(-11 + 12 * (i / 2)),
                px(10), px(10), px(3), colors.muted);
    }
    x += px(44);
  }
  struct fcft_font *font = row ? label_font : query_font;
  int baseline = center + (font->ascent - font->descent) / 2;
  int caret = x;
  if (len) {
    struct fcft_text_run *run =
        fcft_rasterize_text_run_utf32(font, len, text, FCFT_SUBPIXEL_NONE);
    if (!run)
      die("fcft text shaping unavailable");
    int right = W - px(panel.padding + (selected ? 60 : 14));
    int left = x;
    if (!row) {
      int offset = advance_to(run, cursor);
      if (x + offset >= right)
        x = right - offset - px(2);
      caret = x + offset;
      if (anchor != cursor) {
        int other = x + advance_to(run, anchor);
        int start = fmax(left, fmin(other, caret));
        int end = fmin(right, fmax(other, caret));
        if (end > start)
          rounded(start, px(18), end - start, px(32), 0, colors.selection);
      }
    }
    pixman_region32_t clip;
    pixman_region32_init_rect(&clip, left - px(1), y, right - left + px(1),
                              row ? px(48) : px(68));
    pixman_image_set_clip_region32(current->image, &clip);
    pixman_region32_fini(&clip);
    for (size_t i = 0; i < run->count && x < right; i++) {
      const struct fcft_glyph *g = run->glyphs[i];
      pixman_image_composite32(
          PIXMAN_OP_OVER,
          g->is_color_glyph ? g->pix : (muted ? secondary : ink),
          g->is_color_glyph ? NULL : g->pix, current->image, 0, 0, 0, 0,
          x + g->x, baseline - g->y, g->width, g->height);
      x += g->advance.x;
    }
    pixman_image_set_clip_region32(current->image, NULL);
    fcft_text_run_destroy(run);
  }
  if (!row && anchor == cursor)
    rounded(caret - (muted ? px(4) : 0), px(20), px(2), px(28), 0,
            colors.accent);
}
