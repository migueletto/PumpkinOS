#ifndef PUMPKIN_H
#define PUMPKIN_H

#include "script.h"
#include "pit_io.h"
#include "pwindow.h"
#include "audio.h"
#include "pfont.h"
#include "graphic.h"
#include "surface.h"
#include "gps.h"
#include "pumpkin_syscall_id.h"
#include "launch_serde.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BOOT_CREATOR  'BOOT'
#define BOOT_NAME     "BOOT"

#define PALMOS_PREFS_ID     1
#define PUMPKINOS_PREFS_ID  2
#define PUMPKINOS_PREFS_VERSION 1

#define APP_SCREEN_WIDTH  320
#define APP_SCREEN_HEIGHT 320

#define MAX_SERIAL  8

#define MISSING_SYMBOL_WIDTH 5  // XXX

#define BUTTONS_HEIGHT 64

#define MSG_KEY     1
#define MSG_BUTTON  2
#define MSG_MOTION  3
#define MSG_LAUNCH  4
#define MSG_PAUSE   5
#define MSG_RESUME  6
#define MSG_DISPLAY 7
#define MSG_RAISE   8
#define MSG_DEPLOY  9
#define MSG_KEYDOWN 10
#define MSG_KEYUP   11
#define MSG_WIDGET  12
#define MSG_NOTIFY  13
#define MSG_LAUNCHC 14
#define MSG_AUDIO   15
#define MSG_RAUDIO  16
#define MSG_WHEEL   17
#define MSG_USER    99

#define oemErrNotImplemented (oemErrorClass | 0x7EFF)

#ifndef IN
#define IN        debug(DEBUG_TRACE, PALMOS_MODULE, "%s begin", __FUNCTION__)
#define OUTV      debug(DEBUG_TRACE, PALMOS_MODULE, "%s end", __FUNCTION__)
#define OUTE(err) debug(err ? DEBUG_ERROR : DEBUG_TRACE, PALMOS_MODULE, "%s end err=0x%X", __FUNCTION__, err); PALMOS_MODERR(err)
#define OUT(err)  debug(err ? DEBUG_ERROR : DEBUG_TRACE, PALMOS_MODULE, "%s end err=0x%X", __FUNCTION__, err); return err
#define NOTIMPLV  debug(DEBUG_ERROR, PALMOS_MODULE, "%s not implemented", __FUNCTION__); PALMOS_MODERR(oemErrNotImplemented)
#define NOTIMPLP  NOTIMPLV; return NULL
#define NOTIMPLI  NOTIMPLV; return 0
#define NOTIMPL   NOTIMPLV; return oemErrNotImplemented
#endif

#define GRAFFITI_CAPS   13
#define GRAFFITI_NUMBER 14
#define GRAFFITI_SHIFT  15
#define GRAFFITI_PUNCT  16
#define GRAFFITI_SYMBOL 17

#define font6x10Idl 9110

#define font6x10Id  9010
#define font8x14Id  9011
#define font16x16Id 9012
#define font8x16Id  9013

#define sysFileTypePlugin 'plgi'
#define sysFileTypeWidget 'widg'

#define sysRsrcTypeDlib   'dlib'
#define sysRsrcTypeWinD   'wind'
#define sysRsrcTypeHeap   'heap'

#define armPluginType     'armp'
#define ArmEmulatorAlert  15001

#define sysAnyPluginId  0xFFFFFFFF

#define vchrPumpkinMin     0x4000
#define vchrPumpkinMax     0x40FF
#define vchrRefreshState   vchrPumpkinMin

#define sysAppLaunchFlagFork 0x8000

#define sysNotifyMaximumPriority 0x01
#define sysNotifyMediumPriority  0x80
#define sysNotifyMinimumPriority 0xFF

#define BITMAP_MAGIC 'Bitm'

#define PUMPKINOS "PumpkinOS"

#define minValue(a,b) (a) < (b) ? (a) : (b)
#define maxValue(a,b) (a) > (b) ? (a) : (b)

#define pLockKey               0
#define pLockModifiers         1
#define pBorderWidth           2
#define pBackgroundImage       3
#define pEnableSound           4

#define pMonoBackground        0
#define pMonoSelectedBorder    1
#define pMonoUnselectedBorder  2
#define pMonoLockedBorder      3
#define pColorBackground       4
#define pColorSelectedBorder   5
#define pColorUnselectedBorder 6
#define pColorLockedBorder     7

#define ssfnRscType 'ssfn'

#define PUMPKIN_FONT_FAMILY_SERIF       0
#define PUMPKIN_FONT_FAMILY_SANS        1
#define PUMPKIN_FONT_FAMILY_DECOR       2
#define PUMPKIN_FONT_FAMILY_MONOSPACE   3
#define PUMPKIN_FONT_FAMILY_HAND        4

#define PUMPKIN_FONT_STYLE_REGULAR      0
#define PUMPKIN_FONT_STYLE_BOLD         1
#define PUMPKIN_FONT_STYLE_ITALIC       2
#define PUMPKIN_FONT_STYLE_USRDEF1      4
#define PUMPKIN_FONT_STYLE_USRDEF2      8

#define TRAPS_SIZE 0x2000  // 4096 traps, 2 bytes each

#define MAX_DBIDS 8192

//#define RAM_BASE 0x10000000
#define RAM_BASE 0x00000000
#define ptr2addr(ram,p) ((p) ? (uint32_t)((uint8_t *)(p) - (uint8_t *)ram + RAM_BASE) : 0)
#define addr2ptr(ram,a) ((a) > RAM_BASE ? ((a) - RAM_BASE + ram) : NULL)
#define addr2uiptr(ram,a) ((a) > RAM_BASE ? ((a) - RAM_BASE + ram) : 0)

