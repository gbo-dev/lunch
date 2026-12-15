#include <pixman.h>

void set_icon_theme(const char *name);
int draw_icon(pixman_image_t *dst, const char *name, int x, int y, int size);
