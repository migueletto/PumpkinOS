#include <unistd.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <android/input.h>
#include <android_native_app_glue.h>
#include <android/asset_manager.h>
#include <android/configuration.h>
#include <jni.h>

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

#define MAX_EVENTS 16
#define MAX_KEYS   16

static void callback(int pe, void *data);
extern void malloc_init(void);
extern int libos_app_init(int pe);
extern int libos_app_finish(int pe);
extern int libos_start(int pe);
extern void pumpkin_update_single_app(int fullrefresh);
extern void pumpkin_set_battery(int level);

static window_provider_t window_provider;

typedef struct {
  int ev, arg1, arg2, arg3;
} event_t;

typedef struct {
  struct android_app *app;
  EGLDisplay display;
  EGLSurface surface;
  EGLContext context;
  int scale, offset_x, offset_y, max_x, max_y;
  int active, first;
  uint16_t x, y;
  uint32_t buttons;
  event_t events[MAX_EVENTS];
  int nev, iev, oev;
  char *path;
} Engine;

struct texture_t {
  GLuint tex;
  GLuint fbo;
  int width, height;
};

typedef struct {
  int code, x, y, w, h, down;
} keydef_t;

typedef struct {
  Engine *e;
  int width, height, spixel, updated;
  int fb_width, fb_height;
  uint16_t x, y;
  uint32_t buttons;
  keydef_t keys[MAX_KEYS];
  int nkeys;
  uint64_t last_battery_level;
} android_window_t;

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

  if (e->display == EGL_NO_DISPLAY) {
    e->display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    eglInitialize(e->display, NULL, NULL);
  }

  eglChooseConfig(e->display, attribs, &config, 1, &num_configs);
  eglGetConfigAttrib(e->display, config, EGL_NATIVE_VISUAL_ID, &format);
  ANativeWindow_setBuffersGeometry(e->app->window, 0, 0, format);

  if (e->context == EGL_NO_CONTEXT) {
    e->context = eglCreateContext(e->display, config, EGL_NO_CONTEXT, ctx_attribs);
  }

  e->surface = eglCreateWindowSurface(e->display, config, e->app->window, NULL);
  eglSurfaceAttrib(e->display, e->surface, EGL_SWAP_BEHAVIOR, EGL_BUFFER_PRESERVED);
  eglMakeCurrent(e->display, e->surface, e->surface, e->context);
  e->active = 1;

  if (!e->first) {
    pumpkin_update_single_app(1);
  }
  e->first = 0;
}

static void finish_egl(Engine *e, int finish) {
  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);
  eglSwapBuffers(e->display, e->surface);

  if (e->display != EGL_NO_DISPLAY) {
    eglMakeCurrent(e->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    e->display = EGL_NO_DISPLAY;
  }

  if (e->surface != EGL_NO_SURFACE) {
    eglDestroySurface(e->display, e->surface);
    e->surface = EGL_NO_SURFACE;
  }

  if (finish) {
    if (e->context != EGL_NO_CONTEXT) {
      eglDestroyContext(e->display, e->context);
      e->context = EGL_NO_CONTEXT;
    }
    eglTerminate(e->display);
  }

  e->active = 0;
}

static void handle_cmd(struct android_app *app, int32_t cmd) {
  Engine *e = (Engine *)app->userData;

  switch (cmd) {
    case APP_CMD_INIT_WINDOW:
      if (app->window != NULL) {
        debug(DEBUG_INFO, "Android", "init window");
        init_egl(e);
      }
      break;
    case APP_CMD_TERM_WINDOW:
      debug(DEBUG_INFO, "Android", "term window");
      finish_egl(e, 0);
      break;
    case APP_CMD_GAINED_FOCUS:
      e->active = (e->surface != EGL_NO_SURFACE);
      break;
    case APP_CMD_LOST_FOCUS:
      e->active = 0;
      break;
  }
}

static void put_event(Engine *e, int ev, int arg1, int arg2, int arg3) {
  if (e->nev < MAX_EVENTS) {
    e->events[e->iev].ev = ev;
    e->events[e->iev].arg1 = arg1;
    e->events[e->iev].arg2 = arg2;
    e->events[e->iev].arg3 = arg3;
    e->iev++;
    if (e->iev == MAX_EVENTS) e->iev = 0;
    e->nev++;
  }
}