typedef struct {
  char name[dmDBNameLength];
  UInt16 code;
  UInt16 flags;
  Boolean hasParam;
  launch_union_t param;
  uint32_t (*pilot_main)(uint16_t code, void *param, uint16_t flags);
  UInt16 opendb;
} launch_request_t;

typedef struct {
  uint32_t type;
  union {
    launch_request_t launch;
  } data;
} client_request_t;

typedef void *(*pluginMainF)(void *p);

typedef struct {
  UInt32 type;
  UInt32 id;
  pluginMainF pluginMain;
} pumpkin_plugin_t;

typedef struct {
  UInt32 version;
  UInt32 value[64];
  RGBColorType color[32];
} PumpkinPreferencesType;

typedef struct pumpkin_httpd_t pumpkin_httpd_t;

typedef struct {
  UInt32 taskId;
  UInt16 cardNo;
  LocalID dbID;
  SysNotifyProcPtr callback;
  UInt32 callback_m68k;
  SysNotifyParamType *notify;
} notify_broadcast_t;

typedef enum {
  sto_key,
  dm_key,
  evt_key,
  fnt_key,
  frm_key,
  ins_key,
  fld_key,
  menu_key,
  sys_key,
  sysu_key,
  uic_key,
  win_key,
  pref_key,
  gps_key,
  vfs_key,
  kbd_key,
  clp_key,
  srm_key,
  ftr_key,
  key_key,
  snd_key,
  seltime_key,
  fatal_key,
  emu_key,
  charattr_key,
  data_key,
  emu2_key,
  sonylib_key,
  last_key
} local_storage_key_t;

typedef UInt32 PilotMainF(UInt16 cmd, MemPtr cmdPBP, UInt16 launchFlags);
Err SysAppLaunchEx(UInt16 cardNo, LocalID dbID, UInt16 launchFlags, UInt16 cmd, MemPtr cmdPBP, UInt32 *resultP, PilotMainF pilotMain);
uint32_t pumpkin_fork(void);
void pumpkin_app_crashed(void);

void *pumpkin_heap_base(void);
uint32_t pumpkin_heap_size(void);
void pumpkin_heap_margin(uint32_t margin);
void *pumpkin_heap_alloc(uint32_t size, char *tag);
void *pumpkin_heap_realloc(void *p, uint32_t size, char *tag);
void pumpkin_heap_free(void *p, char *tag);
void *pumpkin_heap_dup(void *p, uint32_t size, char *tag);
void pumpkin_heap_dump(void);
int pumpkin_heap_debug_access(uint32_t offset, uint32_t size, int read);

int pumpkin_global_init(script_engine_t *engine, window_provider_t *wp, audio_provider_t *ap, bt_provider_t *bt, gps_parse_line_f gps_parse_line);
int pumpkin_global_finish(void);
int pumpkin_set_local_storage(local_storage_key_t key, void *p);
void *pumpkin_get_local_storage(local_storage_key_t key);
void pumpkin_deploy_files(char *path, void (*callback)(void *data, char *msg), void *data);
void pumpkin_init_misc(void);
void pumpkin_send_deploy(void);
void pumpkin_local_refresh(void);
void pumpkin_set_spawner(int handle);
int pumpkin_is_spawner(void);
int pumpkin_get_spawner(void);
void pumpkin_set_window(window_t *w, int width, int height, int full_height);
void pumpkin_get_window(int *width, int *height);
void pumpkin_set_mode(int mode, int dia, int depth);
int pumpkin_get_mode(void);
void pumpkin_set_abgr(int abgr);
void pumpkin_set_display(int ptr, int width, int height);
void pumpkin_set_input(int num, int width, int height);
void pumpkin_set_density(int density);
int pumpkin_get_density(void);
void pumpkin_set_depth(int depth);
int pumpkin_get_depth(void);
void pumpkin_refresh_desktop(void);
void pumpkin_set_background(int depth, uint8_t r, uint8_t g, uint8_t b);
void pumpkin_set_border(int depth, int size, uint8_t rsel, uint8_t gsel, uint8_t bsel, uint8_t r, uint8_t g, uint8_t b);
void pumpkin_set_mono(int mono);
int pumpkin_get_encoding(void);
int pumpkin_get_current(void);
void pumpkin_set_fullrefresh(int fullrefresh);
void pumpkin_set_taskbar(int enabled);
void pumpkin_set_key(int key);
int pumpkin_reset_key(int key);

void pumpkin_set_obj(int pe, script_ref_t obj);
int pumpkin_get_boolean_option(char *name);
int pumpkin_get_integer_option(char *name);
uint32_t pumpkin_get_id_option(char *name);
char *pumpkin_get_string_option(char *name);

void pumpkin_set_secure(void *secure);
int pumpkin_http_get(char *url, int timeout, int (*callback)(int ptr, void *_data), void *data);
void pumpkin_http_abort(int handle);

int pumpkin_dia_enabled(void);
int pumpkin_dia_set_trigger(int trigger);
int pumpkin_dia_get_trigger(void);
int pumpkin_dia_set_state(int state);
int pumpkin_dia_get_state(void);
int pumpkin_dia_set_graffiti_state(int state);
int pumpkin_dia_get_taskbar_dimension(int *width, int *height);

