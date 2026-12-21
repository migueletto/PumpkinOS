#include <emscripten.h>

#include "sys.h"
#include "main.h"
#include "script.h"
#include "disk.h"
#include "media.h"
#include "pwindow.h"
#include "vfs.h"
#include "vfslocal.h"
#include "debug.h"

struct texture_t {
  int width, height;
  uint8_t *buf;
};

typedef struct {
  uint8_t from;
  uint8_t mods;
  uint8_t to;
} wasm_keymap_t;

typedef struct {
  int width, height, spixel;
  uint32_t mods, other;
  uint16_t x, y;
  uint32_t buttons;
  uint8_t *fb16;
  uint8_t *fb32;
  uint32_t lut[65536];
  wasm_keymap_t keymap[0x1000];
} wasm_window_t;

typedef struct {
  uint32_t type;
  uint32_t x;
  uint32_t y;
  uint32_t button;
} input_event_t;

static wasm_keymap_t keymap[] = {
  { '\'', WINDOW_MOD_SHIFT, '"' },
  { '1', WINDOW_MOD_SHIFT, '!' },
  { '2', WINDOW_MOD_SHIFT, '@' },
  { '3', WINDOW_MOD_SHIFT, '#' },
  { '4', WINDOW_MOD_SHIFT, '$' },
  { '5', WINDOW_MOD_SHIFT, '%' },
  { '7', WINDOW_MOD_SHIFT, '&' },
  { '8', WINDOW_MOD_SHIFT, '*' },
  { '9', WINDOW_MOD_SHIFT, '(' },
  { '0', WINDOW_MOD_SHIFT, ')' },
  { '-', WINDOW_MOD_SHIFT, '_' },
  { '=', WINDOW_MOD_SHIFT, '+' },
  { '\\', WINDOW_MOD_SHIFT, '|' },
  { '[', WINDOW_MOD_SHIFT, '{' },
  { ']', WINDOW_MOD_SHIFT, '}' },
  { '~', WINDOW_MOD_SHIFT, '^' },
  { '/', WINDOW_MOD_SHIFT, '?' },
  { ';', WINDOW_MOD_SHIFT, ':' },
  { '.', WINDOW_MOD_SHIFT, '>' },
  { ',', WINDOW_MOD_SHIFT, '<' },

  // keys with AltGr
  { 'q', WINDOW_MOD_RALT, '/' },
  { 'w', WINDOW_MOD_RALT, '?' },

  { 'a', WINDOW_MOD_SHIFT, 'A' },
  { 'b', WINDOW_MOD_SHIFT, 'B' },
  { 'c', WINDOW_MOD_SHIFT, 'C' },
  { 'd', WINDOW_MOD_SHIFT, 'D' },
  { 'e', WINDOW_MOD_SHIFT, 'E' },
  { 'f', WINDOW_MOD_SHIFT, 'F' },
  { 'g', WINDOW_MOD_SHIFT, 'G' },
  { 'h', WINDOW_MOD_SHIFT, 'H' },
  { 'i', WINDOW_MOD_SHIFT, 'I' },
  { 'j', WINDOW_MOD_SHIFT, 'J' },
  { 'k', WINDOW_MOD_SHIFT, 'K' },
  { 'l', WINDOW_MOD_SHIFT, 'L' },
  { 'm', WINDOW_MOD_SHIFT, 'M' },
  { 'n', WINDOW_MOD_SHIFT, 'N' },
  { 'o', WINDOW_MOD_SHIFT, 'O' },
  { 'p', WINDOW_MOD_SHIFT, 'P' },
  { 'q', WINDOW_MOD_SHIFT, 'Q' },
  { 'r', WINDOW_MOD_SHIFT, 'R' },
  { 's', WINDOW_MOD_SHIFT, 'S' },
  { 't', WINDOW_MOD_SHIFT, 'T' },
  { 'u', WINDOW_MOD_SHIFT, 'U' },
  { 'v', WINDOW_MOD_SHIFT, 'V' },
  { 'w', WINDOW_MOD_SHIFT, 'W' },
  { 'x', WINDOW_MOD_SHIFT, 'X' },
  { 'y', WINDOW_MOD_SHIFT, 'Y' },
  { 'z', WINDOW_MOD_SHIFT, 'Z' },

  { 'a', WINDOW_MOD_CTRL, 1 },
  { 'b', WINDOW_MOD_CTRL, 2 },
  { 'c', WINDOW_MOD_CTRL, 3 },
  { 'd', WINDOW_MOD_CTRL, 4 },
  { 'e', WINDOW_MOD_CTRL, 5 },
  { 'f', WINDOW_MOD_CTRL, 6 },
  { 'g', WINDOW_MOD_CTRL, 7 },
  { 'h', WINDOW_MOD_CTRL, 8 },
  { 'i', WINDOW_MOD_CTRL, 9 },
  { 'j', WINDOW_MOD_CTRL, 10 },
  { 'k', WINDOW_MOD_CTRL, 11 },
  { 'l', WINDOW_MOD_CTRL, 12 },
  { 'm', WINDOW_MOD_CTRL, 13 },
  { 'n', WINDOW_MOD_CTRL, 14 },
  { 'o', WINDOW_MOD_CTRL, 15 },
  { 'p', WINDOW_MOD_CTRL, 16 },
  { 'q', WINDOW_MOD_CTRL, 17 },
  { 'r', WINDOW_MOD_CTRL, 18 },
  { 's', WINDOW_MOD_CTRL, 19 },
  { 't', WINDOW_MOD_CTRL, 20 },
  { 'u', WINDOW_MOD_CTRL, 21 },
  { 'v', WINDOW_MOD_CTRL, 22 },
  { 'w', WINDOW_MOD_CTRL, 23 },
  { 'x', WINDOW_MOD_CTRL, 24 },
  { 'y', WINDOW_MOD_CTRL, 25 },
  { 'z', WINDOW_MOD_CTRL, 26 },

  { 0, 0, 0 }
};

