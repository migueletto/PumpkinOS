#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <android/input.h>
#include <android_native_app_glue.h>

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

#define LOGI(...) ((void)__android_log_print(ANDROID_LOG_INFO, "PureC", __VA_ARGS__))

static void callback(int pe, void *data);
extern void malloc_init(void);
extern int libos_app_init(int pe);
extern int libos_start(int pe);

static window_provider_t window_provider;

struct texture_t {
  int width, height;
  uint8_t *buf;
};

typedef struct {
  int encoding, width, height, spixel, last_key;
  uint16_t x, y;
  uint32_t buttons;
  uint8_t *fb;
} android_window_t;

typedef struct {
  struct android_app *app;
  EGLDisplay display;
  EGLSurface surface;
  EGLContext context;
  int active;
} Engine;

static void init_egl(Engine *e) {
  const EGLint attribs[] = {
    EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
    EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
    EGL_BLUE_SIZE,  8,
    EGL_GREEN_SIZE, 8,
    EGL_RED_SIZE,   8,
    EGL_ALPHA_SIZE, 0,
    EGL_NONE
  };
  const EGLint ctx_attribs[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };

  EGLConfig config;
  EGLint num_configs;
  EGLint format;

  e->display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
  eglInitialize(e->display, NULL, NULL);
  eglChooseConfig(e->display, attribs, &config, 1, &num_configs);
  eglGetConfigAttrib(e->display, config, EGL_NATIVE_VISUAL_ID, &format);
  ANativeWindow_setBuffersGeometry(e->app->window, 0, 0, format);
  e->surface = eglCreateWindowSurface(e->display, config, e->app->window, NULL);
  e->context = eglCreateContext(e->display, config, EGL_NO_CONTEXT, ctx_attribs);
  eglMakeCurrent(e->display, e->surface, e->surface, e->context);
  e->active = 1;
}

static void term_egl(Engine *e) {
  if (e->display != EGL_NO_DISPLAY) {
    eglMakeCurrent(e->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (e->context != EGL_NO_CONTEXT) eglDestroyContext(e->display, e->context);
    if (e->surface != EGL_NO_SURFACE) eglDestroySurface(e->display, e->surface);
    eglTerminate(e->display);
  }
  e->display = EGL_NO_DISPLAY;
  e->context = EGL_NO_CONTEXT;
  e->surface = EGL_NO_SURFACE;
  e->active = 0;
}

static void handle_cmd(struct android_app *app, int32_t cmd) {
  Engine *e = (Engine *)app->userData;

  switch (cmd) {
    case APP_CMD_INIT_WINDOW:
      if (app->window != NULL) init_egl(e);
      break;
    case APP_CMD_TERM_WINDOW:
      term_egl(e);
      break;
    case APP_CMD_GAINED_FOCUS:
      e->active = (e->surface != EGL_NO_SURFACE);
      break;
    case APP_CMD_LOST_FOCUS:
      e->active = 0;
      break;
  }
}

static int32_t handle_input(struct android_app *app, AInputEvent *event) {
  if (AInputEvent_getType(event) == AINPUT_EVENT_TYPE_MOTION) {
    int32_t action = AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
    //int32_t x = (int32_t)AMotionEvent_getX(event, 0);
    //int32_t y = (int32_t)AMotionEvent_getY(event, 0);
    //int32_t width = ANativeWindow_getWidth(app->window);
    //int32_t height = ANativeWindow_getHeight(app->window);

    switch (action) {
      case AMOTION_EVENT_ACTION_DOWN:
        // triggered on initial contact (finger touch OR pen tip down)
        return 1;

      case AMOTION_EVENT_ACTION_MOVE:
        // contact moved across the screen
        return 1;

      case AMOTION_EVENT_ACTION_UP:
        // triggered on release (finger lifted OR pen tip lifted)
        return 1;

      case AMOTION_EVENT_ACTION_CANCEL:
        // gesture aborted by the system (e.g., notification shade pulled down)
        return 1;
    }
  }
  return 0;
}

void android_main(struct android_app *app) {
  Engine e;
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

  e.app = app;
  e.display = EGL_NO_DISPLAY;
  e.context = EGL_NO_CONTEXT;
  e.surface = EGL_NO_SURFACE;
  e.active = 0;

  app->userData = &e;
  app->onAppCmd = handle_cmd;
  app->onInputEvent = handle_input;

  pit_main(4, argv, callback, &e);
}

static window_t *android_create(int encoding, int *width, int *height, int xfactor, int yfactor, int rotate, int fullscreen, int software, char *driver, void *data) {
  android_window_t *window = NULL;

  if (encoding == ENC_RGBA) {
    if ((window = sys_calloc(1, sizeof(android_window_t))) != NULL) {
      window->encoding = encoding;
      window->width = *width;
      window->height = *height;
      window->spixel = sizeof(uint32_t);
      window->fb = sys_calloc(window->width * window->height, window->spixel);
      window->x = window->width / 2;
      window->y = window->height / 2;
      debug(DEBUG_ERROR, "Android", "window %dx%d", window->width, window->height);
      debug_close();
    }
  } else {
    debug(DEBUG_ERROR, "Android", "invalid window encoding %d", encoding);
  }

  return (window_t *)window;
}

static int android_destroy(window_t *_window) {
  android_window_t *window;
  int r = -1;

  window = (android_window_t *)_window;
  debug(DEBUG_TRACE, "Android", "destroy w=%p", window);

  if (window) {
    sys_free(window);
    r = 0;
  }

  return r;
}

static int android_render(window_t *_window) {
  Engine *e;

  debug(DEBUG_ERROR, "Android", "render");
  e = (Engine *)window_provider.data;
  if (e && e->active && e->display && e->surface) {
    glClearColor(1.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    eglSwapBuffers(e->display, e->surface);
  }

  return 0;
}

static texture_t *android_create_texture(window_t *_window, int width, int height) {
  android_window_t *window;
  texture_t *texture = NULL;

  window = (android_window_t *)_window;

  if (window) {
    if ((texture = sys_calloc(1, sizeof(texture_t))) != NULL) {
      texture->width = width;
      texture->height = height;
      if ((texture->buf = sys_calloc(texture->width * texture->height, window->spixel)) != NULL) {
        debug(DEBUG_TRACE, "Android", "create_texture size=%dx%d t=%p", width, height, texture);
      } else {
        sys_free(texture);
        texture = NULL;
      }
    }
  }

  return texture;
}

static int android_destroy_texture(window_t *_window, texture_t *texture) {
  android_window_t *window;
  int r = -1;

  window = (android_window_t *)_window;

  if (window && texture) {
    debug(DEBUG_TRACE, "Android", "destroy_texture t=%p", texture);
    if (texture->buf) sys_free(texture->buf);
    sys_free(texture);
  }

  return r;
}

static int android_update_texture(window_t *_window, texture_t *texture, uint8_t *raw) {
  android_window_t *window;

  window = (android_window_t *)_window;

  debug(DEBUG_TRACE, "Android", "update_texture t=%p raw=%p", texture, raw);
  if (window && texture) {
    sys_memcpy(texture->buf, raw, texture->width * texture->height * window->spixel);
  }

  return 0;
}

static int android_draw_texture_rect(window_t *_window, texture_t *texture, int tx, int ty, int w, int h, int x, int y) {
  android_window_t *window = (android_window_t *)_window;
  uint8_t *s, *d;
  uint32_t dx, dy;
  int spitch, dpitch, len, i, r = -1;

  debug(DEBUG_TRACE, "Android", "draw_texture_rect t=%p tpos=%d,%d tsize=%d,%d pos=%d,%d", texture, tx, ty, w, h, x, y);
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

      dx = (window->width - window->width) / 2;
      dy = (window->height - window->height) / 2;
      s = (uint8_t *)&texture->buf[(ty * texture->width + tx) * window->spixel];
      d = (uint8_t *)&window->fb[((dy + y) * window->width + dx + x) * window->spixel];
      spitch = texture->width * window->spixel;
      dpitch = window->width * window->spixel;
      len = w * window->spixel;
      r = 0;
      for (i = 0; i < h; i++) {
        sys_memcpy(d, s, len);
        s += spitch;
        d += dpitch;
      }
    } else {
      debug(DEBUG_ERROR, "Android", "invalid w/d %d,%d %dx%d %d,%d", tx, ty, w, h, x, y);
    }
  } else {
    debug(DEBUG_ERROR, "Android", "invalid %d,%d %dx%d %d,%d", tx, ty, w, h, x, y);
  }

  return r;
}