int pumpkin_launcher(char *name, int width, int height);
int pumpkin_launch(launch_request_t *request);
int pumpkin_ps(int (*ps_callback)(int i, uint32_t id, char *name, int m68k, uint32_t heapUsed, uint32_t heapSize, void *data), void *data);
int pumpkin_kill(uint32_t tid);
int pumpkin_killed(void);
uint32_t pumpkin_get_trapsbase(void);
uint32_t pumpkin_get_taskid(void);
uint16_t pumpkin_get_app_locale(void);
LocalID pumpkin_get_app_localid(void);
UInt32 pumpkin_get_app_creator(void);
char *pumpkin_get_app_name(void);
DmOpenRef pumpkin_get_app_dbref(void);
uint32_t pumpkin_get_param_size(void);
void *pumpkin_get_exception(void);
void pumpkin_error_dialog(char *msg);
void pumpkin_fatal_error(int finish);
void pumpkin_generic_error(char *msg, int code);
void pumpkin_set_size(uint32_t creator, uint16_t width, uint16_t height);
void pumpkin_set_lasterr(Err err);
Err pumpkin_get_lasterr(void);
const char *pumpkin_error_msg(Err err);

void pumpkin_set_finish(int finish);
int pumpkin_must_finish(void);
void pumpkin_set_battery(int level);
int pumpkin_get_battery(void);
int pumpkin_is_launched(void);
int pumpkin_pause(int pause);
int pumpkin_is_paused(void);
void pumpkin_set_native_keys(int active);
int pumpkin_get_native_keys(void);
int pumpkin_set_lockable(int lockable);
int pumpkin_sys_event(void);
int pumpkin_event(int *key, int *mods, int *buttons, uint8_t *data, uint32_t *n, uint32_t usec);
void pumpkin_forward_msg(int i, int ev, int a1, int a2, int a3);
void pumpkin_forward_event(int i, EventType *event);
int pumpkin_event_peek(void);
void pumpkin_keymask(uint32_t keyMask);
void pumpkin_status(int *x, int *y, uint32_t *keyMask, uint32_t *modMask, uint32_t *buttonMask, uint64_t *extKeyMask);
int pumpkin_extkey_down(int key, uint64_t *extKeyMask);
void pumpkin_screen_dirty(WinHandle win, int x, int y, int w, int h);
void pumpkin_screen_copy(uint16_t *src, uint16_t y0, uint16_t y1);
surface_t *pumpkin_screen_lock(void **scr);
void pumpkin_screen_unlock(void *scr, int x0, int y0, int x1, int y1);
int pumpkin_change_display(int width, int height);
void pumpkin_calibrate(int restore);

void pumpkin_set_data(void *data);
void *pumpkin_get_data(void);
void pumpkin_set_subdata(void *data);
void *pumpkin_get_subdata(void);

typedef enum {
  dirtyRegionBegin,
  dirtyRegionEnd,
  dirtyRegionReset
} dirty_region_e;

void pumpkin_dirty_region_mode(dirty_region_e d);

AlertTemplateType *pumpkin_create_alert(void *h, uint8_t *p, uint32_t *dsize);
MenuBarType *pumpkin_create_menu(void *h, uint8_t *p, uint32_t *dsize);
FieldType *pumpkin_create_field(uint8_t *p, int *i);
ControlType *pumpkin_create_control(uint8_t *p, int *i);
void pumpkin_destroy_field(FieldType *fldP, Boolean freeMemory);
BitmapType *pumpkin_create_bitmap(void *h, uint8_t *p, uint32_t size, uint32_t type, int chain, uint32_t *dsize);
FontType *pumpkin_create_font(void *h, uint8_t *p, uint32_t size, uint32_t *dsize);
FontTypeV2 *pumpkin_create_fontv2(void *h, uint8_t *p, uint32_t size, uint32_t *dsize);
OmOverlaySpecType *pumpkin_create_overlay(void *h, uint8_t *p, uint32_t size, uint32_t *dsize);

void pumpkin_destroy_alert(void *p);
void pumpkin_destroy_menu(void *p);
void pumpkin_destroy_bitmap(void *p);
void pumpkin_destroy_font(void *p);
void pumpkin_destroy_fontv2(void *p);
void pumpkin_destroy_overlay(void *p);

void *pumpkin_encode_bitmap(void *p, uint32_t *size);

int pumpkin_script_create(void);
int pumpkin_script_init(int pe, uint32_t type, uint16_t id);
int pumpkin_script_destroy(int pe);
int pumpkin_script_create_obj(int pe, char *name);
int pumpkin_script_global_function(int pe, char *name, int (*f)(int pe));
int pumpkin_script_global_function_data(int pe, char *name, int (*f)(int pe, void *data), void *data);
int pumpkin_script_global_iconst(int pe, char *name, int value);
int pumpkin_script_global_iconst_value(int pe, char *name);
void *pumpkin_script_global_pointer_value(int pe, char *name);
int pumpkin_script_obj_function(int pe, script_ref_t obj, char *name, int (*f)(int pe));
int pumpkin_script_obj_boolean(int pe, script_ref_t obj, char *name, int value);
int pumpkin_script_obj_iconst(int pe, script_ref_t obj, char *name, int value);
int pumpkin_script_obj_sconst(int pe, script_ref_t obj, char *name, char *value);
char *pumpkin_script_call(int pe, char *function, char *s);
int pumpkin_script_run_string(int pe, char *s);
int pumpkin_script_run_file(int pe, char *s);
int pumpkin_script_get_last_error(int pe, char *buf, int max);
uint32_t pumpkin_script_engine_id(void);

