#include <emscripten.h>

#include "sys.h"
#include "main.h"
#include "script.h"
#include "disk.h"
#include "media.h"
#include "pwindow.h"
#include "malloc.h"
#include "vfs.h"
#include "vfslocal.h"
#include "debug.h"

struct texture_t {
  int width, height;
  uint8_t *buf;
};

typedef struct {
  int encoding, width, height, spixel, last_key;
  uint16_t x, y;
  uint32_t buttons;
  uint16_t *fb16;
  uint32_t *fb32;
  int needs_redraw;
  uint32_t lut[65536];
} wasm_window_t;

typedef struct {
  uint32_t type; // 1 = move, 2 = down, 3 = up
  uint32_t x;
  uint32_t y;
  uint32_t button;
} input_event_t;

EM_JS(void, init_platform, (int width, int height), {
  const canvas = document.getElementById('canvas');
  canvas.width = width;
  canvas.height = height;
  window._ctx = canvas.getContext('2d');

  window._eventQueue = [];
  window._eventWakeup = null;

  const pushEvent = (type, e) => {
    const canvas = document.getElementById('canvas');
    const rect = canvas.getBoundingClientRect();
    window._eventQueue.push({
      type,
      x: Math.round(e.clientX - rect.left),
      y: Math.round(e.clientY - rect.top),
      button: e.button
    });
    if (window._eventWakeup) {
      const wakeup = window._eventWakeup;
      window._eventWakeup = null;
      wakeup();
    }
  };

  canvas.addEventListener('mousemove', e => pushEvent(1, e));
  canvas.addEventListener('mousedown', e => pushEvent(2, e));
  canvas.addEventListener('mouseup',   e => pushEvent(3, e));
});

EM_JS(int, poll_event, (input_event_t *out_ev), {
  if (window._eventQueue.length === 0) return 0;
  const ev = window._eventQueue.shift();
  HEAP32[(out_ev >> 2) + 0] = ev.type;
  HEAP32[(out_ev >> 2) + 1] = ev.x;
  HEAP32[(out_ev >> 2) + 2] = ev.y;
  HEAP32[(out_ev >> 2) + 3] = ev.button;
  return 1;
});

EM_ASYNC_JS(int, present_and_wait, (uint32_t *ptr, int width, int height, bool has_new_frame), {
  if (has_new_frame) {
    const bytes = new Uint8ClampedArray(HEAPU8.buffer, ptr, width * height * 4);
    const img = new ImageData(bytes, width, height);
    window._ctx.putImageData(img, 0, 0);
  }

  // don't sleep if events are already waiting in the queue
  if (window._eventQueue.length > 0) return 0;

  // schedule a single persistent rAF so rapid input events don't reset the vsync timer
  if (!window._vsyncPromise) {
    window._vsyncPromise = new Promise((resolve) => {
      requestAnimationFrame(() => {
        window._vsyncPromise = null;
        resolve(1); // 1 = Vsync fired
      });
    });
  }

  const eventPromise = new Promise((resolve) => {
    window._eventWakeup = () => resolve(0); // 0 = Event arrived
  });

  const wakeReason = await Promise.race([window._vsyncPromise, eventPromise]);
  window._eventWakeup = null; // Clean up listener if vsync won the race
  return wakeReason;
});

static void callback(int pe, void *data);
extern void malloc_init(void);
extern int libos_app_init(int pe);
extern int libos_start(int pe);

static window_provider_t window_provider;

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
  debug_setsyslevel("WASM", 2);
  malloc_init();
  disk_init();

  r = pit_main(4, argv, callback, NULL);

  return r;
}

static void init_lut(wasm_window_t *window) {
  uint8_t r, g, b;
  uint32_t i;

  for (i = 0; i < 65536; i++) {
    r = ((i >> 11) & 0x1F) * 255 / 31;
    g = ((i >> 5)  & 0x3F) * 255 / 63;
    b = (i & 0x1F)         * 255 / 31;
    window->lut[i] = (0xFF000000U) | ((uint32_t)b << 16) | ((uint32_t)g << 8) | r;
  }
}

