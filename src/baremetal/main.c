#include "sys.h"
#include "main.h"
#include "script.h"
#include "disk.h"
#include "media.h"
#include "pwindow.h"
#include "malloc.h"
#include "vfs.h"
#include "vfslocal.h"
#include "bm.h"
#include "debug.h"

#define CURSORX 11
#define CURSORY 19

struct texture_t {
  int width, height;
  uint8_t *buf;
};

typedef struct {
  int encoding, width, height, spixel, last_key;
  uint16_t x, y;
  uint32_t buttons;
  uint8_t *fb;
  uint16_t fb_width, fb_height;
  uint8_t *key_mask;
  uint8_t last_key_mask[0x60];
  texture_t *saved;
  texture_t *cursor;
  int is_saved;
} baremetal_window_t;

static void callback(int pe, void *data);
extern void malloc_init(void);
extern int libos_app_init(int pe);
extern int libos_start(int pe);

static window_provider_t window_provider;

// 11x19 cursor defined in A,R,G,B pixels as uint32_t values (alpha 0xFF = opaque, 0x00 = transparent)
static const uint32_t pixels[209] = {
  0xFF000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
  0xFF000000, 0xFF000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
  0xFF000000, 0xFFFFFFFF, 0xFF000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
  0xFF000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFF000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
  0xFF000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFF000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
  0xFF000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFF000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
  0xFF000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFF000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
  0xFF000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFF000000, 0x00000000, 0x00000000, 0x00000000,
  0xFF000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFF000000, 0x00000000, 0x00000000,
  0xFF000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFF000000, 0x00000000,
  0xFF000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFF000000, 0xFF000000, 0xFF000000, 0xFF000000, 0xFF000000,
  0xFF000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFF000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFF000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
  0xFF000000, 0xFFFFFFFF, 0xFF000000, 0x00000000, 0xFF000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFF000000, 0x00000000, 0x00000000, 0x00000000,
  0xFF000000, 0xFF000000, 0x00000000, 0x00000000, 0xFF000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFF000000, 0x00000000, 0x00000000, 0x00000000,
  0xFF000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0xFF000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFF000000, 0x00000000, 0x00000000,
  0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0xFF000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFF000000, 0x00000000, 0x00000000,
  0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0xFF000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFF000000, 0x00000000,
  0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0xFF000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFF000000, 0x00000000,
  0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0xFF000000, 0xFF000000, 0x00000000, 0x00000000
};

int main(void) {
  int r;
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

  r = pit_main(4, argv, callback, NULL);
  baremetal_output("\x1", 1); // clear Baremetal's console screen

  return r;
}

static void cls(baremetal_window_t *window, uint32_t color) {
  uint32_t i, n, *p;

  p = (uint32_t *)window->fb;
  n = window->fb_width * window->fb_height;

  for (i = 0; i < n; i++) {
    p[i] = color;
  }
}

static window_t *baremetal_create(int encoding, int *width, int *height, int xfactor, int yfactor, int rotate, int fullscreen, int software, char *driver, void *data) {
  baremetal_window_t *window = NULL;

  if (encoding == ENC_RGBA) {
    if ((window = sys_calloc(1, sizeof(baremetal_window_t))) != NULL) {
      window->encoding = encoding;
      window->width = *width;
      window->height = *height;
      window->spixel = sizeof(uint32_t);
      window->fb = (uint8_t *)(*(uint64_t *)(0x5080));
      window->fb_width = *(uint16_t *)(0x5088);
      window->fb_height = *(uint16_t *)(0x508A);
      if (window->width > window->fb_width) window->width = window->fb_width;
      if (window->height > window->fb_height) window->height = window->fb_height;
      window->key_mask = (uint8_t *)baremetal_system(BAREMETAL_KEYMASK, 0, 0);
      window->saved = window_provider.create_texture((window_t *)window, CURSORX, CURSORY);
      window->cursor = window_provider.create_texture((window_t *)window, CURSORX, CURSORY);
      window->is_saved = 0;
      uint32_t *p = (uint32_t *)window->cursor->buf;
      for (int i = 0; i < CURSORX*CURSORY; i++) {
        p[i] = pixels[i];
      }
      window->x = window->width / 2;
      window->y = window->height / 2;
      debug(DEBUG_ERROR, "BARE", "framebuffer %dx%d", window->fb_width, window->fb_height);
      debug(DEBUG_ERROR, "BARE", "window %dx%d", window->width, window->height);

      // close debug so that printed messages do not clobber the screen
      debug_close();

      if (window->width < window->fb_width || window->height < window->fb_height) {
        // if the window is smaller than the screen, clear the screen with black
        cls(window, 0xFF000000);
      }
    }
  } else {
    debug(DEBUG_ERROR, "BARE", "invalid window encoding %d", encoding);
  }

  return (window_t *)window;
}