static int android_draw_texture(window_t *window, texture_t *texture, int x, int y) {
  return android_draw_texture_rect(window, texture, 0, 0, texture->width, texture->height, x, y);
}

static int android_update_texture_rect(window_t *_window, texture_t *texture, uint8_t *src, int tx, int ty, int w, int h) {
  android_window_t *window;
  uint8_t *s, *d;
  int pitch, len, i, r = -1;

  debug(DEBUG_TRACE, "Android", "update_texture_rect t=%p src=%p tpos=%d,%d tsize=%d,%d", texture, src, tx, ty, w, h);
  if (_window && texture && src && w > 0 && h > 0 && tx >= 0 && ty >= 0 && (tx+w) <= texture->width && (ty+h) <= texture->height) {
    window = (android_window_t *)_window;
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

static void android_status(window_t *_window, int *x, int *y, int *buttons) { 
  android_window_t *window = (android_window_t *)_window;

  debug(DEBUG_TRACE, "Android", "status w=%p x=%d y=%d buttons=%u", window, window->x, window->y, window->buttons);
  if (x) *x = window->x;
  if (y) *y = window->y;
  if (buttons) *buttons = window->buttons;
}   
    
static int android_event2(window_t *_window, int wait, int *arg1, int *arg2) {
  android_window_t *window = (android_window_t *)_window;
  Engine *e;
  struct android_poll_source *source;
  int events;
  int r = 0;

  if (window) {
    e = (Engine *)window_provider.data;
    while (ALooper_pollOnce(e->active ? 0 : -1, NULL, &events, (void **)&source) >= 0) {
      if (source) source->process(e->app, source);
      if (e->app->destroyRequested) {
        term_egl(e);
        return -1;
      }
    }
  }

  return r;
}

static void callback(int pe, void *data) {
  sys_memset(&window_provider, 0, sizeof(window_provider_t));
  window_provider.create = android_create;
  window_provider.destroy = android_destroy;
  window_provider.render = android_render;
  window_provider.create_texture = android_create_texture;
  window_provider.destroy_texture = android_destroy_texture;
  window_provider.update_texture = android_update_texture;
  window_provider.draw_texture = android_draw_texture;
  window_provider.draw_texture_rect = android_draw_texture_rect;
  window_provider.update_texture_rect = android_update_texture_rect;
  window_provider.status = android_status;
  window_provider.event2 = android_event2;
  window_provider.data = data;
  script_set_pointer(pe, WINDOW_PROVIDER, &window_provider);
  
  debug(DEBUG_INFO, "Android", "vfs_local_mount");
  vfs_local_mount("./vfs/", "/");
  debug(DEBUG_INFO, "Android", "libos_app_init");
  libos_app_init(0);
  debug(DEBUG_INFO, "Android", "libos_start");
  libos_start(0);
}
