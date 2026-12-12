// Only loaded by the private, single-output Sway instance.
#define _GNU_SOURCE
#define WLR_USE_UNSTABLE
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <wlr/types/wlr_layer_shell_v1.h>
#include <wlr/types/wlr_output.h>

static struct wl_listener created, committed, presented, destroyed;
static struct wlr_layer_surface_v1 *layer;
static int pending;
static struct wl_listener done;
static void finish(struct wl_listener *l, void *d) {
  wl_list_remove(&created.link);
  wl_list_remove(&done.link);
}

static void record(char event, struct timespec t) {
  pid_t pid;
  wl_client_get_credentials(wl_resource_get_client(layer->resource), &pid, NULL,
                            NULL);
  printf("%d %c %ld%09ld\n", pid, event, t.tv_sec, t.tv_nsec);
  fflush(stdout);
}
static void now(char event) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  record(event, t);
}
static void protocol(void *data, enum wl_protocol_logger_type dir,
                     const struct wl_protocol_logger_message *msg) {
  if (layer && dir == WL_PROTOCOL_LOGGER_EVENT &&
      !strcmp(msg->message->name, "key") &&
      !strcmp(wl_resource_get_class(msg->resource), "wl_keyboard") &&
      msg->arguments[3].u)
    now('K');
}
static void commit(struct wl_listener *l, void *data) {
  struct wlr_surface *s = data;
  if (!s->buffer || !(s->current.committed & WLR_SURFACE_STATE_BUFFER))
    return;
  if (!presented.link.next)
    wl_signal_add(&layer->output->events.present, &presented);
  pending = 1;
  now('C');
}
static void present(struct wl_listener *l, void *data) {
  struct wlr_output_event_present *p = data;
  if (pending && p->presented) {
    record('P', p->when);
    pending = 0;
  }
}
static void destroy(struct wl_listener *l, void *data) {
  wl_list_remove(&committed.link);
  wl_list_remove(&destroyed.link);
  if (presented.link.next)
    wl_list_remove(&presented.link);
  presented.link.next = NULL;
  pending = 0;
  layer = NULL;
}
static void create(struct wl_listener *l, void *data) {
  layer = data;
  wl_signal_add(&layer->surface->events.commit, &committed);
  wl_signal_add(&layer->events.destroy, &destroyed);
}
struct wlr_layer_shell_v1 *wlr_layer_shell_v1_create(struct wl_display *d,
                                                     uint32_t v) {
  typeof(&wlr_layer_shell_v1_create) original =
      dlsym(RTLD_NEXT, "wlr_layer_shell_v1_create");
  struct wlr_layer_shell_v1 *shell = original(d, v);
  created.notify = create;
  done.notify = finish;
  wl_signal_add(&shell->events.destroy, &done);
  committed.notify = commit;
  presented.notify = present;
  destroyed.notify = destroy;
  wl_signal_add(&shell->events.new_surface, &created);
  wl_display_add_protocol_logger(d, protocol, NULL);
  return shell;
}