static int baremetal_destroy(window_t *_window) {
  baremetal_window_t *window;
  int r = -1;

  window = (baremetal_window_t *)_window;
  debug(DEBUG_TRACE, "BARE", "destroy w=%p", window);

  if (window) {
    if (window->saved) window_provider.destroy_texture(_window, window->saved);
    if (window->cursor) window_provider.destroy_texture(_window, window->cursor);
    sys_free(window);
    r = 0;
  }

  return r;
}

static int baremetal_render(window_t *_window) {
  debug(DEBUG_ERROR, "BARE", "render");
  return 0;
}

static texture_t *baremetal_create_texture(window_t *_window, int width, int height) {
  baremetal_window_t *window;
  texture_t *texture = NULL;

  window = (baremetal_window_t *)_window;

  if (window) {
    if ((texture = sys_calloc(1, sizeof(texture_t))) != NULL) {
      texture->width = width;
      texture->height = height;
      if ((texture->buf = sys_calloc(texture->width * texture->height, window->spixel)) != NULL) {
        debug(DEBUG_TRACE, "BARE", "create_texture size=%dx%d t=%p", width, height, texture);
      } else {
        sys_free(texture);
        texture = NULL;
      }
    }
  }

  return texture;
}

static int baremetal_destroy_texture(window_t *_window, texture_t *texture) {
  baremetal_window_t *window;
  int r = -1;

  window = (baremetal_window_t *)_window;

  if (window && texture) {
    debug(DEBUG_TRACE, "BARE", "destroy_texture t=%p", texture);
    if (texture->buf) sys_free(texture->buf);
    sys_free(texture);
  }

  return r;
}

static int baremetal_update_texture(window_t *_window, texture_t *texture, uint8_t *raw) {
  baremetal_window_t *window;

  window = (baremetal_window_t *)_window;

  debug(DEBUG_TRACE, "BARE", "update_texture t=%p raw=%p", texture, raw);
  if (window && texture) {
    sys_memcpy(texture->buf, raw, texture->width * texture->height * window->spixel);
  }

  return 0;
}

static int baremetal_copy_texture_rect(window_t *_window, texture_t *texture, int tx, int ty, int w, int h, int x, int y, int towin, int transp) {
  baremetal_window_t *window = (baremetal_window_t *)_window;
  uint8_t *s, *d;
  uint32_t *src, *dst, dx, dy;
  int spitch, dpitch, len, i, j, r = -1;

  debug(DEBUG_TRACE, "BARE", "draw_texture_rect t=%p tpos=%d,%d tsize=%d,%d pos=%d,%d", texture, tx, ty, w, h, x, y);
  if (window && texture && w > 0 && h > 0 && tx >= 0 && ty >= 0 && tx+w <= texture->width && ty+h <= texture->height &&
      x < window->width && y < window->height && x+w > 0 && y+h > 0) {

    if (x < 0) {
      tx -= x;
      w += x;
      x = 0;
    }

    if (y < 0) {
      ty -= y;
      h += y;
      y = 0;
    }

    if (w > 0 && h > 0) {
      if (x + w > window->width) {
        w = window->width - x;
      }

      if (y + h > window->height) {
        h = window->height - y;
      }

      dx = (window->fb_width - window->width) / 2;
      dy = (window->fb_height - window->height) / 2;
      s = (uint8_t *)&texture->buf[(ty * texture->width + tx) * window->spixel];
      d = (uint8_t *)&window->fb[((dy + y) * window->fb_width + dx + x) * window->spixel];
      src = (uint32_t *)s;
      dst = (uint32_t *)d;
      spitch = texture->width * window->spixel;
      dpitch = window->fb_width * window->spixel;
      len = w * window->spixel;
      r = 0;
      for (i = 0; i < h; i++) {
        if (towin) {
          if (transp) {
            // if drawing with transparency, draw only non-transparent pixels
            for (j = 0; j < w; j++) {
              if (src[j] & 0xFF000000) dst[j] = src[j];
            }
          } else {
            sys_memcpy(d, s, len);
          }
        } else {
          sys_memcpy(s, d, len);
        }
        s += spitch;
        d += dpitch;
        src = (uint32_t *)s;
        dst = (uint32_t *)d;
      }
    } else {
      debug(DEBUG_ERROR, "BARE", "invalid w/d %d,%d %dx%d %d,%d", tx, ty, w, h, x, y);
    }
  } else {
    debug(DEBUG_ERROR, "BARE", "invalid %d,%d %dx%d %d,%d", tx, ty, w, h, x, y);
  }

  return r;
}