static window_t *wasm_create(int encoding, int *width, int *height, int xfactor, int yfactor, int rotate, int fullscreen, int software, char *driver, void *data) {
  wasm_window_t *window = NULL;

  if (encoding == ENC_RGB565) {
    if ((window = sys_calloc(1, sizeof(wasm_window_t))) != NULL) {
      window->encoding = encoding;
      window->width = *width;
      window->height = *height;
      window->spixel = sizeof(uint16_t);
      window->fb16 = sys_calloc(window->width * window->height, sizeof(uint16_t));
      window->fb32 = sys_calloc(window->width * window->height, sizeof(uint32_t));
      window->x = window->width / 2;
      window->y = window->height / 2;
      window->needs_redraw = 1;
      init_lut(window);
      debug(DEBUG_INFO, "WASM", "framebuffer %dx%d", window->width, window->height);
      debug(DEBUG_INFO, "WASM", "window %dx%d", window->width, window->height);
      init_platform(window->width, window->height);

      // close debug so that printed messages do not clobber the screen
      //debug_close();
    }
  } else {
    debug(DEBUG_ERROR, "WASM", "invalid window encoding %d", encoding);
  }

  return (window_t *)window;
}

static int wasm_destroy(window_t *_window) {
  wasm_window_t *window = (wasm_window_t *)_window;
  int r = -1;

  debug(DEBUG_TRACE, "WASM", "destroy w=%p", window);

  if (window) {
    if (window->fb16) sys_free(window->fb16);
    if (window->fb32) sys_free(window->fb32);
    sys_free(window);
    r = 0;
  }

  return r;
}

static int wasm_render(window_t *_window) {
  debug(DEBUG_INFO, "WASM", "render");
  return 0;
}

static texture_t *wasm_create_texture(window_t *_window, int width, int height) {
  wasm_window_t *window = (wasm_window_t *)_window;
  texture_t *texture = NULL;

  if (window) {
    if ((texture = sys_calloc(1, sizeof(texture_t))) != NULL) {
      texture->width = width;
      texture->height = height;
      if ((texture->buf = sys_calloc(texture->width * texture->height, window->spixel)) != NULL) {
        debug(DEBUG_TRACE, "WASM", "create_texture size=%dx%d t=%p", width, height, texture);
      } else {
        sys_free(texture);
        texture = NULL;
      }
    }
  }

  return texture;
}

static int wasm_destroy_texture(window_t *_window, texture_t *texture) {
  wasm_window_t *window = (wasm_window_t *)_window;
  int r = -1;

  if (window && texture) {
    debug(DEBUG_TRACE, "WASM", "destroy_texture t=%p", texture);
    if (texture->buf) sys_free(texture->buf);
    sys_free(texture);
  }

  return r;
}

static int wasm_update_texture(window_t *_window, texture_t *texture, uint8_t *raw) {
  wasm_window_t *window = (wasm_window_t *)_window;

  debug(DEBUG_TRACE, "WASM", "update_texture t=%p raw=%p", texture, raw);
  if (window && texture) {
    sys_memcpy(texture->buf, raw, texture->width * texture->height * window->spixel);
  }

  return 0;
}

static int wasm_draw_texture_rect(window_t *_window, texture_t *texture, int tx, int ty, int w, int h, int x, int y) {
  wasm_window_t *window = (wasm_window_t *)_window;
  uint8_t *s, *d;
  int spitch, dpitch, len, i, r = -1;

  debug(DEBUG_TRACE, "WASM", "draw_texture_rect t=%p tpos=%d,%d tsize=%d,%d pos=%d,%d", texture, tx, ty, w, h, x, y);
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

      s = (uint8_t *)&texture->buf[(ty * texture->width + tx) * window->spixel];
      d = (uint8_t *)&window->fb16[(y * window->width + x) * window->spixel];
      spitch = texture->width * window->spixel;
      dpitch = window->width * window->spixel;
      len = w * window->spixel;
      for (i = 0; i < h; i++) {
        sys_memcpy(d, s, len);
        s += spitch;
        d += dpitch;
      }
      window->needs_redraw = 1;
      r = 0;
    } else {
      debug(DEBUG_ERROR, "WASM", "invalid w/d %d,%d %dx%d %d,%d", tx, ty, w, h, x, y);
    }
  } else {
    debug(DEBUG_ERROR, "WASM", "invalid %d,%d %dx%d %d,%d", tx, ty, w, h, x, y);
  }

  return r;
}