int pumpkin_add_serial(char *descr, uint32_t creator, char *host, uint32_t port);
int pumpkin_info_serial(uint32_t id, char *host, int hlen, uint32_t *port);
int pumpkin_get_serial(uint32_t id, char **descr, uint32_t *creator);
int pumpkin_get_serial_by_creator(uint32_t *id, char **descr, uint32_t creator);
int pumpkin_num_serial(void);
int pumpkin_open_serial(uint32_t id);
int pumpkin_close_serial(uint32_t id);
int pumpkin_baud_serial(uint32_t id, uint32_t baud);
int pumpkin_word_serial(uint32_t id, char *word);

void pumpkin_load_plugins(void);
pumpkin_plugin_t *pumpkin_get_plugin(UInt32 type, UInt32 id);
void pumpkin_enum_plugins(UInt32 type, void (*callback)(pumpkin_plugin_t *plugin, void *data), void *data);

FontType *pumpkin_get_font(FontID font, UInt16 density);

int pumpkin_clipboard_add_text(char *text, int length);
int pumpkin_clipboard_append_text(char *text, int length);
int pumpkin_clipboard_get_text(char *text, int *length);
int pumpkin_clipboard_add_bitmap(BitmapType *bmp, int size);

int pumpkin_alarm_check(void);
int pumpkin_alarm_set(LocalID dbID, uint32_t t, uint32_t data);
int pumpkin_alarm_get(LocalID dbID, uint32_t *t, uint32_t *data);

void pumpkin_set_preference(UInt32 creator, UInt16 seq, void *p, UInt16 size, Boolean saved);
UInt16 pumpkin_get_preference(UInt32 creator, UInt16 seq, void *p, UInt16 size, Boolean saved);
void pumpkin_delete_preferences(UInt32 creator, Boolean saved);
void pumpkin_delete_registry(UInt32 creator);

void pumpkin_set_osversion(int version);
int pumpkin_get_default_osversion(void);
int pumpkin_get_osversion(void);
void pumpkin_set_m68k(int m68k);
int pumpkin_is_m68k(void);
void pumpkin_set_pace(int pace);
int pumpkin_is_pace(void);
uint32_t pumpkin_get_flags(void);

pumpkin_httpd_t *pumpkin_httpd_create(UInt16 port, UInt16 scriptId, char *worker, char *root, void *data, Boolean (*idle)(void *data));
int pumpkin_httpd_destroy(pumpkin_httpd_t *h);
int pumpkin_httpd_status(pumpkin_httpd_t *h);

UInt32 pumpkin_next_char(UInt8 *s, UInt32 i, UInt32 len, UInt32 *w);
UInt8 pumpkin_map_char(UInt32 w, FontType **f);

UInt32 pumpkin_s2id(UInt32 *ID, char *s);
char *pumpkin_id2s(UInt32 ID, char *s);
uint32_t pumpkin_dt(void);
int pumpkin_getstr(char **s, uint8_t *p, int i);

void pumpkin_save_bitmap(BitmapType *bmp, UInt16 density, Coord wWidth, Coord wHeight, Coord width, Coord height, char *filename);
void pumpkin_save_bmp(char *dbname, UInt32 type, UInt16 id, char *filename);
void pumpkin_save_surface(surface_t *surface, char *filename);

int32_t pumpkin_event_timeout(int32_t t);

int pumpkin_dbid_get(uint32_t dbid);
int pumpkin_dbid_set(uint32_t dbid, int value, char *label);
uint32_t pumpkin_dbid_new(char *label);

uint32_t pumpkin_get_trap_address(uint16_t trap);
int pumpkin_set_trap_address(uint16_t trap, uint32_t address);

MemPtr MemHandleLockEx(MemHandle h, Boolean decoded);
Err MemHandleUnlockEx(MemHandle h, UInt16 *lockCount);
MemHandle DmGetMyResource(DmResType type, DmResID resID);
Err DmResourceType(MemHandle resourceH, DmResType *resType, DmResID *resID);
MemHandle DmNewRecordEx(DmOpenRef dbP, UInt16 *atP, UInt32 size, void *p, UInt32 uniqueID, UInt16 attr, Boolean setAttr, Boolean attach);
MemHandle DmGetResourceDecoded(DmResType type, DmResID resID);
UInt16 DmFindResourceID(DmOpenRef dbP, UInt16 resID, UInt16 idIndex);
void *DmExtractResource(DmResType type, DmResID resID, Boolean firstOnly, UInt32 *size);
MemHandle MemLocalIDToHandle(LocalID local);
void DmSync(void);
Err DmSyncDatabase(DmOpenRef dbRef);
DmOpenRef DmOpenDatabaseEx(UInt16 cardNo, LocalID dbID, UInt16 mode, Boolean searchOverlay);
Err DmCreateDatabaseFromImageEx(MemPtr bufferP, UInt32 bufferSize);

Char *StrDup(const Char *src);
Int16 StrNPrintF(Char *s, UInt16 size, const Char *formatStr, ...);
Int16 StrVNPrintF(Char *s, UInt16 size, const Char *formatStr, sys_va_list arg);

