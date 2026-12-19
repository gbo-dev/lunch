#include <stdint.h>
#define DELETE_WORD 0x10000
#define DELETE_NEXT_WORD 0x10003
#define WORD_LEFT 0x10001
#define WORD_RIGHT 0x10002
#define SHIFT_MASK (1 << 20)
typedef struct {
  uint32_t background, foreground, accent, border, divider, muted, highlight,
      selection, keycap, symbol;
} palette;
void toggle_menu(const char *mode);
typedef struct {
  enum { PLAIN, GRAPHITE, DUSK, VIOLET } style;
  float glow, grain;
} finish;
typedef struct {
  int width, rows, padding, radius;
} layout;
void open_menu(const char *family, finish search, finish list, layout dimensions);
void apply_palette(palette theme);
void close_menu(void);
int next_key(void);
struct wl_data_device_manager;
struct wl_seat;
void watch_clipboard(struct wl_data_device_manager *manager, struct wl_seat *seat);
int receive_clipboard(int fd);
int paste_clipboard(char *data, int capacity);
void begin(int rows);
void draw_text(int row, const uint32_t *text, int len, int cursor, int anchor,
               int selected, int muted, const char *icon);
void present(void);
typedef struct application {
  char *name, *path, *id;
  char *keywords, *icon;
  struct application *next;
} application;
application *applications(int icons);
application *next_application(application *app);
void launch_application(const char *path);