static int wasm_draw_texture(window_t *window, texture_t *texture, int x, int y) {
  return wasm_draw_texture_rect(window, texture, 0, 0, texture->width, texture->height, x, y);
}

static int wasm_update_texture_rect(window_t *_window, texture_t *texture, uint8_t *src, int tx, int ty, int w, int h) {
  wasm_window_t *window = (wasm_window_t *)_window;
  uint8_t *s, *d;
  int pitch, len, i, r = -1;

  debug(DEBUG_TRACE, "WASM", "update_texture_rect t=%p src=%p tpos=%d,%d tsize=%d,%d", texture, src, tx, ty, w, h);
  if (_window && texture && src && w > 0 && h > 0 && tx >= 0 && ty >= 0 && (tx+w) <= texture->width && (ty+h) <= texture->height) {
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

static void wasm_status(window_t *_window, int *x, int *y, int *buttons) { 
  wasm_window_t *window = (wasm_window_t *)_window;

  debug(DEBUG_TRACE, "WASM", "status w=%p x=%d y=%d buttons=%u", window, window->x, window->y, window->buttons);
  if (x) *x = window->x;
  if (y) *y = window->y;
  if (buttons) *buttons = window->buttons;
}   

static void convert_rgb565_to_rgba(wasm_window_t *window, const uint16_t *restrict src, uint32_t *restrict dst, uint32_t count) {
  uint32_t i;

  for (i = 0; i < count; i++) {
    dst[i] = window->lut[src[i]];
  }
}

static int wasm_event2(window_t *_window, int wait, int *arg1, int *arg2) {
  wasm_window_t *window = (wasm_window_t *)_window;
  input_event_t ev;
  int wake_reason, r = 0;

  if (window) {
    if (poll_event(&ev)) {
      switch (ev.type) {
        case 1: // mouse move
          window->x = ev.x;
          window->y = ev.y;
          *arg1 = window->x;
          *arg2 = window->y;
          r = WINDOW_MOTION;
          break;
        case 2: // mouse down
          *arg1 = ev.button;
          *arg2 = 1; // single click
          debug(DEBUG_INFO, "WASM", "button %d down at %d,%d", ev.button, window->x, window->y);
          r = WINDOW_BUTTONDOWN;
          break;
        case 3: // mouse up
          *arg1 = ev.button;
          *arg2 = 1; // single click
          debug(DEBUG_INFO, "WASM", "button %d up   at %d,%d", ev.button, window->x, window->y);
          r = WINDOW_BUTTONUP;
          break;
      }
    }

    if (window->needs_redraw) {
      convert_rgb565_to_rgba(window, window->fb16, window->fb32, window->width * window->height);
    }
    wake_reason = present_and_wait(window->fb32, window->width, window->height, window->needs_redraw);
    window->needs_redraw = 0;

    // if woken by vsync (wake_reason == 1), render the next frame
    if (wake_reason == 1) {
      window->needs_redraw = 1;
    }
  }

  return r;
}

static void callback(int pe, void *data) {
  sys_memset(&window_provider, 0, sizeof(window_provider_t));
  window_provider.create = wasm_create;
  window_provider.destroy = wasm_destroy;
  window_provider.render = wasm_render;
  window_provider.create_texture = wasm_create_texture;
  window_provider.destroy_texture = wasm_destroy_texture;
  window_provider.update_texture = wasm_update_texture;
  window_provider.draw_texture = wasm_draw_texture;
  window_provider.draw_texture_rect = wasm_draw_texture_rect;
  window_provider.update_texture_rect = wasm_update_texture_rect;
  window_provider.status = wasm_status;
  window_provider.event2 = wasm_event2;
  script_set_pointer(pe, WINDOW_PROVIDER, &window_provider);

  debug(DEBUG_INFO, "WASM", "vfs_local_mount");
  vfs_local_mount("./vfs/", "/");
  debug(DEBUG_INFO, "WASM", "libos_app_init");
  libos_app_init(0);
  debug(DEBUG_INFO, "WASM", "libos_start");
  libos_start(0);
}