static int get_event(Engine *e, int *arg1, int *arg2, int *arg3) {
  int ev = 0;

  if (e->nev) {
    ev = e->events[e->oev].ev;
    *arg1 = e->events[e->oev].arg1;
    *arg2 = e->events[e->oev].arg2;
    if (arg3) *arg3 = e->events[e->oev].arg3;
    e->oev++;
    if (e->oev == MAX_EVENTS) e->oev = 0;
    e->nev--;
  }

  return ev;
}

static int32_t handle_input(struct android_app *app, AInputEvent *event) {
  if (AInputEvent_getType(event) == AINPUT_EVENT_TYPE_MOTION) {

    int32_t rawAction = AMotionEvent_getAction(event);
    int32_t action = rawAction & AMOTION_EVENT_ACTION_MASK;
    int32_t index = (rawAction & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
    int32_t id = AMotionEvent_getPointerId(event, index);
    int32_t x = (int32_t)AMotionEvent_getX(event, index);
    int32_t y = (int32_t)AMotionEvent_getY(event, index);
    Engine *e = (Engine *)app->userData;
    debug(DEBUG_TRACE, "Android", "handle input action=%d index=%d id=%d at %d,%d", action, index, id, x, y);

    switch (action) {
      case AMOTION_EVENT_ACTION_DOWN:
      case AMOTION_EVENT_ACTION_POINTER_DOWN:
        if (x >= e->offset_x && y >= e->offset_y && x < e->max_x && y < e->max_y) {
          x = (x - e->offset_x) / e->scale;
          y = (y - e->offset_y) / e->scale;
          debug(DEBUG_TRACE, "Android", "action %s id=%d %d,%d", action == AMOTION_EVENT_ACTION_DOWN ? "down" : "pointer_down", id, x, y);
          put_event(e, WINDOW_BUTTONDOWN, x, y, id);
        }
        return 1;

      case AMOTION_EVENT_ACTION_MOVE:
        if (x >= e->offset_x && y >= e->offset_y && x < e->max_x && y < e->max_y) {
          x = (x - e->offset_x) / e->scale;
          y = (y - e->offset_y) / e->scale;
          put_event(e, WINDOW_MOTION, x, y, 0);
        }
        return 1;

      case AMOTION_EVENT_ACTION_UP:
      case AMOTION_EVENT_ACTION_POINTER_UP:
        if (x >= e->offset_x && y >= e->offset_y && x < e->max_x && y < e->max_y) {
          x = (x - e->offset_x) / e->scale;
          y = (y - e->offset_y) / e->scale;
          debug(DEBUG_TRACE, "Android", "action %s id=%d %d,%d", action == AMOTION_EVENT_ACTION_UP ? "up" : "pointer_up", id, x, y);
          put_event(e, WINDOW_BUTTONUP, x, y, id);
        }
        return 1;

      case AMOTION_EVENT_ACTION_CANCEL:
        put_event(e, -1, 0, 0, 0);
        return 1;
    }
  }
  return 0;
}

static void wait_app_window(Engine *e, int wait) {
  struct android_poll_source *source;
  int events, r;

  for (;;) {
    if (wait && e->app->window) break;
    if ((r = ALooper_pollOnce(-1, NULL, &events, (void **)&source)) < 0) break;
    if (r == 0) continue;
    if (source) source->process(e->app, source);
    if (e->app->destroyRequested != 0) break;
  }
}

void android_main(struct android_app *app) {
  char *argv[5], country[8], language[8];
  Engine e;

  argv[0] = "pit";
  argv[1] = "-s";
  argv[2] = "none";
  argv[3] = "dummy";
  argv[4] = NULL;

  debug_setsyslevel(NULL, DEBUG_INFO);
#if defined(BUILTIN_ALLOC)
  malloc_init();
#endif
#if defined(BUILTIN_FILEIO)
  disk_init();
#endif

  sys_memset(&e, 0, sizeof(Engine));
  e.app = app;
  e.display = EGL_NO_DISPLAY;
  e.context = EGL_NO_CONTEXT;
  e.surface = EGL_NO_SURFACE;
  e.first = 1;

  app->userData = &e;
  app->onAppCmd = handle_cmd;
  app->onInputEvent = handle_input;

#if defined(BUILTIN_FILEIO)
  e.path = "./vfs/";
#else
  if (app->activity->externalDataPath && app->activity->externalDataPath[0]) {
    sys_stat_t st;
    if (sys_stat(app->activity->externalDataPath, &st) == 0 && (st.mode & SYS_IFDIR)) {
      e.path = (char *)app->activity->externalDataPath;
    }
  }

  if (e.path == NULL) {
    e.path = (char *)app->activity->internalDataPath;
  }

  if (e.path != NULL && e.path[0]) {
    int len = sys_strlen(e.path);
    if (e.path[len-1] != '/') {
      char *s = sys_malloc(len+2);
      sys_strncpy(s, e.path, len);
      e.path[len] = '/';
      e.path[len+1] = 0;
    }
  }
#endif

  sys_memset(country, 0, sizeof(country));
  sys_memset(language, 0, sizeof(language));
  AConfiguration_getCountry(app->config, country);
  AConfiguration_getLanguage(app->config, language);
  sys_set_country(country);
  sys_set_language(language);

  wait_app_window(&e, 1);
  pit_main(4, argv, callback, &e);
  libos_app_finish(0);
  ANativeActivity_finish(app->activity);
  wait_app_window(&e, 0);
}

static window_t *android_create(int encoding, int *width, int *height, int xfactor, int yfactor, int rotate, int fullscreen, int software, char *driver, void *data) {
  android_window_t *window = NULL;

  if (encoding == ENC_RGB565) {
    if ((window = sys_calloc(1, sizeof(android_window_t))) != NULL) {
      window->e = (Engine *)window_provider.data;
      window->width = *width;
      window->height = *height;
      window->spixel = sizeof(uint32_t);
      window->x = window->width / 2;
      window->y = window->height / 2;

      glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
      glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
      glClear(GL_COLOR_BUFFER_BIT);

      //debug_close();
    }
  } else {
    debug(DEBUG_ERROR, "Android", "invalid window encoding %d", encoding);
  }

  return (window_t *)window;
}

static int android_destroy(window_t *window) {
  int r = -1;

  debug(DEBUG_TRACE, "Android", "destroy w=%p", window);

  if (window) {
    sys_free(window);
    r = 0;
  }

  return r;
}

static int android_render(window_t *_window) {
  android_window_t *window = (android_window_t *)_window;

  debug(DEBUG_ERROR, "Android", "render");
  if (window && window->updated && window->e && window->e->active && window->e->display && window->e->surface && window->e->app->window) {
    eglSwapBuffers(window->e->display, window->e->surface);
    window->updated = 0;
  }

  return 0;
}

static texture_t *android_create_texture(window_t *_window, int width, int height) {
  android_window_t *window = (android_window_t *)_window;
  texture_t *texture = NULL;


  if (window) {
    if ((texture = sys_calloc(1, sizeof(texture_t))) != NULL) {
      texture->width = width;
      texture->height = height;

      glGenTextures(1, &texture->tex);
      glBindTexture(GL_TEXTURE_2D, texture->tex);
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB565, width, height, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, NULL);

      glGenFramebuffers(1, &texture->fbo);
      glBindFramebuffer(GL_READ_FRAMEBUFFER, texture->fbo);
      glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture->tex, 0);
    }
  }

  return texture;
}