ColorTableType *WinInitColors(Boolean ui);
void WinCopyWindow(WinHandle src, WinHandle dst, RectangleType *rect, Coord dstX, Coord dstY);
void WinBlitBitmap(BitmapType *bitmapP, WinHandle wh, const RectangleType *rect, Coord x, Coord y, WinDrawOperation mode, Boolean text);
void WinSaveRectangle(WinHandle dstWin, const RectangleType *srcRect);
void WinRestoreRectangle(WinHandle srcWin, const RectangleType *dstRect);
void WinSetClipingBounds(WinHandle win, const RectangleType *rP);
void WinSendWindowEvents(WinHandle wh);
void WinSetDisplayExtent(Coord extentX, Coord extentY);
void WinAdjustCoords(Coord *x, Coord *y);
void WinAdjustCoordsInv(Coord *x, Coord *y);
void WinLegacyGetAddr(UInt32 *startAddr, UInt32 *endAddr);
Int16 WinGetBorderRect(WinHandle wh, RectangleType *rect);
UInt16 WinGetRealCoordinateSystem(void);
surface_t *WinCreateSurface(WinHandle wh, RectangleType *rect);
void WinGetPosition(WinHandle winH, Coord *x, Coord *y);
void UIColorResetTable(UInt16 depth);
void UIColorGetDefaultTableEntryRGB(UInt16 depth, UIColorTableEntries which, RGBColorType *rgbP);
void *UIColorSaveTable(void);
void UIColorRestoreTable(void *p);
RGBColorType *WinGetPalette(UInt16 n);
WinDrawOperation WinGetDrawMode(void);
void WinConvertToDisplay(WinHandle wh, Coord *x, Coord *y);
void WinSetAsciiText(Boolean asciiText);
void WinPaintBitmapEx(BitmapPtr bitmapP, Coord x, Coord y, Boolean best, Boolean checkAddr);
char *WinGetDescr(WinHandle wh, char *buf, UInt16 size);
UInt32 WinGetForeColorU(void);
UInt32 WinGetBackColorU(void);
ColorTableType *WinGetColorTable(Int16 depth);
void WinSetInvertColors(Int16 c1, Int16 c2, Int16 c3, Int16 c4);
void WinGetInvertColors(UInt16 *c1, UInt16 *c2, UInt16 *c3, UInt16 *c4);

int PrefInitModule(void);
int PrefFinishModule(void);
char *PrefCountryCode(UInt32 i);
char *PrefLanguageCode(UInt32 i);
char *PrefCountryName(UInt32 i);
char *PrefLanguageName(UInt32 i);
Err LmTimeZoneToIndex(Int16 timeZone, UInt16 *ioLocaleIndex);

char *EvtGetEventName(UInt16 eType);
void EvtEmptyQueue(void);
int EvtPumpEvents(Int32 timeoutUs);
void EvtGetEventUs(EventType *event, Int32 timeoutUs);
void EvtPrintEvent(char *op, EventType *event);
void EvtReturnPenMove(Boolean penMove);
void EvtGetPenEx(Int16 *pScreenX, Int16 *pScreenY, Boolean *pPenDown, Boolean *pRight);
Boolean EvtKeyEventAvail(void);

#define ErrFatalDisplayEx(msg, finish) ErrDisplayFileLineMsgEx(__FILE__, __FUNCTION__, (UInt16) __LINE__, msg, finish)
void ErrDisplayFileLineMsgEx(const Char * const filename, const Char * const function, UInt16 lineNo, const Char * const msg, int finish);
void SysFatalAlertFinish(void);

Boolean BmpIsEmptySlot(BitmapType *bitmapP);
BitmapType *BmpSkipEmptySlot(BitmapType *bitmapP);
void BmpSetDimensions(BitmapType *bitmapP, Coord width, Coord height);
Boolean BmpLittleEndian(const BitmapType *bitmapP);
Boolean BmpGetLittleEndianBits(const BitmapType *bitmapP);
void BmpSetLittleEndianBits(const BitmapType *bitmapP, Boolean le);
BitmapType *BmpGetBestBitmapEx(BitmapPtr bitmapP, UInt16 density, UInt8 depth, Boolean checkAddr);
void BmpPutBit(UInt32 b, Boolean transp, BitmapType *dst, Coord dx, Coord dy, WinDrawOperation mode, Boolean dbl);
void BmpCopyBit(BitmapType *src, Coord sx, Coord sy, BitmapType *dst, Coord dx, Coord dy, WinDrawOperation mode, Boolean dbl, Boolean text, UInt32 tc, UInt32 bc);
BitmapType *BmpCreate3c(Coord width, Coord height, UInt16 rowBytes, UInt16 density, UInt8 depth, Boolean hasTransparency, UInt32 transparentValue, Boolean indirectColorTable, ColorTableType *colorTableP, UInt16 *error);
BitmapType *BmpCreate3(Coord width, Coord height, UInt16 rowBytes, UInt16 density, UInt8 depth, Boolean hasTransparency, UInt32 transparentValue, ColorTableType *colorTableP, UInt16 *error);
void BmpDrawSurface(BitmapType *bitmapP, Coord sx, Coord sy, Coord w, Coord h, surface_t *surface, Coord x, Coord y, Boolean useTransp, Boolean dbl);
IndexedColorType BmpGetPixel(BitmapType *bitmapP, Coord x, Coord y);
UInt32 BmpGetPixelValue(BitmapType *bitmapP, Coord x, Coord y);
Err BmpGetPixelRGB(BitmapType *bitmapP, Coord x, Coord y, RGBColorType *rgbP);
void BmpSetPixel(BitmapType *bitmapP, Coord x, Coord y, UInt32 value);
BitmapType *BmpGetBestBitmap(BitmapPtr bitmapP, UInt16 density, UInt8 depth);
void BmpFillData(BitmapType *bitmapP);
void BmpPrintChain(BitmapType *bitmapP, DmResType type, DmResID resID, char *label);
surface_t *BmpCreateSurfaceBitmap(BitmapType *bitmapP);
surface_t *BmpCreateSurface(UInt16 id);
UInt32 BmpConvertFrom24Bits(UInt32 b, UInt8 depth, ColorTableType *dstColorTable);
Err BmpSetBitDepth(BitmapType *bitmapP, UInt8 depth);
UInt32 BmpGetMagic(BitmapType *bitmapP);
BitmapType *BmpDecompressBitmap(BitmapType *bitmapP);
void BmpDecompressBitmapChain(MemHandle handle, DmResType resType, DmResID resID);
Boolean BmpGetNoDither(const BitmapType *bitmapP);
void BmpExportFont(UInt16 id, UInt16 fw, UInt16 fh);
UInt8 BmpRGBToIndex(UInt8 red, UInt8 green, UInt8 blue, ColorTableType *colorTable);
void BmpIndexToRGB(UInt8 i, UInt8 *red, UInt8 *green, UInt8 *blue, ColorTableType *colorTable);
UInt32 BmpConvertFrom1Bit(UInt32 b, UInt8 depth, UInt32 fg, UInt32 bg);
UInt32 BmpConvertFrom2Bits(UInt32 b, ColorTableType *srcColorTable, Boolean isSrcDefault, UInt8 depth, ColorTableType *dstColorTable, Boolean isDstDefault);
UInt32 BmpConvertFrom4Bits(UInt32 b, ColorTableType *srcColorTable, Boolean isSrcDefault, UInt8 depth, ColorTableType *dstColorTable, Boolean isDstDefault);
UInt32 BmpConvertFrom8Bits(UInt32 b, ColorTableType *srcColorTable, Boolean isSrcDefault, UInt8 depth, ColorTableType *dstColorTable, Boolean isDstDefault);
UInt32 BmpConvertFrom16Bits(UInt32 b, UInt8 depth, ColorTableType *dstColorTable);
BitmapType *BmpRotate(BitmapType *bitmapP, Int16 angle);
BitmapType *BmpFlip(BitmapType *bitmapP, Boolean vertical, Boolean horizontal);
BitmapType *BmpScale(BitmapType *bitmapP, Coord newWidth, Coord newHeight);
char *BmpGetDescr(BitmapType *bitmapP, char *buf, UInt16 size);