EM_JS(void, init_platform, (int width, int height), {
  const canvas = document.getElementById('canvas');
  canvas.width = width;
  canvas.height = height;
  canvas.tabIndex = 0; 
  canvas.focus();
  window._ctx = canvas.getContext('2d');

  window._eventQueue = [];
  window._eventWakeup = null;

  const pushEvent = (type, e) => {
    if (type == 4 || type == 5) {
      if (['Space', 'ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight'].includes(e.code)) {
        e.preventDefault();
      }
      window._eventQueue.push({
        type,
        x: e.keyCode
      });
    } else {
      const rect = canvas.getBoundingClientRect();
      const scaleX = canvas.width  / rect.width;
      const scaleY = canvas.height / rect.height;
      window._eventQueue.push({
        type,
        x: Math.round((e.clientX - rect.left) * scaleX),
        y: Math.round((e.clientY - rect.top)  * scaleY),
        button: e.button
      });
    }

    if (window._eventWakeup) {
      const wakeup = window._eventWakeup;
      window._eventWakeup = null;
      wakeup();
    }
  };

  canvas.addEventListener('mousemove', e => pushEvent(1, e));
  canvas.addEventListener('mousedown', e => pushEvent(2, e));
  canvas.addEventListener('mouseup',   e => pushEvent(3, e));
  canvas.addEventListener('keydown',   e => pushEvent(4, e));
  canvas.addEventListener('keyup',     e => pushEvent(5, e));
});

EM_JS(int, get_event, (input_event_t *out_ev), {
  if (window._eventQueue.length === 0) return 0;

  let ev = window._eventQueue.shift();
  if (ev.type === 1) {
    while (
      window._eventQueue.length > 0 &&
      window._eventQueue[0].type === 1
    ) {
      ev = window._eventQueue.shift();
    }
  }

  HEAP32[(out_ev >> 2) + 0] = ev.type;
  HEAP32[(out_ev >> 2) + 1] = ev.x;
  HEAP32[(out_ev >> 2) + 2] = ev.y;
  HEAP32[(out_ev >> 2) + 3] = ev.button;
  return 1;
});

EM_ASYNC_JS(void, wait_event, (), {
  // don't sleep if events are already waiting in the queue
  if (window._eventQueue.length > 0) return;

  // schedule a single persistent rAF so rapid input events don't reset the vsync timer
  if (!window._vsyncPromise) {
    window._vsyncPromise = new Promise((resolve) => {
      requestAnimationFrame(() => {
        window._vsyncPromise = null;
        resolve();
      });
    });
  }

  const eventPromise = new Promise((resolve) => {
    window._eventWakeup = () => resolve();
  });

  await Promise.race([window._vsyncPromise, eventPromise]);
  window._eventWakeup = null;
});

EM_JS(int, draw_frame, (uint32_t *ptr, int width, int height), {
  const bytes = new Uint8ClampedArray(HEAPU8.buffer, ptr, width * height * 4);
  const img = new ImageData(bytes, width, height);
  window._ctx.putImageData(img, 0, 0);
});

static void callback(int pe, void *data);
extern void malloc_init(void);
extern int libos_app_init(int pe);
extern int libos_start(int pe);