static int baremetal_draw_texture_rect(window_t *_window, texture_t *texture, int tx, int ty, int w, int h, int x, int y) {
  baremetal_window_t *window = (baremetal_window_t *)_window;
  int r;

  if (window->is_saved) {
    // restore area behind cursor position
    baremetal_copy_texture_rect(_window, window->saved, 0, 0, CURSORX, CURSORY, window->x, window->y, 1, 0);
  }

  // draw the texture
  r = baremetal_copy_texture_rect(_window, texture, tx, ty, w, h, x, y, 1, 0);
  // save area behind cursor position
  baremetal_copy_texture_rect(_window, window->saved, 0, 0, CURSORX, CURSORY, window->x, window->y, 0, 0);
  // draw cursor
  baremetal_copy_texture_rect(_window, window->cursor, 0, 0, CURSORX, CURSORY, window->x, window->y, 1, 1);
  window->is_saved = 1;

  return r;
}

static int baremetal_draw_texture(window_t *window, texture_t *texture, int x, int y) {
  return baremetal_draw_texture_rect(window, texture, 0, 0, texture->width, texture->height, x, y);
}

static int baremetal_update_texture_rect(window_t *_window, texture_t *texture, uint8_t *src, int tx, int ty, int w, int h) {
  baremetal_window_t *window;
  uint8_t *s, *d;
  int pitch, len, i, r = -1;

  debug(DEBUG_TRACE, "BARE", "update_texture_rect t=%p src=%p tpos=%d,%d tsize=%d,%d", texture, src, tx, ty, w, h);
  if (_window && texture && src && w > 0 && h > 0 && tx >= 0 && ty >= 0 && (tx+w) <= texture->width && (ty+h) <= texture->height) {
    window = (baremetal_window_t *)_window;
    s = &src[(ty * texture->width + tx) * window->spixel];
    d = &texture->buf[(ty * texture->width + tx) * window->spixel];
    pitch = texture->width * window->spixel;
    len = w * window->spixel;
    for (i = 0; i < h; i++) {
      sys_memcpy(d, s, len);
      s += pitch;
      d += pitch;
    }
    r = 0;
  }

  return r;
}

static void baremetal_status(window_t *_window, int *x, int *y, int *buttons) { 
  baremetal_window_t *window = (baremetal_window_t *)_window;

  debug(DEBUG_TRACE, "BARE", "status w=%p x=%d y=%d buttons=%u", window, window->x, window->y, window->buttons);
  if (x) *x = window->x;
  if (y) *y = window->y;
  if (buttons) *buttons = window->buttons;
}   
    
static int check_button(baremetal_window_t *window, int code, int button, int *arg1, int *arg2) {
  int r = 0;

  if (window->key_mask[0x1D]) {
    if (window->key_mask[code] != window->last_key_mask[code]) {
      *arg1 = button;
      *arg2 = 1; // single click
      if (window->key_mask[code]) {
        r = WINDOW_BUTTONDOWN;
      } else {
        r = WINDOW_BUTTONUP;
      }
      window->last_key_mask[code] = window->key_mask[code];
    }
  }

  return r;
}

static int baremetal_event2(window_t *_window, int wait, int *arg1, int *arg2) {
  baremetal_window_t *window = (baremetal_window_t *)_window;
  int incr, x, y, r = 0;

  if (window) {
    incr = 1;
    y = window->y;
    x = window->x;

    // update cursor position using ctrl-up, ctrl-down, ctrl-left and ctrl-right arrow key combinations
    if (window->key_mask[0x1D]) {
      if (window->key_mask[0x48]) {
        if (y > incr) y -= incr;
      }
      if (window->key_mask[0x50]) {
        if (y < window->height - incr) y += incr;
      }
      if (window->key_mask[0x4B]) {
        if (x > incr) x -= incr;
      }
      if (window->key_mask[0x4D]) {
        if (x < window->width - incr) x += incr;
      }
    }

    // check if cursor position changed
    if (x != window->x || y != window->y) {
      if (window->is_saved) {
        // restore area behind old cursor position
        baremetal_copy_texture_rect(_window, window->saved, 0, 0, CURSORX, CURSORY, window->x, window->y, 1, 0);
      }
      window->is_saved = 1;
      // save area behind new cursor position
      baremetal_copy_texture_rect(_window, window->saved, 0, 0, CURSORX, CURSORY, x, y, 0, 0);
      // draw cursor at new position
      baremetal_copy_texture_rect(_window, window->cursor, 0, 0, CURSORX, CURSORY, x, y, 1, 1);
      window->x = x;
      window->y = y;
      *arg1 = window->x;
      *arg2 = window->y;
      r = WINDOW_MOTION;

    } else {
      // check if left button was clicked/released (simulated with ctrl-a)
      r = check_button(window, 0x1E, 1, arg1, arg2);
      // check if right button was clicked/released (simulated with ctrl-s)
      if (r == 0) r = check_button(window, 0x1F, 2, arg1, arg2);
    }
  }

  return r;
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