FormType *FrmInitFormEx(UInt16 rscID, MemHandle h);
Boolean FrmGetCenterDialogs(void);
void FrmCenterDialogs(Boolean center);
Boolean FrmTrackPenUp(UInt32 x, UInt32 y);
void FrmSetFormBounds(const FormType *formP, RectangleType *rP);
void FrmSetUsable(FormType *formP, UInt16 objIndex, Boolean usable);
Boolean FrmGetUsable(FormType *formP, UInt16 objIndex);
void FrmSetObjectPtr(const FormType *formP, UInt16 objIndex, void *p);
void FrmDrawObject(FormType *formP, UInt16 objIndex, Boolean show);
void FrmEraseObject(FormType *formP, UInt16 objIndex, Boolean setUsable);
UInt16 FrmGrfGetState(void);
void FrmGrfSetState(UInt16 state);
UInt16 FrmDoDialogEx(FormType *formP, Int32 timeout);
void FrmSetVisible(FormType *formP, UInt16 objIndex, Boolean visible);
Boolean FrmGetVisible(FormType *formP, UInt16 objIndex);
void FrmSetColorTrigger(FormType *formP, UInt16 id, RGBColorType *rgb, Boolean draw);
void FrmAddObject(FormType *formP, FormObjectKind objectKind, UInt16 id, void *obj);

void pumpkin_fix_popups(FormType *form);
FormType *pumpkin_create_form(uint8_t *p, uint32_t formSize);
void pumpkin_destroy_form(FormType *formP);

ListType *LstNewListEx(void **formPP, UInt16 id, Coord x, Coord y, Coord width, Coord height, FontID font, Int16 visibleItems, Int16 triggerId, Boolean usable);
void LstFreeListChoices(ListType *listP);

void CtlGetGraphics(ControlType *ctlP, DmResID *newBitmapID, DmResID *newSelectedBitmapID);
void CtlUpdateGroup(ControlType *controlP, Boolean value);
void CtlUpdateCheckboxGroup(ControlType *controlP, Boolean value);
void CtlDirectAccessHack(ControlType *controlP);
FieldType *FldGetActiveField(void);
void FldSetActiveField(FieldType *fldP, Boolean justSet);
void FldBlinkCursor(void);
void FldReplaceText(FieldType *fldP, char *s, Boolean focus);
IndexedColorType WinGetForeColor(void);
IndexedColorType WinGetBackColor(void);
void WinDrawCharBox(Char *text, UInt16 len, FontID font, RectangleType *bounds, Boolean draw, UInt16 *drawnLines, UInt16 *totalLines, UInt16 *maxWidth, LineInfoType *lineInfo, UInt16 maxLines);
void WinInvertRect(RectangleType *rect, UInt16 corner);
void RctRectToAbs(const RectangleType *rP, AbsRectType *arP);
void RctAbsToRect(const AbsRectType *arP, RectangleType *rP);
UInt16 RctGetDifference(const RectangleType *a, const RectangleType *b, RectangleType *r);
void RctGetUnion(const RectangleType *a, const RectangleType *b, RectangleType *r);