static window_provider_t window_provider;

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

  return pit_main(4, argv, callback, NULL);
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
  uint32_t i, index;

  if (encoding == ENC_RGB565) {
    if ((window = sys_calloc(1, sizeof(wasm_window_t))) != NULL) {
      window->width = *width;
      window->height = *height;
      window->spixel = sizeof(uint16_t);
      window->fb16 = sys_calloc(window->width * window->height, window->spixel);
      window->fb32 = sys_calloc(window->width * window->height, sizeof(uint32_t));
      window->x = window->width / 2;
      window->y = window->height / 2;
      init_lut(window);
      for (i = 0; keymap[i].from; i++) {
        index = (keymap[i].mods << 8) | keymap[i].from;
        window->keymap[index] = keymap[i];
      }
      debug(DEBUG_INFO, "WASM", "window %dx%d", window->width, window->height);
      init_platform(window->width, window->height);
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
  wasm_window_t *window = (wasm_window_t *)_window;
  uint32_t i, count, *dst;
  uint16_t *src;

  debug(DEBUG_TRACE, "WASM", "render");
  dst = (uint32_t *)window->fb32;
  src = (uint16_t *)window->fb16;
  count = window->width * window->height;
  for (i = 0; i < count; i++) {
    dst[i] = window->lut[src[i]];
  }
  draw_frame(dst, window->width, window->height);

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
    r = 0;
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

      s = &texture->buf[(ty * texture->width + tx) * window->spixel];
      d = &window->fb16[(y * window->width + x) * window->spixel];
      spitch = texture->width * window->spixel;
      dpitch = window->width * window->spixel;
      len = w * window->spixel;
      for (i = 0; i < h; i++) {
        sys_memcpy(d, s, len);
        s += spitch;
        d += dpitch;
      }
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
  wasm_window_t *window;
  uint8_t *s, *d;
  int pitch, len, i, r = -1;
  
  debug(DEBUG_TRACE, "BARE", "update_texture_rect t=%p src=%p tpos=%d,%d tsize=%d,%d", texture, src, tx, ty, w, h);
  if (_window && texture && src && w > 0 && h > 0 && tx >= 0 && ty >= 0 && (tx+w) <= texture->width && (ty+h) <= texture->height) {
    window = (wasm_window_t *)_window;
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

static int map_key(wasm_window_t *window, input_event_t *ev) {
  int index, shift = 0, key = 0;

  switch (ev->x) {
    case 17: // ctrl
      if (ev->type == 4) {
        window->mods |= WINDOW_MOD_CTRL;
      } else {
        window->mods &= ~WINDOW_MOD_CTRL;
      }
      key = WINDOW_KEY_CTRL;
      break;
    case 16: // shift
      if (ev->type == 4) {
        window->mods |= WINDOW_MOD_SHIFT;
        window->other = 0;
      } else {
        window->mods &= ~WINDOW_MOD_SHIFT;
      }
      key = WINDOW_KEY_SHIFT;
      break;
    default:
      if (ev->type == 4) {
        if (window->mods & WINDOW_MOD_SHIFT) window->other = 1;
      } else {
        if (window->other && !(window->mods & WINDOW_MOD_SHIFT)) {
          window->mods |= WINDOW_MOD_SHIFT;
          shift = 1;
        }
        window->other = 0;
      }
      switch (ev->x) {
        case  33: key = WINDOW_KEY_PGUP; break;
        case  34: key = WINDOW_KEY_PGDOWN; break;
        case  35: key = WINDOW_KEY_END; break;
        case  36: key = WINDOW_KEY_HOME; break;
        case  37: key = WINDOW_KEY_LEFT; break;
        case  38: key = WINDOW_KEY_UP; break;
        case  39: key = WINDOW_KEY_RIGHT; break;
        case  40: key = WINDOW_KEY_DOWN; break;
        case  45: key = WINDOW_KEY_INS; break;
        case 112: key = WINDOW_KEY_F1; break;
        case 113: key = WINDOW_KEY_F2; break;
        case 114: key = WINDOW_KEY_F3; break;
        case 115: key = WINDOW_KEY_F4; break;
        case 116: key = WINDOW_KEY_F5; break;
        case 117: key = WINDOW_KEY_F6; break;
        case 118: key = WINDOW_KEY_F7; break;
        case 119: key = WINDOW_KEY_F8; break;
        case 120: key = WINDOW_KEY_F9; break;
        case 121: key = WINDOW_KEY_F10; break;
        case 122: key = WINDOW_KEY_F11; break;
        case 123: key = WINDOW_KEY_F12; break;
        default:
          if (ev->x < 256) {
            index = (window->mods << 8) | ev->x;
            if (window->keymap[index].to && (window->keymap[index].mods & window->mods)) {
              key = window->keymap[index].to;
            } else {
              key = ev->x;
            }
          }
          break;
      }

      if (shift) {
        window->mods &= ~WINDOW_MOD_SHIFT;
      }
      break;
  }

  return key;
}

static int wasm_event2(window_t *_window, int wait, int *arg1, int *arg2) {
  wasm_window_t *window = (wasm_window_t *)_window;
  input_event_t ev;
  int r = 0;

  if (window) {
    // get_event is non-blocking
    if (get_event(&ev)) {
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
          window->buttons |= ev.button;
          debug(DEBUG_TRACE, "WASM", "button %d down at %d,%d", ev.button, window->x, window->y);
          r = WINDOW_BUTTONDOWN;
          break;
        case 3: // mouse up
          *arg1 = ev.button;
          *arg2 = 1; // single click
          window->buttons &= ~ev.button;
          debug(DEBUG_TRACE, "WASM", "button %d up   at %d,%d", ev.button, window->x, window->y);
          r = WINDOW_BUTTONUP;
          break;
        case 4: // key down
          *arg1 = map_key(window, &ev);
          if (*arg1) {
            r = WINDOW_KEYDOWN;
          }
          break;
        case 5: // key up
          *arg1 = map_key(window, &ev);
          if (*arg1) {
            r = WINDOW_KEYUP;
          }
          break;
      }
    }

    // wait_event is blocking
    wait_event();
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