static int android_destroy_texture(window_t *_window, texture_t *texture) {
  android_window_t *window = (android_window_t *)_window;
  int r = -1;


  if (window && texture) {
    debug(DEBUG_TRACE, "Android", "destroy_texture t=%p", texture);
    if (texture->fbo) glDeleteFramebuffers(1, &texture->fbo);
    if (texture->tex) glDeleteTextures(1, &texture->tex);
    sys_free(texture);
  }

  return r;
}

static void calc_window(android_window_t *window) {
  int scale_x, scale_y;

  window->fb_width = ANativeWindow_getWidth(window->e->app->window);
  window->fb_height = ANativeWindow_getHeight(window->e->app->window);

  // compute the largest integer scale that fits inside the framebuffer
  scale_x = window->fb_width  / window->width;
  scale_y = window->fb_height / window->height;
  window->e->scale   = (scale_x < scale_y) ? scale_x : scale_y;
  if (window->e->scale < 1) {
    // prevent 0 scale if framebuffer is smaller than virtual resolution
    window->e->scale = 1;
  }

  // center the scaled virtual canvas inside the physical framebuffer
  window->e->offset_x = (window->fb_width  - (window->width  * window->e->scale)) / 2;
  window->e->offset_y = (window->fb_height - (window->height * window->e->scale)) / 2;
  window->e->max_x = window->e->offset_x + window->width  * window->e->scale;
  window->e->max_y = window->e->offset_y + window->height * window->e->scale;
}

