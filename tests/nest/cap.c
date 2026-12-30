// Tests only. Hyprland asks its host for newer versions of some globals than gamescope has.
// Remember what is on offer, and ask for that instead.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdarg.h>
#include <string.h>
#include <wayland-client-core.h>
#include <wayland-util.h>
static uint32_t offered[4096];
struct pair { void (*add)(void *, void *, uint32_t, const char *, uint32_t); void (*gone)(void *, void *, uint32_t); };
static struct pair theirs;
static void add(void *d, void *r, uint32_t name, const char *iface, uint32_t version) {
  if (name < 4096) offered[name] = version;
  theirs.add(d, r, name, iface, version);
}
static void gone(void *d, void *r, uint32_t name) { theirs.gone(d, r, name); }
int wl_proxy_add_listener(struct wl_proxy *p, void (**impl)(void), void *data) {
  static int (*real)(struct wl_proxy *, void (**)(void), void *);
  static struct pair mine = {add, gone};
  if (!real) real = dlsym(RTLD_NEXT, "wl_proxy_add_listener");
  if (strcmp(wl_proxy_get_class(p), "wl_registry") || theirs.add) return real(p, impl, data);
  theirs = *(struct pair *)impl;
  return real(p, (void (**)(void))&mine, data);
}

struct wl_proxy *wl_proxy_marshal_flags(struct wl_proxy *p, uint32_t op, const struct wl_interface *iface, uint32_t version, uint32_t flags, ...) {
  static struct wl_proxy *(*real)(struct wl_proxy *, uint32_t, const struct wl_interface *, uint32_t, uint32_t, union wl_argument *);
  if (!real) real = dlsym(RTLD_NEXT, "wl_proxy_marshal_array_flags");
  union wl_argument a[20];
  memset(a, 0, sizeof a);
  // read the arguments off the request's own signature
  const struct wl_interface *self = *(const struct wl_interface **)p;
  const char *s = self->methods[op].signature;
  va_list v;
  va_start(v, flags);
  int n = 0;
  for (; *s && n < 20; s++) switch (*s) {
    case 'i': a[n++].i = va_arg(v, int32_t); break;
    case 'u': a[n++].u = va_arg(v, uint32_t); break;
    case 'f': a[n++].f = va_arg(v, wl_fixed_t); break;
    case 's': a[n++].s = va_arg(v, const char *); break;
    case 'o': a[n++].o = va_arg(v, struct wl_object *); break;
    case 'n': a[n++].o = va_arg(v, struct wl_object *); break;
    case 'a': a[n++].a = va_arg(v, struct wl_array *); break;
    case 'h': a[n++].h = va_arg(v, int32_t); break;
    default: break;
  }
  va_end(v);
  if (iface && !strcmp(self->name, "wl_registry") && a[0].u < 4096 && offered[a[0].u] && offered[a[0].u] < version) a[2].u = version = offered[a[0].u];
  return real(p, op, iface, version, flags, a);
}