UInt16 FntGetVersion(FontType *f);
FontPtr FntCopyFont(FontPtr f);
void FntFreeFont(FontPtr f);
void FntSaveFont(FontPtr f, FontID id);
void FntSaveFontChars(FontPtr font, FontID id);
void FntSaveFontEx(FontPtr font, FontID id);
void FntSaveFonts(void);
UInt16 FntGetDensityCount(FontType *f);
UInt16 FntGetDensity(FontType *f, UInt16 index);
UInt16 FntDrawChar(FontType *f, UInt32 wch, UInt8 ch, UInt16 index, UInt16 mult, Coord x, Coord y);
Int16 FntFontCharWidth(FontType *f, Char ch);
void FntSetAppearance(UInt8 family, UInt8 style, UInt16 size);
Boolean FntLoadFont(DmResType type, DmResID resId, FontID fontId);

Err HwrGetROMToken(UInt16 cardNo, UInt32 token, UInt8 **dataP, UInt16 *sizeP);

int SysUIAppSwitchCont(launch_request_t *request);

void SysNotifyBroadcastQueued(void);

Boolean SysLibNewRefNum68K(UInt32 type, UInt32 creator, UInt16 *refNum);
Err SysLibRegister68K(UInt16 refNum, LocalID dbID, uint8_t *code, UInt32 size, UInt16 *dispatchTblP, UInt8 *globalsP);
uint8_t *SysLibTblEntry68K(UInt16 refNum, SysLibTblEntryType *tbl);
void SysLibCancelRefNum68K(UInt16 refNum);
UInt16 SysLibFind68K(char *name);
UInt16 *SysLibGetDispatch68K(UInt16 refNum);
Boolean SysCreateDataBaseList68K(UInt32 type, UInt32 creator, UInt16 *dbCount, MemHandle *dbIDs, Boolean lookupName);
void SysQSort68k(void *baseP, UInt16 numOfElements, Int16 width, UInt32 comparF, Int32 other);
Char **SysStringArray(UInt16 resID, UInt16 *numStrings);
Int32 SysRandom32(Int32 newSeed);
Err SysTaskDelayMs(Int32 delay);
UInt16 SysTicksPerSecondMs(void);
UInt32 TimGetTicksMs(void);

Boolean CallPrgCallback(UInt32 addr, UInt32 data);
Boolean CallFormHandler(UInt32 addr, EventType *event);
Boolean CallGadgetHandler(UInt32 addr, FormGadgetTypeInCallback *gadgetP, UInt16 cmd, EventType *eventP);
void CallListDrawItem(UInt32 addr, Int16 i, RectangleType *rect, char **text);
void CallTableDrawItem(UInt32 addr, TableType *tableP, Int16 row, Int16 column, RectangleType *rect);
Boolean CallTableSaveData(UInt32 addr, TableType *tableP, Int16 row, Int16 column);
Err CallTableLoadData(UInt32 addr, TableType *tableP, Int16 row, Int16 column, Boolean editable, MemHandle *dataH, Int16 *dataOffset, Int16 *dataSize, FieldPtr fld);
Int16 CallDmCompare(UInt32 addr, UInt32 rec1, UInt32 rec2, Int16 other, UInt32 rec1SortInfo, UInt32 rec2SortInfo, UInt32 appInfoH);
Err CallNotifyProc(UInt32 addr, SysNotifyParamType *notifyParamsP, UInt32 detailsSize);
Int16 CallCompareFunction(UInt32 comparF, void *e1, void *e2, Int32 other);
Err CallSndFunc(UInt32 addr, UInt32 data, UInt32 channel, UInt32 buffer, UInt32 nsamples);
Err CallSndVFunc(UInt32 addr, UInt32 data, UInt32 channel, UInt32 buffer, UInt32 *nbytes);
Err CallSndFuncArm(UInt32 addr, UInt32 data, UInt32 channel, UInt32 buffer, UInt32 nsamples);
Err CallSndVFuncArm(UInt32 addr, UInt32 data, UInt32 channel, UInt32 buffer, UInt32 *nbytes);
void CallSysKeyboardDialog(UInt32 addr, KeyboardType kbd);

Err SndStreamCreateEx(
  SndStreamRef *channel,
  SndStreamMode mode,
  SndFormatType format,
  UInt32 samplerate,
  SndSampleType type,
  SndStreamWidth width,
  SndStreamBufferCallback func,
  SndStreamVariableBufferCallback vfunc,
  void *userdata,
  UInt32 buffsize,
  Boolean armNative,
  Boolean m68k,
  Boolean arm);

int SndGetAudioReply(void *data, int len);

typedef Int32 _comparFP (void *, void *, void *otherP);
typedef _comparFP * CmpFuncPPtr;
void SysQSortP(void *baseP, UInt32 numOfElements, Int32 width, CmpFuncPPtr comparFP, void *otherP);

UInt16 KbdGrfGetState(void);
void KbdGrfSetState(UInt16 state);
Err KbdDrawKeyboard(KeyboardType kbd, Boolean upper, WinHandle wh, RectangleType *bounds);

char *VFSGetMount(UInt16 volRefNum);
Err VFSChangeDir(UInt16 volRefNum, char *path);
Err VFSCurrentDir(UInt16 volRefNum, char *path, UInt16 max);
Boolean VFSVolumeExists(char *volume);
int VFSAddVolume(char *volume);

void AbtShowAboutEx(UInt32 creator, UInt16 formID, char *descr);
void AbtShowAboutPumpkin(UInt32 creator);

char *FtrPsysName(UInt32 num);
Err FtrGetPtr(UInt32 creator, UInt16 featureNum, void **valueP);

