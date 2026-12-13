#include "sys.h"
#include "main.h"
#include "disk.h"
#include "pwindow.h"
#include "malloc.h"
#include "script.h"
#include "vfs.h"
#include "vfslocal.h"
#include "debug.h"

static void callback(int pe, void *data);
extern void malloc_init(void);
extern int libos_app_init(int pe);
extern int libos_start(int pe);

int main(void) {
  char *argv[] = {
    "pit",
    "-s",
    "none"
    "dummy",
    NULL
  };
  debug_setsyslevel(NULL, 1);
  malloc_init();
  disk_init();
  pit_main(4, argv, callback, NULL);
  return 0;
}

static window_provider_t window_provider;

static window_t *baremetal_create(int encoding, int *width, int *height, int xfactor, int yfactor, int rotate, int fullscreen, int software, char *driver, void *data) {
  debug(DEBUG_INFO, "BARE", "baremetal_create %dx%d", *width, *height);
  return sys_malloc(16);
}

static int baremetal_destroy(window_t *_window) {
  if (_window) sys_free(_window);
  return 0;
}

static int baremetal_render(window_t *_window) {
  return 0;
}

static texture_t *baremetal_create_texture(window_t *_window, int width, int height) {
  return sys_malloc(16);
}

static int baremetal_destroy_texture(window_t *_window, texture_t *texture) {
  if (texture) sys_free(texture);
  return 0;
}

static int baremetal_update_texture(window_t *window, texture_t *texture, uint8_t *raw) {
  return 0;
}

static int baremetal_draw_texture(window_t *window, texture_t *texture, int x, int y) {
  return 0;
}

static int baremetal_draw_texture_rect(window_t *_window, texture_t *texture, int tx, int ty, int w, int h, int x, int y) {
  return 0;
}

static int baremetal_update_texture_rect(window_t *_window, texture_t *texture, uint8_t *src, int tx, int ty, int w, int h) {
  return 0;
}

static void baremetal_status(window_t *_window, int *x, int *y, int *buttons) { 
  if (x) *x = 0;
  if (y) *y = 0;
  if (buttons) *buttons = 0;
}   
    
static int baremetal_event2(window_t *_window, int wait, int *arg1, int *arg2) {
  return 0;
}

static void callback(int pe, void *data) {
  sys_memset(&window_provider, 0, sizeof(window_provider_t));
  window_provider.create = baremetal_create;
  window_provider.destroy = baremetal_destroy;
  window_provider.render = baremetal_render;
  window_provider.create_texture = baremetal_create_texture;
  window_provider.destroy_texture = baremetal_destroy_texture;
  window_provider.update_texture = baremetal_update_texture;
  window_provider.draw_texture = baremetal_draw_texture;
  window_provider.draw_texture_rect = baremetal_draw_texture_rect;
  window_provider.update_texture_rect = baremetal_update_texture_rect;
  window_provider.status = baremetal_status;
  window_provider.event2 = baremetal_event2;
  script_set_pointer(pe, WINDOW_PROVIDER, &window_provider);

  debug(DEBUG_INFO, "BARE", "vfs_local_mount");
  vfs_local_mount("./vfs/", "/");
  debug(DEBUG_INFO, "BARE", "libos_app_init");
  libos_app_init(0);
  debug(DEBUG_INFO, "BARE", "libos_start");
  libos_start(0);
}