static int android_update_texture(window_t *_window, texture_t *texture, uint8_t *raw) {
  android_window_t *window = (android_window_t *)_window;
  int r = -1;

  debug(DEBUG_TRACE, "Android", "update_texture t=%p raw=%p", texture, raw);
  if (window && texture) {
    if (window->e->app->window) {
      if (window->fb_width == 0) {
        calc_window(window);
      }
      glBindTexture(GL_TEXTURE_2D, texture->tex);
      glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, texture->width, texture->height, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, raw);
    }
    r = 0;
  }

  return r;
}

static int android_update_texture_rect(window_t *_window, texture_t *texture, uint8_t *src, int tx, int ty, int w, int h) {
  android_window_t *window = (android_window_t *)_window;
  uint16_t *start_pixel;
  int r = -1;

  if (window && texture && src && w > 0 && h > 0 && tx >= 0 && ty >= 0 && (tx+w) <= texture->width && (ty+h) <= texture->height) {
    if (window->e->app->window) {
      if (window->fb_width == 0) {
        calc_window(window);
      }
      glBindTexture(GL_TEXTURE_2D, texture->tex);
      glPixelStorei(GL_UNPACK_ROW_LENGTH, texture->width);
      start_pixel = ((uint16_t *)src) + (ty * texture->width + tx);
      glTexSubImage2D(GL_TEXTURE_2D, 0, tx, ty, w, h, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, start_pixel);
      glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    }
    r = 0;
  }

  return r;
}

static int android_draw_texture(window_t *_window, texture_t *texture, int x, int y) {
  android_window_t *window = (android_window_t *)_window;
  int dst_w, dst_h, dst_x, dst_y, top, bottom, r = -1;

  if (window && texture) {
    if (window->e->app->window) {
      // apply integer scale to texture size and (x, y) coordinates
      dst_w = texture->width  * window->e->scale;
      dst_h = texture->height * window->e->scale;
      dst_x = window->e->offset_x + (x * window->e->scale);
      dst_y = window->e->offset_y + (y * window->e->scale);

      // convert top-down Y to OpenGL bottom-up coordinates
      top    = window->fb_height - dst_y;
      bottom = window->fb_height - (dst_y + dst_h);

      // blit the texture
      glBindFramebuffer(GL_READ_FRAMEBUFFER, texture->fbo);
      glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
      glBlitFramebuffer(0, 0, texture->width, texture->height, dst_x, top, dst_x + dst_w, bottom, GL_COLOR_BUFFER_BIT, GL_NEAREST);
      window->updated = 1;
    }
    r = 0;
  }

  return r;
}