int WinInitModule(UInt16 density, UInt16 width, UInt16 height, UInt16 depth, Boolean littleEndian, WinHandle displayWindow);
void *WinReinitModule(void *module, UInt16 density, UInt16 depth, Boolean littleEndian);
int WinFinishModule(Boolean deleteDisplay);
int FntInitModule(UInt16 density);
void *FntReinitModule(void *module);
int FntFinishModule(void);
int UicInitModule(void);
int UicFinishModule(void);
int FrmInitModule(void);
void *FrmReinitModule(void *module);
int FrmFinishModule(void);
int InsPtInitModule(void);
int InsPtFinishModule(void);
int FldInitModule(void);
void *FldReinitModule(void *module);
int FldFinishModule(void);
int MenuInitModule(void);
void *MenuReinitModule(void *module);
int MenuFinishModule(void);
int EvtInitModule(void);
int EvtFinishModule(void);
int SysUInitModule(void);
int SysUFinishModule(void);
int SysInitModule(void);
int SysFinishModule(void);
int NotInitModule(void);
int NotFinishModule(void);
int VFSInitModule(void);
int VFSFinishModule(void);
int KeyboardInitModule(void);
int KeyboardFinishModule(void);
int ClpInitModule(void);
int ClpFinishModule(void);
int SrmInitModule(void);
int SrmFinishModule(void);
int FtrInitModule(void);
int FtrFinishModule(void);
int KeyInitModule(void);
int KeyFinishModule(void);
int SndInitModule(audio_provider_t *ap);
int SndFinishModule(void);
int SelTimeInitModule(void);
int SelTimeFinishModule(void);
int GPSInitModule(gps_parse_line_f parse_line, bt_provider_t *bt);
int GPSFinishModule(void);
int CharAttrInitModule(void);
int CharAttrFinishModule(void);

void pumpkin_yield(void);

void *pumpkin_reg_get(DmResType type, UInt16 id, UInt32 *size);
Err pumpkin_reg_set(DmResType type, UInt16 id, void *p, UInt32 size);

void pumpkin_crash_log(int code, char *msg);
void pumpkin_test_exception(int fatal);

uint32_t pumpkin_script_main(uint16_t code, void *param, uint16_t flags);
int pumpkin_script_init_env(int pe);
int pumpkin_script_set_env_var(char *key, char *value);
int pumpkin_script_remove_env_var(char *key);
char *pumpkin_script_get_env_var(char *key);
int pumpkin_script_finish_env(void);

void *pumpkin_gettable(uint32_t n);
void pumpkin_setio(
  int (*getchar)(void *iodata),
  int (*haschar)(void *iodata),
  void (*putchar)(void *iodata, char c),
  void (*putstr)(void *iodata, char *s, uint32_t len),
  void (*setcolor)(void *iodata, uint32_t fg, uint32_t bg), void *iodata);
int pumpkin_getchar(void);
int pumpkin_haschar(void);
void pumpkin_putchar(char c);
void pumpkin_write(char *s, uint32_t len);
void pumpkin_puts(char *s);
uint32_t pumpkin_vprintf(const char *format, sys_va_list ap);
uint32_t pumpkin_printf(const char *format, ...);
int32_t pumpkin_gets(char *buf, uint32_t max, int echo);
void pumpkin_setcolor(uint32_t fg, uint32_t bg);

void pumpkin_taskbar_create(void);
void pumpkin_taskbar_add(LocalID dbID, UInt32 creator, char *name);
void pumpkin_taskbar_remove(LocalID dbID);
void pumpkin_taskbar_update(void);
void pumpkin_taskbar_destroy(void);
void pumpkin_taskbar_ui(int show);

Int32 pumpkin_taskbar_add_widget(UInt16 bmpID);
Boolean pumpkin_taskbar_remove_widget(Int32 id);

int pumpkin_audio_get(int *pcm, int *channels, int *rate);
int pumpkin_audio_set(int pcm, int channels, int rate);
void pumpkin_audio_task_init(void);
void pumpkin_audio_task_finish(void);
int pumpkin_audio_check(int op);
void pumpkin_sound_enable(int enable);
int pumpkin_sound_enabled(void);

int pumpkin_shader(char *vertex_shader, int vlen, char *fragment_shader, int flen, float (*getvar)(char *name, void *data), void *data);

void pumpkin_set_loop(void (*callback)(void *), void *data);

const char *pumpkin_get_build(void);

typedef enum {
  BT_LIB = 1,
  CPM_LIB,
  EXG_LIB,
  FS_LIB,
  GPS_LIB,
  INET_LIB,
  IR_LIB,
  NET_LIB,
  PDI_LIB,
  SER_LIB,
  SLOT_LIB,
  SSL_LIB,
  GPD_LIB
} syscall_lib_e;

int pumpkin_system_call(syscall_lib_e lib, uint32_t id, uint32_t sel, uint64_t *iret, void **pret, ...);

typedef int (*pumpkin_system_call_t)(syscall_lib_e lib, uint32_t id, uint32_t sel, uint64_t *iret, void **pret, ...);

#ifdef PUMPKIN_APP
#define PUBLIC __attribute__((visibility("default")))
extern int (*pumpkin_system_call_p)(syscall_lib_e lib, uint32_t id, uint32_t sel, uint64_t *iret, void **pret, ...);
#define PUMPKIN_API PUBLIC pumpkin_system_call_t pumpkin_system_call_p
#else
#define PUBLIC
#define PUMPKIN_API
#endif

#ifdef __cplusplus
}
#endif

#endif
