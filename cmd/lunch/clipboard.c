#include "ui.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <wayland-client.h>

static struct wl_data_offer *selection;

static void mime(void *data, struct wl_data_offer *offer, const char *type) {
  if (!strcasecmp(type, "text/plain;charset=utf-8") ||
      !strcmp(type, "UTF8_STRING") || (!data && !strcmp(type, "text/plain"))) {
    free(data);
    wl_data_offer_set_user_data(offer, strdup(type));
  }
}

static void offered(void *data, struct wl_data_device *device,
                    struct wl_data_offer *offer) {
  static const struct wl_data_offer_listener listener = {.offer = mime};
  wl_data_offer_add_listener(offer, &listener, NULL);
}

static void discard(struct wl_data_offer *offer) {
  if (offer) {
    free(wl_data_offer_get_user_data(offer));
    wl_data_offer_destroy(offer);
  }
}

static void selected(void *data, struct wl_data_device *device,
                     struct wl_data_offer *offer) {
  discard(selection);
  selection = offer;
}

// This data device only accepts clipboard transfers.
static void enter(void *data, struct wl_data_device *device, uint32_t serial,
                  struct wl_surface *surface, wl_fixed_t x, wl_fixed_t y,
                  struct wl_data_offer *offer) {
  discard(offer);
}
static void motion(void *data, struct wl_data_device *device, uint32_t time,
                   wl_fixed_t x, wl_fixed_t y) {}
static void ignore(void *data, struct wl_data_device *device) {}

void watch_clipboard(struct wl_data_device_manager *manager,
                     struct wl_seat *seat) {
  static const struct wl_data_device_listener listener = {.data_offer = offered,
                                                          .selection = selected,
                                                          .enter = enter,
                                                          .motion = motion,
                                                          .leave = ignore,
                                                          .drop = ignore};
  struct wl_data_device *device =
      wl_data_device_manager_get_data_device(manager, seat);
  wl_data_device_add_listener(device, &listener, NULL);
}

int receive_clipboard(int fd) {
  const char *type = selection ? wl_data_offer_get_user_data(selection) : NULL;
  if (!type)
    return 0;
  wl_data_offer_receive(selection, type, fd);
  return 1;
}