static int android_draw_texture_rect(window_t *_window, texture_t *texture, int tx, int ty, int w, int h, int x, int y) {
  android_window_t *window = (android_window_t *)_window;
  int dst_w, dst_h, dst_x, dst_y, top, bottom, r = -1;

  if (window && texture) {
    if (window->e->app->window) {
      // apply integer scale to sub-rectangle size (w, h) and destination (x, y) coordinates
      dst_w = w * window->e->scale;
      dst_h = h * window->e->scale;
      dst_x = window->e->offset_x + (x * window->e->scale);
      dst_y = window->e->offset_y + (y * window->e->scale);

      // convert top-down Y to OpenGL bottom-up coordinates
      top    = window->fb_height - dst_y;
      bottom = window->fb_height - (dst_y + dst_h);

      // blit the texture sub-rectangle
      glBindFramebuffer(GL_READ_FRAMEBUFFER, texture->fbo);
      glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
      glBlitFramebuffer(tx, ty, tx + w, ty + h, dst_x, top, dst_x + dst_w, bottom, GL_COLOR_BUFFER_BIT, GL_NEAREST);
      window->updated = 1;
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
    
static int get_battery_level(struct android_app *app) {
  ANativeActivity *activity = app->activity;
  JavaVM *vm = activity->vm;
  JNIEnv *env;
  int level, attached;
  jobject context, bm;
  jclass context_cls, bm_cls;
  jmethodID get_sys_svc, get_int_prop;
  jstring svc_name;
  jint res;

  env = NULL;
  attached = 0;
  res = (*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6);
  if (res == JNI_EDETACHED) {
    if ((*vm)->AttachCurrentThread(vm, &env, NULL) != JNI_OK) {
      return -1;
    }
    attached = 1;
  } else if (res != JNI_OK) {
    return -1;
  }

  context = activity->clazz;
  context_cls = (*env)->GetObjectClass(env, context);

  get_sys_svc = (*env)->GetMethodID(env, context_cls, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;");
  svc_name = (*env)->NewStringUTF(env, "batterymanager");
  bm = (*env)->CallObjectMethod(env, context, get_sys_svc, svc_name);

  level = -1;
  if (bm != NULL) {
    bm_cls = (*env)->GetObjectClass(env, bm);
    get_int_prop = (*env)->GetMethodID(env, bm_cls, "getIntProperty", "(I)I");
    level = (int)(*env)->CallIntMethod(env, bm, get_int_prop, 4);
    (*env)->DeleteLocalRef(env, bm_cls);
    (*env)->DeleteLocalRef(env, bm);
  }

  (*env)->DeleteLocalRef(env, svc_name);
  (*env)->DeleteLocalRef(env, context_cls);

  if (attached) {
    (*vm)->DetachCurrentThread(vm);
  }

  return level; // 0–100, or -1 if unavailable
}

static int check_key(android_window_t *window, int *x, int *y, int ev) {
  int i, r = 0;

  for (i = 0; i < window->nkeys; i++) {
    if (*x >= window->keys[i].x && *x < window->keys[i].x + window->keys[i].w &&
        *y >= window->keys[i].y && *y < window->keys[i].y + window->keys[i].h) {

      if (!window->keys[i].down && ev == WINDOW_BUTTONDOWN) {
        debug(DEBUG_TRACE, "Android", "key down %d", window->keys[i].code);
        window->keys[i].down = 1;
        *x = window->keys[i].code;
        *y = 0;
        r = WINDOW_KEYDOWN;
      } else if (window->keys[i].down && ev == WINDOW_BUTTONUP) {
        debug(DEBUG_TRACE, "Android", "key up %d", window->keys[i].code);
        window->keys[i].down = 0;
        *x = window->keys[i].code;
        *y = 0;
        r = WINDOW_KEYUP;
      }
      break;
    }
  }

  return r;
}

static int android_poll(window_t *_window, int wait) {
  android_window_t *window = (android_window_t *)_window;
  struct android_poll_source *source;
  uint64_t now;
  int level, events, r = 0;

  while (ALooper_pollOnce(wait, NULL, &events, (void**)&source) >= 0) {
    if (source != NULL) source->process(window->e->app, source);
    if (window->e->app->destroyRequested != 0) {
      return -1;
    }
    wait = 0;

    now = sys_get_clock();
    if ((now - window->last_battery_level) >= 300000) {
      level = get_battery_level(window->e->app);
      if (level >= 0) {
        pumpkin_set_battery(level);
      }
      window->last_battery_level = now;
    }
  }

  return r;
}

static int android_event2(window_t *_window, int wait, int *arg1, int *arg2) {
  android_window_t *window = (android_window_t *)_window;
  int arg3, r = 0;

  if (window) {
    if (!window->e->active) wait = -1;

    if (android_poll(_window, wait) == -1) {
      debug(DEBUG_INFO, "Android", "destroyRequested");
      finish_egl(window->e, 1);
      return -1;
    }

    r = get_event(window->e, arg1, arg2, &arg3);
    switch (r) {
      case WINDOW_MOTION:
        if (*arg2 < window->height - 64) {
          window->x = *arg1;
          window->y = *arg2;
        } else {
          r = 0;
        }
        break;
      case WINDOW_BUTTONDOWN:
        if (*arg2 < window->height - 64) {
          window->x = *arg1;
          window->y = *arg2;
          *arg1 = 1;
          *arg2 = 1; // single click
          window->buttons |= 1;
          debug(DEBUG_TRACE, "Android", "button down at %d,%d", window->x, window->y);
        } else {
          r = check_key(window, arg1, arg2, r);
        }
        break;
      case WINDOW_BUTTONUP:
        if (*arg2 < window->height - 64) {
          window->x = *arg1;
          window->y = *arg2;
          *arg1 = 1;
          *arg2 = 1; // single click
          window->buttons &= ~1;
          debug(DEBUG_TRACE, "Android", "button up at %d,%d", window->x, window->y);
        } else {
          r = check_key(window, arg1, arg2, r);
        }
        break;
      case -1:
        *arg1 = 1;
        *arg2 = 1; // single click
        window->buttons &= ~1;
        debug(DEBUG_TRACE, "Android", "button cancel at %d,%d", window->x, window->y);
        r = WINDOW_BUTTONUP;
        break;
      default:
        r = 0;
        break;
    }
  }

  return r;
}

static int android_defkey(window_t *_window, int code, int x, int y, int w, int h) {
  android_window_t *window = (android_window_t *)_window;
  int r = -1;

  if (window->nkeys < MAX_KEYS) {
    debug(DEBUG_INFO, "Android", "define key %d %d,%d,%d,%d", code, x, y, w, h);
    window->keys[window->nkeys].code = code;
    window->keys[window->nkeys].x = x;
    window->keys[window->nkeys].y = y;
    window->keys[window->nkeys].w = w;
    window->keys[window->nkeys].h = h;
    window->nkeys++;
    r = 0;
  }

  return r;
}

static int extract_asset(struct android_app *app, vfs_session_t *session, const char *dir, const char *filename) {
  AAsset *asset;
  vfs_file_t *f;
  char path[512];
  uint8_t buf[16384];
  int n, error, r = -1;

  sys_snprintf(path, sizeof(path), "%s/%s", dir, filename);

  if ((asset = AAssetManager_open(app->activity->assetManager, filename, AASSET_MODE_STREAMING)) != NULL) {
    if ((f = vfs_open(session, path, VFS_TRUNC | VFS_WRITE)) != NULL) {
      error = 0;
      while ((n = AAsset_read(asset, buf, sizeof(buf))) > 0) {
        debug(DEBUG_TRACE, "Android", "copying %d bytes", n);
        if (vfs_write(f, buf, n) != n) {
          debug(DEBUG_ERROR, "Android", "wrote less than %d bytes", n);
          error = 1;
          break;
        }
      }
      if (!error) r = 0;
      vfs_close(f);
    }
    AAsset_close(asset);
  }

  return r;
}

static void callback(int pe, void *data) {
  Engine *e = (Engine *)data;
  vfs_session_t *session;
  vfs_ent_t ent;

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
  window_provider.defkey = android_defkey;
  window_provider.data = e;
  script_set_pointer(pe, WINDOW_PROVIDER, &window_provider);

  debug(DEBUG_INFO, "Android", "external path [%s]", e->app->activity->externalDataPath);
  debug(DEBUG_INFO, "Android", "internal path [%s]", e->app->activity->internalDataPath);
  debug(DEBUG_INFO, "Android", "vfs_local_mount [%s]", e->path);
  vfs_local_mount((char *)e->path, "/");

  if ((session = vfs_open_session()) != NULL) {
    if (vfs_stat(session, "/app_install", &ent) == NULL) {
      debug(DEBUG_INFO, "Android", "creating app folders");
      vfs_mkdir(session, "/app_install");
      vfs_mkdir(session, "/app_storage");
      vfs_mkdir(session, "/app_card");
      vfs_mkdir(session, "/app_card/PALM");
      vfs_mkdir(session, "/app_card/PALM/Programs");
      debug(DEBUG_INFO, "Android", "extracting assets");
      extract_asset(e->app, session, "/app_install", "BOOT.prc");
      extract_asset(e->app, session, "/app_install", "Launcher.prc");
      extract_asset(e->app, session, "/app_install", "CompatDB.prc");
      extract_asset(e->app, session, "/app_install", "Preferences.prc");
    }
    vfs_close_session(session);
  }

  debug(DEBUG_INFO, "Android", "libos_app_init");
  libos_app_init(0);
  debug(DEBUG_INFO, "Android", "libos_start");
  libos_start(0);
}
