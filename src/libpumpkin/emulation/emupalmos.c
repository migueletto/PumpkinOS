#include <PalmOS.h>
#include <PceNativeCall.h>
#include <VFSMgr.h>
#include <DLServer.h>
#include <Helper.h>
#include <GPSLib.h>
#include <INetMgr.h>

#include "sys.h"
#include "pwindow.h"
#include "thread.h"
#include "mutex.h"
#include "vfs.h"
#include "bytes.h"
#ifdef ARMEMU
#include "armemu.h"
#include "armp.h"
#endif
#include "pumpkin.h"
#include "RegistryMgr.h"
#include "debug.h"

#include "logtrap.h"
#include "m68k/m68k.h"
#include "m68k/m68kcpu.h"
#include "emupalmosinc.h"
#include "emupalmos.h"

#include "launch_serde.h"
#include "emu_launch_serde.h"
#include "notif_serde.h"
#include "emu_notif_serde.h"

struct emu_internal_state_t {
  int finish;
  char *panic;
  uint32_t screenStart;
  uint32_t screenEnd;
  int disasm;
  arm_plugin_t uarm;
  arm_plugin_t *armp;
  uint8_t *armReturnAddr;
  uint8_t *armCall68KAddr;
  uint8_t *armEmulState;
  uint8_t *armStack;
  uint32_t heap_size;
  uint32_t trapsBase;

  uint32_t monitored_addr_begin;
  uint32_t monitored_addr_end;
  MemHandle hNative;

  uint32_t flags;
  Boolean regionStarted;
  Coord firstY, lastY, firstX, lastX;
  int64_t lastRegionUpdate;

  int recursion;
};

static const uint8_t SysFormPointerArrayToStrings_code[] = {
0x4e, 0x56, 0x00, 0x00,
0x48, 0xe7, 0x18, 0x20,
0x24, 0x6e, 0x00, 0x08,
0x38, 0x2e, 0x00, 0x0c,
0x76, 0x00,
0xb4, 0xfc, 0x00, 0x00,
0x67, 0x52,
0x30, 0x04,
0x48, 0xc0,
0xe5, 0x88,
0x2f, 0x00,
0x4e, 0x4f,
0xa0, 0x1e,
0x26, 0x08,
0x58, 0x8f,
0x67, 0x40,
0x2f, 0x03,
0x4e, 0x4f,
0xa0, 0x21,
0x58, 0x8f,
0xb0, 0xfc, 0x00, 0x00,
0x67, 0x32,
0x42, 0x40,
0x42, 0x41,
0xb8, 0x41,
0x6f, 0x24,
0x32, 0x40,
0x4a, 0x31, 0xa8, 0x00,
0x66, 0x16,
0x30, 0x01,
0x48, 0xc0,
0xe5, 0x88,
0x21, 0x8a, 0x08, 0x00,
0x45, 0xf2, 0x98, 0x01,
0x42, 0x40,
0x52, 0x41,
0x60, 0x00, 0xff, 0xe0,
0x52, 0x40,
0x60, 0x00, 0xff, 0xda,
0x2f, 0x03,
0x4e, 0x4f,
0xa0, 0x22,
0x20, 0x43,
0x4c, 0xee, 0x04, 0x18, 0xff, 0xf4,
0x4e, 0x5e,
0x4e, 0x75
};

/*
static const uint8_t FrmDrawForm_code[] = {
0x4e, 0x56, 0x00, 0x00, 0x48, 0xe7, 0x18, 0x20, 0x28, 0x2e, 0x00, 0x08, 0x67, 0x40, 0x42, 0x43,
0x60, 0x00, 0x00, 0x2a, 0x3f, 0x03, 0x2f, 0x04, 0x4e, 0x4f, 0xa1, 0x82, 0x5c, 0x8f, 0x0c, 0x00,
0x00, 0x0c, 0x66, 0x16, 0x20, 0x6a, 0x00, 0x10, 0xb0, 0xfc, 0x00, 0x00, 0x67, 0x0c, 0x42, 0xa7,
0x42, 0x67, 0x2f, 0x0a, 0x4e, 0x90, 0x4f, 0xef, 0x00, 0x0a, 0x52, 0x43, 0x3f, 0x03, 0x2f, 0x04,
0x4e, 0x4f, 0xa5, 0x02, 0x24, 0x48, 0x5c, 0x8f, 0xb4, 0xfc, 0x00, 0x00, 0x66, 0xc6, 0x4c, 0xee,
0x04, 0x18, 0xff, 0xf4, 0x4e, 0x5e, 0x4e, 0x75,
};
*/

static const uint8_t SysBinarySearch_code[] = {
0x4e, 0x56, 0x00, 0x00, 0x48, 0xe7, 0x1f, 0x38, 0x28, 0x6e, 0x00, 0x10, 0x26, 0x6e, 0x00, 0x14,
0x24, 0x6e, 0x00, 0x1c, 0x42, 0x07, 0x4a, 0xae, 0x00, 0x08, 0x67, 0x50, 0xb8, 0xfc, 0x00, 0x00,
0x67, 0x4a, 0xb6, 0xfc, 0x00, 0x00, 0x67, 0x44, 0x42, 0x43, 0xb6, 0x6e, 0x00, 0x0c, 0x64, 0x3c,
0x7c, 0x00, 0x42, 0x45, 0x78, 0x00, 0x2f, 0x2e, 0x00, 0x18, 0x3c, 0x05, 0x20, 0x6e, 0x00, 0x08,
0x48, 0x70, 0x68, 0x00, 0x2f, 0x0b, 0x4e, 0x94, 0x4f, 0xef, 0x00, 0x0c, 0x4a, 0x40, 0x66, 0x0c,
0xb4, 0xfc, 0x00, 0x00, 0x67, 0x04, 0x38, 0x03, 0x24, 0x84, 0x7e, 0x01, 0xda, 0x6e, 0x00, 0x0e,
0x52, 0x43, 0xb6, 0x6e, 0x00, 0x0c, 0x64, 0x04, 0x4a, 0x07, 0x67, 0xca, 0x30, 0x07, 0x02, 0x40,
0x00, 0x01, 0x4c, 0xee, 0x1c, 0xf8, 0xff, 0xe0, 0x4e, 0x5e, 0x4e, 0x75
};

static const uint8_t SysLibLoad_code[] = {
  0x4e, 0x56, 0xff, 0xc8, 0x48, 0xe7, 0x1f, 0x30, 0x2e, 0x2e, 0x00, 0x08, 0x2c, 0x2e, 0x00, 0x0c,
  0x26, 0x6e, 0x00, 0x10, 0x36, 0x3c, 0x05, 0x0a, 0xb6, 0xfc, 0x00, 0x00, 0x67, 0x04, 0x36, 0xbc,
  0xff, 0xff, 0x48, 0x6e, 0xff, 0xcc, 0x48, 0x6e, 0xff, 0xca, 0x42, 0x27, 0x2f, 0x06, 0x2f, 0x07,
  0x48, 0x6e, 0xff, 0xe0, 0x1f, 0x3c, 0x00, 0x01, 0x4e, 0x4f, 0xa0, 0x78, 0x4f, 0xef, 0x00, 0x18,
  0x4a, 0x40, 0x66, 0x00, 0x00, 0xb6, 0x3f, 0x3c, 0x00, 0x01, 0x2f, 0x2e, 0xff, 0xcc, 0x3f, 0x2e,
  0xff, 0xca, 0x4e, 0x4f, 0xa0, 0x49, 0x2a, 0x08, 0x50, 0x8f, 0x67, 0x00, 0x00, 0x9e, 0x42, 0x67,
  0x2f, 0x3c, 0x6c, 0x69, 0x62, 0x72, 0x4e, 0x4f, 0xa0, 0x60, 0x28, 0x08, 0x5c, 0x8f, 0x67, 0x00,
  0x00, 0x84, 0x2f, 0x04, 0x4e, 0x4f, 0xa0, 0x21, 0x24, 0x48, 0x58, 0x8f, 0xb4, 0xfc, 0x00, 0x00,
  0x67, 0x6a, 0x2f, 0x0b, 0x2f, 0x06, 0x2f, 0x07, 0x4e, 0x4f, 0xa5, 0x03, 0x4f, 0xef, 0x00, 0x0c,
  0x4a, 0x00, 0x67, 0x06, 0x42, 0x43, 0x60, 0x00, 0x00, 0x4c, 0x42, 0x27, 0x48, 0x78, 0x00, 0x10,
  0x76, 0xd0, 0xd6, 0x8e, 0x2f, 0x03, 0x4e, 0x4f, 0xa0, 0x27, 0x2f, 0x03, 0x3f, 0x13, 0x4e, 0x92,
  0x36, 0x00, 0x4f, 0xef, 0x00, 0x10, 0x66, 0x24, 0x2f, 0x2e, 0xff, 0xd4, 0x2f, 0x2e, 0xff, 0xd0,
  0x2f, 0x04, 0x4e, 0x4f, 0xa0, 0x2d, 0x2e, 0x80, 0x2f, 0x0a, 0x2f, 0x2e, 0xff, 0xcc, 0x3f, 0x13,
  0x4e, 0x4f, 0xa5, 0x04, 0x36, 0x00, 0x4f, 0xef, 0x00, 0x16, 0x67, 0x08, 0x3f, 0x13, 0x4e, 0x4f,
  0xa5, 0x05, 0x54, 0x8f, 0x2f, 0x04, 0x4e, 0x4f, 0xa0, 0x22, 0x58, 0x8f, 0x2f, 0x04, 0x4e, 0x4f,
  0xa0, 0x61, 0x58, 0x8f, 0x2f, 0x05, 0x4e, 0x4f, 0xa0, 0x4a, 0x30, 0x03, 0x4c, 0xee, 0x0c, 0xf8,
  0xff, 0xac, 0x4e, 0x5e, 0x4e, 0x75
};

static const uint8_t SysLibInstall_code[] = {
  0x4e, 0x56, 0xff, 0xf0, 0x48, 0xe7, 0x10, 0x30, 0x26, 0x6e, 0x00, 0x08, 0x24, 0x6e, 0x00, 0x0c,
  0xb4, 0xfc, 0x00, 0x00, 0x67, 0x04, 0x34, 0xbc, 0xff, 0xff, 0x2f, 0x0a, 0x42, 0xa7, 0x2f, 0x3c,
  0x6c, 0x69, 0x62, 0x72, 0x4e, 0x4f, 0xa5, 0x03, 0x4f, 0xef, 0x00, 0x0c, 0x4a, 0x00, 0x67, 0x06,
  0x42, 0x43, 0x60, 0x00, 0x00, 0x48, 0x42, 0x27, 0x48, 0x78, 0x00, 0x10, 0x76, 0xf0, 0xd6, 0x8e,
  0x2f, 0x03, 0x4e, 0x4f, 0xa0, 0x27, 0x2f, 0x03, 0x3f, 0x12, 0x4e, 0x93, 0x36, 0x00, 0x4f, 0xef,
  0x00, 0x10, 0x66, 0x22, 0x2f, 0x2e, 0xff, 0xf4, 0x2f, 0x2e, 0xff, 0xf0, 0x2f, 0x0b, 0x4e, 0x4f,
  0xa0, 0x16, 0x2e, 0x80, 0x2f, 0x0b, 0x42, 0xa7, 0x3f, 0x12, 0x4e, 0x4f, 0xa5, 0x04, 0x36, 0x00,
  0x4f, 0xef, 0x00, 0x16, 0x67, 0x06, 0x3f, 0x12, 0x4e, 0x4f, 0xa5, 0x05, 0x30, 0x03, 0x4c, 0xee,
  0x0c, 0x08, 0xff, 0xe4, 0x4e, 0x5e, 0x4e, 0x75
};

void emupalmos_finish(int f) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  state->m68k_state.finish = f;
  state->istate->finish = f;
}

int emupalmos_finished(void) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  return state->m68k_state.finish || state->istate->finish || state->istate->panic;
}

void emupalmos_panic(char *msg, int code) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);

  debug(DEBUG_ERROR, "EmuPalmOS", "panic: %s", msg);
  // do not overwrite a previous panic message
  if (state->istate->panic == NULL) {
    state->istate->panic = sys_strdup(msg);
  }
  emupalmos_finish(1);

  pumpkin_crash_log(code, msg);

  pumpkin_heap_margin(0);
  WinSetCoordinateSystem(kCoordinatesStandard);
  WinInitColors(true);
  WinScreenMode(winScreenModeSetToDefaults, NULL, NULL, NULL, NULL);
  WinSetDrawWindow(WinGetDisplayWindow());
  WinEraseWindow();
}

void *emupalmos_trap_sel_in(uint32_t address, uint16_t trap, uint16_t sel, int arg) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  char name[64], argument[64], selector[64], buf[256], *s;
  uint8_t *ram = pumpkin_heap_base();
  uint32_t size = pumpkin_heap_size();
  uint16_t sl;

  if (address > RAM_BASE + size - 4) {
    m68k_pulse_halt();

    s = logtrap_trapname(state->lt, trap, &sl, 0);
    if (s) {
      sys_snprintf(name, sizeof(name)-1, "%s", s);
    } else {
      sys_snprintf(name, sizeof(name)-1, "trap %04X", trap);
    }

    if (sel != 0xFFFF) {
      sys_snprintf(selector, sizeof(selector)-1, " selector %d", sel);
    } else {
      selector[0] = 0;
    }

    if (arg >= 0) {
      sys_snprintf(argument, sizeof(argument)-1, " argument %d", arg);
    } else {
      argument[0] = 0;
    }

    sys_snprintf(buf, sizeof(buf)-1, "Invalid address 0x%08X for %s%s%s.", address, name, selector, argument);
    emupalmos_panic(buf, EMUPALMOS_INVALID_ADDRESS);
    return NULL;
  }

  //return address ? ram + address : NULL;
  return addr2ptr(ram, address);
}

void *emupalmos_trap_in(uint32_t address, uint16_t trap, int arg) {
  return emupalmos_trap_sel_in(address, trap, -1, arg);
}

uint32_t emupalmos_trap_out(void *address) {
  uint8_t *addr = (uint8_t *)address;
  char buf[256];
  uint8_t *ram = pumpkin_heap_base();
  uint32_t size = pumpkin_heap_size();

  if (address == NULL) return 0;

  if (addr < ram || addr > ram+size-4) {
    sys_snprintf(buf, sizeof(buf)-1, "Invalid address %p.", address);
    emupalmos_panic(buf, EMUPALMOS_INVALID_ADDRESS);
    return 0;
  }

  //return addr - ram;
  return ptr2addr(ram, addr);
}

#if !defined(MUTE_MONITOR)
void emupalmos_monitor_set(uint32_t addr_begin, uint32_t addr_end) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  state->istate->monitored_addr_begin = addr_begin;
  state->istate->monitored_addr_end = addr_end;
  debug(DEBUG_INFO, "EmuPalmOS", "monitoring address 0x%08X to 0x%08X", addr_begin, addr_end);
}

void emupalmos_monitor_address(uint32_t address, uint32_t size, uint32_t value, int write) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  if (address >= state->istate->monitored_addr_begin && address < state->istate->monitored_addr_end) {
    if (write) {
      debug(DEBUG_INFO, "EmuPalmOS", "write %u bytes to monitored address 0x%08X offset %u value 0x%08X",
        size, state->istate->monitored_addr_begin, address - state->istate->monitored_addr_begin, value);
    } else {
      debug(DEBUG_INFO, "EmuPalmOS", "read %u bytes from monitored address 0x%08X offset %u value 0x%08X",
        size, state->istate->monitored_addr_begin, address - state->istate->monitored_addr_begin, value);
    }
  }
}
#endif

int emupalmos_check_address_ex(void *_state, uint32_t address, uint32_t size, int read, int force_valid) {
  emu_state_t *state = (emu_state_t *)_state;
  char buf[256];
  int valid;

  if (state == NULL) state = pumpkin_get_local_storage(emu_key);
  valid = address >= RAM_BASE && address <= RAM_BASE + state->istate->heap_size - size;
#ifdef HEAP_DEBUG
  if (valid) {
    valid = pumpkin_heap_debug_access(address - RAM_BASE, size, read);
    if (!valid) {
      if (state->istate->flags & regFlagLenientMemCheck) return force_valid ? true : valid;
    }
  }
#endif

  if (!valid) {
    m68k_pulse_halt();
    sys_snprintf(buf, sizeof(buf)-1, "%s %d bytes(s) %s invalid 68K address 0x%08X", read ? "Read" : "Write", size, read ? "from" : "to", address);
    debug(DEBUG_ERROR, "EmuPalmOS", "%s", buf);
    emupalmos_panic(buf, EMUPALMOS_INVALID_ADDRESS);
  }

  return valid;
}

int emupalmos_check_address(uint32_t address, uint32_t size, int read) {
  return emupalmos_check_address_ex(NULL, address, size, read, 0);
}

uint8_t cpu_read_byte(uint32_t address) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  uint8_t *ram;
  uint32_t value;

  if (state->read_byte) return state->read_byte(address);

  if (state->istate->heap_size == 0x00800000) {
    if (address >= 0x00FFF000 && address < 0x01000000) {
      debug(DEBUG_INFO, "EmuPalmOS", "read 8 bits from register 0x%08X", address);
      return 0;
    }
  }

  if (!emupalmos_check_address_ex(state, address, 1, 1, 0)) return 0;
  debug(DEBUG_TRACE, "logmem", "read %u %u", address, 1);
  ram = pumpkin_heap_base();
  value = READ_BYTE(ram, address - RAM_BASE);
#if !defined(MUTE_MONITOR)
  if (state->istate->monitored_addr_begin) emupalmos_monitor_address(address, 1, value, 0);
#endif

  return value;
}

uint16_t cpu_read_word(uint32_t address) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  uint8_t *ram;
  uint32_t value;

  if (state->read_word) return state->read_word(address);

  if (state->istate->heap_size == 0x00800000) {
    if (address >= 0x00FFF000 && address < 0x01000000) {
      debug(DEBUG_INFO, "EmuPalmOS", "read 16 bits from register 0x%08X", address);
      return 0;
    }
    if (address == 0x272) {
      // low memory address read by Clipper. It is a PalmOS global variable containing the refNum of NetLib.
      return NetLibRefNum;
    }
  }

  if (!emupalmos_check_address_ex(state, address, 2, 1, 0)) return 0;
  debug(DEBUG_TRACE, "logmem", "read %u %u", address, 2);
  ram = pumpkin_heap_base();
  value = READ_WORD(ram, address - RAM_BASE);
#if !defined(MUTE_MONITOR)
  if (state->istate->monitored_addr_begin) emupalmos_monitor_address(address, 2, value, 0);
#endif

  return value;
}

uint32_t cpu_read_long(uint32_t address) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  uint32_t value = 0;
  uint8_t *ram;

  if (state->read_long) return state->read_long(address);

  if (state->istate->heap_size == 0x00800000) {
    if (address >= 0x00FFF000 && address < 0x01000000) {
      if (state->m68k_state.s_m68ki_cpu.palmos) {
        switch (address) {
          case 0x00FFFA00: // LSSA, 32 bits, LCD screen starting address register
            WinLegacyGetAddr(&state->istate->screenStart, &state->istate->screenEnd);
            value = state->istate->screenStart;
            debug(DEBUG_INFO, "EmuPalmOS", "read LSSA (LCD screen starting address register): 0x%08X", value);
            break;
          default:
            debug(DEBUG_INFO, "EmuPalmOS", "read 32 bits from register 0x%08X", address);
            value = 0;
            break;
        }
      }
      return value;
    }
    if (address == 0x216) {
      // low memory address read by Subhunt. It is a PalmOS global variable containing ???
      return 0;
    }
  }

  if (!emupalmos_check_address_ex(state, address, 4, 1, 0)) return 0;
  debug(DEBUG_TRACE, "logmem", "read %u %u", address, 4);
  ram = pumpkin_heap_base();
  value = READ_LONG(ram, address - RAM_BASE);
#if !defined(MUTE_MONITOR)
  if (state->istate->monitored_addr_begin) emupalmos_monitor_address(address, 4, value, 0);
#endif

  return value;
}

static void write_screen_dirty(emu_state_t *state, WinHandle wh, uint16_t width, uint16_t height, uint16_t y, uint16_t x1, uint16_t x2) {
  if (!state->istate->regionStarted) {
    state->istate->firstX = x1;
    state->istate->lastX  = x2;
    state->istate->firstY = y;
    debug(DEBUG_TRACE, "EmuPalmOS", "direct screen write dirtyRegionBegin");
    pumpkin_dirty_region_mode(dirtyRegionEnd);
    pumpkin_dirty_region_mode(dirtyRegionBegin);
    state->istate->regionStarted = true;
  } else if (x2 == width-1 && y == height-1) {
    // writing to the last pixel on the screen: end the current update region and begins another region
    debug(DEBUG_TRACE, "EmuPalmOS", "direct screen write dirtyRegionEnd (whole screen)");
    pumpkin_screen_dirty(wh, 0, 0, width-1, height-1);
    pumpkin_dirty_region_mode(dirtyRegionEnd);
    state->istate->regionStarted = false;
  } else if (y - state->istate->lastY > 1 || y < state->istate->lastY) {
    // skipping a row or writing to a previous row: end the current update region and begins another region
    debug(DEBUG_TRACE, "EmuPalmOS", "direct screen write dirtyRegionEnd (%d,%d,%d,%d)",
      state->istate->firstX, state->istate->firstY, state->istate->lastX, state->istate->lastY);
    pumpkin_screen_dirty(wh, state->istate->firstX, state->istate->firstY, state->istate->lastX, state->istate->lastY);
    pumpkin_dirty_region_mode(dirtyRegionEnd);
    state->istate->firstX = x1;
    state->istate->lastX  = x2;
    state->istate->firstY = y;
    debug(DEBUG_TRACE, "EmuPalmOS", "direct screen write dirtyRegionBegin");
    pumpkin_dirty_region_mode(dirtyRegionBegin);
    state->istate->regionStarted = true;
  } else {
    if (x1 < state->istate->firstX) state->istate->firstX = x1;
    if (x2 > state->istate->lastX)  state->istate->lastX  = x2;
  }
  state->istate->lastY = y;
}

static void screen_write8(emu_state_t *state, uint32_t address, uint8_t value) {
  WinHandle wh;
  BitmapType *bmp;
  Coord width, height, x1, x2, y;
  UInt32 depth, offset;

  wh = WinGetDisplayWindow();
  bmp = WinGetBitmap(wh);
  depth = BmpGetBitDepth(bmp);
  BmpGetDimensions(bmp, &width, &height, NULL);

  switch (depth) {
    case  1:
      offset = (address - state->istate->screenStart) * 8;
      y = offset / width;
      x1 = offset % width;
      x2 = x1 + 7;
      break;
    case  2:
      offset = (address - state->istate->screenStart) * 4;
      y = offset / width;
      x1 = offset % width;
      x2 = x1 + 3;
      break;
    case  4:
      offset = (address - state->istate->screenStart) * 2;
      y = offset / width;
      x1 = offset % width;
      x2 = x1 + 1;
      break;
    case  8:
      offset = address - state->istate->screenStart;
      y = offset / width;
      x1 = offset % width;
      x2 = x1;
      break;
    case 16:
      offset = (address - state->istate->screenStart) / 2;
      y = offset / width;
      x1 = offset % width;
      x2 = x1;
      break;
    default:
      y = x1 = x2 = 0;
      break;
  }

  state->istate->lastRegionUpdate = sys_get_clock();
  write_screen_dirty(state, wh, width, height, y, x1, x2);
}

static void screen_write16(emu_state_t *state, uint32_t address, uint16_t value) {
  WinHandle wh;
  BitmapType *bmp;
  Coord width, height, x1, x2, y;
  UInt32 depth, offset;

  wh = WinGetDisplayWindow();
  bmp = WinGetBitmap(wh);
  depth = BmpGetBitDepth(bmp);
  BmpGetDimensions(bmp, &width, &height, NULL);

  switch (depth) {
    case  1:
      offset = (address - state->istate->screenStart) * 8;
      y = offset / width;
      x1 = offset % width;
      x2 = x1 + 15;
      break;
    case  2:
      offset = (address - state->istate->screenStart) * 4;
      y = offset / width;
      x1 = offset % width;
      x2 = x1 + 7;
      break;
    case  4:
      offset = (address - state->istate->screenStart) * 2;
      y = offset / width;
      x1 = offset % width;
      x2 = x1 + 3;
      break;
    case  8:
      offset = (address - state->istate->screenStart);
      y = offset / width;
      x1 = offset % width;
      x2 = x1 + 1;
      break;
    case 16:
      offset = (address - state->istate->screenStart) / 2;
      y = offset / width;
      x1 = offset % width;
      x2 = x1;
      break;
    default:
      y = x1 = x2 = 0;
      break;
  }

  state->istate->lastRegionUpdate = sys_get_clock();
  write_screen_dirty(state, wh, width, height, y, x1, x2);
}

static void screen_write32(emu_state_t *state, uint32_t address, uint32_t value) {
  WinHandle wh;
  BitmapType *bmp;
  Coord width, height, x1, x2, y;
  UInt32 depth, offset;

  wh = WinGetDisplayWindow();
  bmp = WinGetBitmap(wh);
  depth = BmpGetBitDepth(bmp);
  BmpGetDimensions(bmp, &width, &height, NULL);

  switch (depth) {
    case  1:
      offset = (address - state->istate->screenStart) * 8;
      y = offset / width;
      x1 = offset % width;
      x2 = x1 + 31;
      break;
    case  2:
      offset = (address - state->istate->screenStart) * 4;
      y = offset / width;
      x1 = offset % width;
      x2 = x1 + 15;
      break;
    case  4:
      offset = (address - state->istate->screenStart) * 2;
      y = offset / width;
      x1 = offset % width;
      x2 = x1 + 7;
      break;
    case  8:
      offset = (address - state->istate->screenStart);
      y = offset / width;
      x1 = offset % width;
      x2 = x1 + 3;
      break;
    case 16:
      offset = (address - state->istate->screenStart) / 2;
      y = offset / width;
      x1 = offset % width;
      x2 = x1 + 1;
      break;
    default:
      y = x1 = x2 = 0;
      break;
  }

  state->istate->lastRegionUpdate = sys_get_clock();
  write_screen_dirty(state, wh, width, height, y, x1, x2);
}

void cpu_write_byte(uint32_t address, uint8_t value) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  uint8_t *ram;

  if (state->write_byte) return state->write_byte(address, value);

  if (state->istate->heap_size == 0x00800000) {
    if (address >= 0x00FFF000 && address < 0x01000000) {
      debug(DEBUG_INFO, "EmuPalmOS", "write 8 bits 0x%02X to register 0x%08X", value, address);
      return;
    }
  }

  if (!emupalmos_check_address_ex(state, address, 1, 0, 0)) return;
  debug(DEBUG_TRACE, "logmem", "write %u %u", address, 1);
#if !defined(MUTE_MONITOR)
  if (state->istate->monitored_addr_begin) emupalmos_monitor_address(address, 1, value, 1);
#endif
  ram = pumpkin_heap_base();
  WRITE_BYTE(ram, address - RAM_BASE, value);
  WinLegacyGetAddr(&state->istate->screenStart, &state->istate->screenEnd);
  if (state->istate->screenStart && state->istate->screenEnd && address >= state->istate->screenStart && address < state->istate->screenEnd) {
    debug(DEBUG_TRACE, "EmuPalmOS", "direct screen write byte 0x%08X = 0x%02X", address, value);
    screen_write8(state, address, value);
  }
}

void cpu_write_word(uint32_t address, uint16_t value) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  uint8_t *ram;

  if (state->write_word) return state->write_word(address, value);

  if (state->istate->heap_size == 0x00800000) {
    if (address >= 0x00FFF000 && address < 0x01000000) {
      debug(DEBUG_INFO, "EmuPalmOS", "write 16 bits 0x%04X to register 0x%08X", value, address);
      return;
    }
  }

  if (!emupalmos_check_address_ex(state, address, 2, 0, 0)) return;
  debug(DEBUG_TRACE, "logmem", "write %u %u", address, 2);
#if !defined(MUTE_MONITOR)
  if (state->istate->monitored_addr_begin) emupalmos_monitor_address(address, 2, value, 1);
#endif
  ram = pumpkin_heap_base();
  WRITE_WORD(ram, address - RAM_BASE, value);
  WinLegacyGetAddr(&state->istate->screenStart, &state->istate->screenEnd);
  if (state->istate->screenStart && state->istate->screenEnd && address >= state->istate->screenStart && address < state->istate->screenEnd - 1) {
    debug(DEBUG_TRACE, "EmuPalmOS", "direct screen write word 0x%08X = 0x%04X", address, value);
    screen_write16(state, address, value);
  }
}

void cpu_write_long(uint32_t address, uint32_t value) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  uint8_t *ram;

  if (state->write_long) return state->write_long(address, value);

  if (state->istate->heap_size == 0x00800000) {
    if (address >= 0x00FFF000 && address < 0x01000000) {
      debug(DEBUG_INFO, "EmuPalmOS", "write 32 bits 0x%08X to register 0x%08X", value, address);
      return;
    }
  }

  if (!emupalmos_check_address_ex(state, address, 4, 0, 0)) return;
  debug(DEBUG_TRACE, "logmem", "write %u %u", address, 4);
#if !defined(MUTE_MONITOR)
  if (state->istate->monitored_addr_begin) emupalmos_monitor_address(address, 4, value, 1);
#endif
  ram = pumpkin_heap_base();
  WRITE_LONG(ram, address - RAM_BASE, value);
  WinLegacyGetAddr(&state->istate->screenStart, &state->istate->screenEnd);
  if (state->istate->screenStart && state->istate->screenEnd && address >= state->istate->screenStart && address < state->istate->screenEnd - 3) {
    debug(DEBUG_TRACE, "EmuPalmOS", "direct screen write long 0x%08X = 0x%08X", address, value);
    screen_write32(state, address, value);
  }
}

void cpu_pulse_reset(void) {
}

void encode_string(uint32_t stringP, char *buf, uint32_t len) {
  uint32_t i;

  for (i = 0; i < len-1 && buf[i]; i++) {
    m68k_write_memory_8(stringP + i, buf[i]);
  }
  m68k_write_memory_8(stringP + i, 0);
}

void decode_locale(uint32_t localeP, LmLocaleType *locale) {
  if (localeP && locale) {
    MemSet(locale, sizeof(LmLocaleType), 0);
    locale->language = m68k_read_memory_16(localeP + 0);
    locale->country  = m68k_read_memory_16(localeP + 2);
  }
}

void encode_locale(uint32_t localeP, LmLocaleType *locale) {
  if (localeP && locale) {
    m68k_write_memory_16(localeP + 0, locale->language);
    m68k_write_memory_16(localeP + 2, locale->country);
  }
}

void decode_datetime(uint32_t dateTimeP, DateTimeType *dateTime) {
  if (dateTimeP && dateTime) {
    MemSet(dateTime, sizeof(DateTimeType), 0);
    dateTime->second  = m68k_read_memory_16(dateTimeP +  0);
    dateTime->minute  = m68k_read_memory_16(dateTimeP +  2);
    dateTime->hour    = m68k_read_memory_16(dateTimeP +  4);
    dateTime->day     = m68k_read_memory_16(dateTimeP +  6);
    dateTime->month   = m68k_read_memory_16(dateTimeP +  8);
    dateTime->year    = m68k_read_memory_16(dateTimeP + 10);
    dateTime->weekDay = m68k_read_memory_16(dateTimeP + 12);
  }
}

void encode_datetime(uint32_t dateTimeP, DateTimeType *dateTime) {
  if (dateTimeP && dateTime) {
    m68k_write_memory_16(dateTimeP +  0, dateTime->second);
    m68k_write_memory_16(dateTimeP +  2, dateTime->minute);
    m68k_write_memory_16(dateTimeP +  4, dateTime->hour);
    m68k_write_memory_16(dateTimeP +  6, dateTime->day);
    m68k_write_memory_16(dateTimeP +  8, dateTime->month);
    m68k_write_memory_16(dateTimeP + 10, dateTime->year);
    m68k_write_memory_16(dateTimeP + 12, dateTime->weekDay);
  }
}

void decode_appinfo(uint32_t appInfoP, AppInfoType *appInfo) {
  UInt16 i, j, k;

  if (appInfoP && appInfo) {
    appInfo->renamedCategories = m68k_read_memory_16(appInfoP + 0);

    for (i = 0, k = 2; i < dmRecNumCategories; i++) {
      for (j = 0; j < dmCategoryLength; j++, k++) {
        appInfo->categoryLabels[i][j] = m68k_read_memory_8(appInfoP + k);
      }
    }
  }
}

void encode_appinfo(uint32_t appInfoP, AppInfoType *appInfo) {
  UInt16 i, j, k;

  if (appInfoP && appInfo) {
    m68k_write_memory_16(appInfoP + 0, appInfo->renamedCategories);

    for (i = 0, k = 2; i < dmRecNumCategories; i++) {
      for (j = 0; j < dmCategoryLength; j++, k++) {
        m68k_write_memory_8(appInfoP + k, appInfo->categoryLabels[i][j]);
      }
    }
  }
}

void decode_event(uint32_t eventP, EventType *event) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  uint8_t *ram = pumpkin_heap_base();
  uint32_t a, i;
  char buf[256];
  INetEventType *inetEvent;

  MemSet(event, sizeof(EventType), 0);

  event->eType    = m68k_read_memory_16(eventP + 0);
  event->penDown  = m68k_read_memory_8 (eventP + 2);
  event->tapCount = m68k_read_memory_8 (eventP + 3);
  event->screenX  = m68k_read_memory_16(eventP + 4);
  event->screenY  = m68k_read_memory_16(eventP + 6);

  switch (event->eType) {
    case penDownEvent:
    case penMoveEvent:
    case nilEvent:
    case frmSaveEvent:
    case appStopEvent:
    case winDisplayChangedEvent:
    case appRaiseEvent:
    case wheelEvent:
      break;
    case keyDownEvent:
    case keyUpEvent:
      event->data.keyDown.chr = m68k_read_memory_16(eventP + 8);
      event->data.keyDown.keyCode = m68k_read_memory_16(eventP + 10);
      event->data.keyDown.modifiers = m68k_read_memory_16(eventP + 12);
      break;
    case modKeyDownEvent:
    case modKeyUpEvent:
      event->data.keyDown.modifiers = m68k_read_memory_16(eventP + 12);
      break;
    case penUpEvent:
      event->data.penUp.start.x = m68k_read_memory_16(eventP + 8);
      event->data.penUp.start.y = m68k_read_memory_16(eventP + 10);
      event->data.penUp.end.x = m68k_read_memory_16(eventP + 12);
      event->data.penUp.end.y = m68k_read_memory_16(eventP + 14);
      break;
    case frmLoadEvent:
      event->data.frmLoad.formID = m68k_read_memory_16(eventP + 8);
      break;
    case frmOpenEvent:
      event->data.frmOpen.formID = m68k_read_memory_16(eventP + 8);
      break;
    case frmUpdateEvent:
      event->data.frmUpdate.formID = m68k_read_memory_16(eventP + 8);
      event->data.frmUpdate.updateCode = m68k_read_memory_16(eventP + 10);
      break;
    case frmCloseEvent:
      event->data.frmClose.formID = m68k_read_memory_16(eventP + 8);
      break;
    case frmTitleEnterEvent:
      event->data.frmTitleEnter.formID = m68k_read_memory_16(eventP + 8);
      break;
    case frmTitleSelectEvent:
      event->data.frmTitleSelect.formID = m68k_read_memory_16(eventP + 8);
      break;
    case menuEvent:
      event->data.menu.itemID = m68k_read_memory_16(eventP + 8);
      break;
    case menuOpenEvent:
      event->data.menuOpen.menuRscID = m68k_read_memory_16(eventP + 8);
      event->data.menuOpen.cause = m68k_read_memory_16(eventP + 10);
      break;
    case menuCloseEvent:
      break;
    case fldEnterEvent:
      event->data.fldEnter.fieldID = m68k_read_memory_16(eventP + 8);
      a = m68k_read_memory_32(eventP + 10);
      //event->data.fldEnter.pField = a ? (FieldType *)(ram + a) : NULL;
      event->data.fldEnter.pField = (FieldType *)addr2ptr(ram, a);
      break;
    case fldChangedEvent:
      event->data.fldChanged.fieldID = m68k_read_memory_16(eventP + 8);
      a = m68k_read_memory_32(eventP + 10);
      //event->data.fldChanged.pField = a ? (FieldType *)(ram + a) : NULL;
      event->data.fldChanged.pField = (FieldType *)addr2ptr(ram, a);
      break;
    case ctlEnterEvent:
      event->data.ctlEnter.controlID = m68k_read_memory_16(eventP + 8);
      a = m68k_read_memory_32(eventP + 10);
      //event->data.ctlEnter.pControl = a ? (ControlType *)(ram + a) : NULL;
      event->data.ctlEnter.pControl = (ControlType *)addr2ptr(ram, a);
      break;
    case ctlExitEvent:
      event->data.ctlExit.controlID = m68k_read_memory_16(eventP + 8);
      a = m68k_read_memory_32(eventP + 10);
      //event->data.ctlExit.pControl = a ? (ControlType *)(ram + a) : NULL;
      event->data.ctlExit.pControl = (ControlType *)addr2ptr(ram, a);
      break;
    case ctlSelectEvent:
      event->data.ctlSelect.controlID = m68k_read_memory_16(eventP + 8);
      a = m68k_read_memory_32(eventP + 10);
      //event->data.ctlSelect.pControl = a ? (ControlType *)(ram + a) : NULL;
      event->data.ctlSelect.pControl = (ControlType *)addr2ptr(ram, a);
      event->data.ctlSelect.on = m68k_read_memory_8(eventP + 14);
      event->data.ctlSelect.reserved1 = 0;
      event->data.ctlSelect.value = m68k_read_memory_16(eventP + 16);
      break;
    case ctlRepeatEvent:
      event->data.ctlRepeat.controlID = m68k_read_memory_16(eventP + 8);
      a = m68k_read_memory_32(eventP + 10);
      //event->data.ctlRepeat.pControl = a ? (ControlType *)(ram + a) : NULL;
      event->data.ctlRepeat.pControl = (ControlType *)addr2ptr(ram, a);
      event->data.ctlRepeat.time = m68k_read_memory_32(eventP + 14);
      event->data.ctlRepeat.value = m68k_read_memory_16(eventP + 18);
      break;
    case lstEnterEvent:
      event->data.lstEnter.listID = m68k_read_memory_16(eventP + 8);
      a = m68k_read_memory_32(eventP + 10);
      //event->data.lstEnter.pList = a ? (ListType *)(ram + a) : NULL;
      event->data.lstEnter.pList = (ListType *)addr2ptr(ram, a);
      event->data.lstEnter.selection = m68k_read_memory_16(eventP + 14);
      break;
    case lstExitEvent:
      event->data.lstExit.listID = m68k_read_memory_16(eventP + 8);
      a = m68k_read_memory_32(eventP + 10);
      //event->data.lstExit.pList = a ? (ListType *)(ram + a) : NULL;
      event->data.lstExit.pList = (ListType *)addr2ptr(ram, a);
      break;
    case lstSelectEvent:
      event->data.lstSelect.listID = m68k_read_memory_16(eventP + 8);
      a = m68k_read_memory_32(eventP + 10);
      //event->data.lstSelect.pList = a ? (ListType *)(ram + a) : NULL;
      event->data.lstSelect.pList = (ListType *)addr2ptr(ram, a);
      event->data.lstSelect.selection = m68k_read_memory_16(eventP + 14);
      break;
    case popSelectEvent:
      event->data.popSelect.controlID = m68k_read_memory_16(eventP + 8);
      a = m68k_read_memory_32(eventP + 10);
      //event->data.popSelect.controlP = a ? (ControlType *)(ram + a) : NULL;
      event->data.popSelect.controlP = (ControlType *)addr2ptr(ram, a);
      event->data.popSelect.listID = m68k_read_memory_16(eventP + 14);
      a = m68k_read_memory_32(eventP + 16);
      //event->data.popSelect.listP = a ? (ListType *)(ram + a) : NULL;
      event->data.popSelect.listP = (ListType *)addr2ptr(ram, a);
      event->data.popSelect.selection = m68k_read_memory_16(eventP + 20);
      event->data.popSelect.priorSelection = m68k_read_memory_16(eventP + 22);
      break;
    case sclEnterEvent:
      event->data.sclEnter.scrollBarID = m68k_read_memory_16(eventP + 8);
      a = m68k_read_memory_32(eventP + 10);
      //event->data.sclEnter.pScrollBar = a ? (ScrollBarType *)(ram + a) : NULL;
      event->data.sclEnter.pScrollBar = (ScrollBarType *)addr2ptr(ram, a);
      break;
    case sclExitEvent:
      event->data.sclExit.scrollBarID = m68k_read_memory_16(eventP + 8);
      a = m68k_read_memory_32(eventP + 10);
      //event->data.sclExit.pScrollBar = a ? (ScrollBarType *)(ram + a) : NULL;
      event->data.sclExit.pScrollBar = (ScrollBarType *)addr2ptr(ram, a);
      event->data.sclExit.value = m68k_read_memory_16(eventP + 14);
      event->data.sclExit.newValue = m68k_read_memory_16(eventP + 16);
      break;
    case sclRepeatEvent:
      event->data.sclRepeat.scrollBarID = m68k_read_memory_16(eventP + 8);
      a = m68k_read_memory_32(eventP + 10);
      //event->data.sclRepeat.pScrollBar = a ? (ScrollBarType *)(ram + a) : NULL;
      event->data.sclRepeat.pScrollBar = (ScrollBarType *)addr2ptr(ram, a);
      event->data.sclRepeat.value = m68k_read_memory_16(eventP + 14);
      event->data.sclRepeat.newValue = m68k_read_memory_16(eventP + 16);
      event->data.sclRepeat.time = m68k_read_memory_32(eventP + 18);
      break;
    case frmGadgetEnterEvent:
      event->data.gadgetEnter.gadgetID = m68k_read_memory_16(eventP + 8);
      a = m68k_read_memory_32(eventP + 10);
      //event->data.gadgetEnter.gadgetP = a ? (FormGadgetType *)(ram + a) : NULL;
      event->data.gadgetEnter.gadgetP = (FormGadgetType *)addr2ptr(ram, a);
      break;
    case frmGadgetMiscEvent:
      event->data.gadgetMisc.gadgetID = m68k_read_memory_16(eventP + 8);
      a = m68k_read_memory_32(eventP + 10);
      //event->data.gadgetMisc.gadgetP = a ? (FormGadgetType *)(ram + a) : NULL;
      event->data.gadgetMisc.gadgetP = (FormGadgetType *)addr2ptr(ram, a);
      event->data.gadgetMisc.selector = m68k_read_memory_16(eventP + 14);
      a = m68k_read_memory_32(eventP + 16);
      //event->data.gadgetMisc.dataP = a ? (ram + a) : NULL;
      event->data.gadgetMisc.dataP = addr2ptr(ram, a);
      break;
    case tblEnterEvent:
      event->data.tblEnter.tableID = m68k_read_memory_16(eventP + 8);
      a = m68k_read_memory_32(eventP + 10);
      //event->data.tblEnter.pTable = a ? (TableType *)(ram + a) : NULL;
      event->data.tblEnter.pTable = (TableType *)addr2ptr(ram, a);
      event->data.tblEnter.row = m68k_read_memory_16(eventP + 14);
      event->data.tblEnter.column = m68k_read_memory_16(eventP + 16);
      break;
    case tblExitEvent:
      event->data.tblExit.tableID = m68k_read_memory_16(eventP + 8);
      a = m68k_read_memory_32(eventP + 10);
      //event->data.tblExit.pTable = a ? (TableType *)(ram + a) : NULL;
      event->data.tblExit.pTable = (TableType *)addr2ptr(ram, a);
      event->data.tblExit.row = m68k_read_memory_16(eventP + 14);
      event->data.tblExit.column = m68k_read_memory_16(eventP + 16);
      break;
    case tblSelectEvent:
      event->data.tblSelect.tableID = m68k_read_memory_16(eventP + 8);
      a = m68k_read_memory_32(eventP + 10);
      //event->data.tblSelect.pTable = a ? (TableType *)(ram + a) : NULL;
      event->data.tblSelect.pTable = (TableType *)addr2ptr(ram, a);
      event->data.tblSelect.row = m68k_read_memory_16(eventP + 14);
      event->data.tblSelect.column = m68k_read_memory_16(eventP + 16);
      break;
    case winEnterEvent:
      a = m68k_read_memory_32(eventP + 8);
      //event->data.winEnter.enterWindow = a ? (WinHandle)(ram + a) : NULL;
      event->data.winEnter.enterWindow = (WinHandle)addr2ptr(ram, a);
      a = m68k_read_memory_32(eventP + 12);
      //event->data.winEnter.exitWindow = a ? (WinHandle)(ram + a) : NULL;
      event->data.winEnter.exitWindow = (WinHandle)addr2ptr(ram, a);
      break;
    case winExitEvent:
      a = m68k_read_memory_32(eventP + 8);
      //event->data.winExit.enterWindow = a ? (WinHandle)(ram + a) : NULL;
      event->data.winExit.enterWindow = (WinHandle)addr2ptr(ram, a);
      a = m68k_read_memory_32(eventP + 12);
      //event->data.winExit.exitWindow = a ? (WinHandle)(ram + a) : NULL;
      event->data.winExit.exitWindow = (WinHandle)addr2ptr(ram, a);
      break;
    case frmObjectFocusTakeEvent:
      event->data.frmObjectFocusTake.formID = m68k_read_memory_16(eventP + 8);
      event->data.frmObjectFocusTake.objectID = m68k_read_memory_16(eventP + 10);
      event->data.frmObjectFocusTake.dispatchHint = m68k_read_memory_32(eventP + 12);
      break;
    case frmObjectFocusLostEvent:
      event->data.frmObjectFocusLost.formID = m68k_read_memory_16(eventP + 8);
      event->data.frmObjectFocusLost.objectID = m68k_read_memory_16(eventP + 10);
      event->data.frmObjectFocusLost.dispatchHint = m68k_read_memory_32(eventP + 12);
      break;
    case inetSockReadyEvent:
      inetEvent = (INetEventType *)event;
      //inetEvent->data.inetSockReady.sockH = (MemHandle)(ram + m68k_read_memory_32(eventP + 8));
      inetEvent->data.inetSockReady.sockH = (MemHandle)addr2ptr(ram, m68k_read_memory_32(eventP + 8));
      inetEvent->data.inetSockReady.context = m68k_read_memory_32(eventP + 12);
      inetEvent->data.inetSockReady.inputReady = m68k_read_memory_8(eventP + 16);
      inetEvent->data.inetSockReady.outputReady = m68k_read_memory_8(eventP + 17);
      break;
    default:
      if (event->eType == inetSockStatusChangeEvent) {
        inetEvent = (INetEventType *)event;
        //inetEvent->data.inetSockStatusChange.sockH = (MemHandle)(ram + m68k_read_memory_32(eventP + 8));
        inetEvent->data.inetSockStatusChange.sockH = (MemHandle)addr2ptr(ram, m68k_read_memory_32(eventP + 8));
        inetEvent->data.inetSockStatusChange.context = m68k_read_memory_32(eventP + 12);
        inetEvent->data.inetSockStatusChange.status = m68k_read_memory_16(eventP + 16);
        inetEvent->data.inetSockStatusChange.sockErr = m68k_read_memory_16(eventP + 18);
      } else if (event->eType < firstUserEvent && !(event->eType >= firstWebLibEvent && event->eType < firstWebLibEvent + 256) && !(state->istate->flags & regFlagAcceptAnyEvent)) {
        sys_snprintf(buf, sizeof(buf)-1, "decode event %s (%d) incomplete", EvtGetEventName(event->eType), event->eType);
        emupalmos_panic(buf, EMUPALMOS_UNDECODED_EVENT);
      } else {
        // 68K PalmOS EventType is 24 bytes long
        for (i = 0; i < 16; i++) {
          event->data.buffer[i] = m68k_read_memory_8(eventP + 8 + i);
        }
      }
      break;
  }
}

void encode_gadget(uint32_t gadgetP, FormGadgetType *gadget) {
  if (gadgetP && gadget) {
    m68k_write_memory_16(gadgetP +  0, gadget->id);
    m68k_write_memory_16(gadgetP +  2, 0); // XXX attr
    m68k_write_memory_16(gadgetP +  4, gadget->rect.topLeft.x);
    m68k_write_memory_16(gadgetP +  6, gadget->rect.topLeft.y);
    m68k_write_memory_16(gadgetP +  8, gadget->rect.extent.x);
    m68k_write_memory_16(gadgetP + 10, gadget->rect.extent.y);
    m68k_write_memory_32(gadgetP + 12, gadget->m68k_data);
    m68k_write_memory_32(gadgetP + 16, gadget->m68k_handler);
  }
}

void encode_event(uint32_t eventP, EventType *event) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  uint8_t *ram = pumpkin_heap_base();
  uint32_t a, i;
  char buf[256];
  INetEventType *inetEvent;

  m68k_write_memory_16(eventP + 0, event->eType);
  m68k_write_memory_8 (eventP + 2, event->penDown);
  m68k_write_memory_8 (eventP + 3, event->tapCount);
  m68k_write_memory_16(eventP + 4, event->screenX);
  m68k_write_memory_16(eventP + 6, event->screenY);

  switch (event->eType) {
    case penDownEvent:
    case penMoveEvent:
    case nilEvent:
    case frmSaveEvent:
    case appStopEvent:
    case winDisplayChangedEvent:
    case appRaiseEvent:
    case wheelEvent:
      break;
    case keyDownEvent:
    case keyUpEvent:
      m68k_write_memory_16(eventP +  8, event->data.keyDown.chr);
      m68k_write_memory_16(eventP + 10, event->data.keyDown.keyCode);
      m68k_write_memory_16(eventP + 12, event->data.keyDown.modifiers);
      break;
    case modKeyDownEvent:
    case modKeyUpEvent:
      m68k_write_memory_16(eventP + 12, event->data.keyDown.modifiers);
      break;
    case penUpEvent:
      m68k_write_memory_16(eventP +  8, event->data.penUp.start.x);
      m68k_write_memory_16(eventP + 10, event->data.penUp.start.y);
      m68k_write_memory_16(eventP + 12, event->data.penUp.end.x);
      m68k_write_memory_16(eventP + 14, event->data.penUp.end.y);
      break;
    case frmLoadEvent:
      m68k_write_memory_16(eventP + 8, event->data.frmLoad.formID);
      break;
    case frmOpenEvent:
      m68k_write_memory_16(eventP + 8, event->data.frmOpen.formID);
      break;
    case frmUpdateEvent:
      m68k_write_memory_16(eventP +  8, event->data.frmUpdate.formID);
      m68k_write_memory_16(eventP + 10, event->data.frmUpdate.updateCode);
      break;
    case frmCloseEvent:
      m68k_write_memory_16(eventP + 8, event->data.frmClose.formID);
      break;
    case frmTitleEnterEvent:
      m68k_write_memory_16(eventP + 8, event->data.frmTitleEnter.formID);
      break;
    case frmTitleSelectEvent:
      m68k_write_memory_16(eventP + 8, event->data.frmTitleSelect.formID);
      break;
    case menuEvent:
      m68k_write_memory_16(eventP + 8, event->data.menu.itemID);
      break;
    case menuOpenEvent:
      m68k_write_memory_16(eventP +  8, event->data.menuOpen.menuRscID);
      m68k_write_memory_16(eventP + 10, event->data.menuOpen.cause);
      break;
    case menuCloseEvent:
      break;
    case fldEnterEvent:
      m68k_write_memory_16(eventP +  8, event->data.fldEnter.fieldID);
      //m68k_write_memory_32(eventP + 10, event->data.fldEnter.pField ? (uint32_t)((uint8_t *)event->data.fldEnter.pField - ram) : 0);
      m68k_write_memory_32(eventP + 10, ptr2addr(ram, event->data.fldEnter.pField));
      break;
    case fldChangedEvent:
      m68k_write_memory_16(eventP +  8, event->data.fldChanged.fieldID);
      //m68k_write_memory_32(eventP + 10, event->data.fldChanged.pField ? (uint32_t)((uint8_t *)event->data.fldChanged.pField - ram) : 0);
      m68k_write_memory_32(eventP + 10, ptr2addr(ram, event->data.fldChanged.pField));
      break;
    case ctlEnterEvent:
      m68k_write_memory_16(eventP +  8, event->data.ctlEnter.controlID);
      //m68k_write_memory_32(eventP + 10, event->data.ctlEnter.pControl ? (uint32_t)((uint8_t *)event->data.ctlEnter.pControl - ram) : 0);
      m68k_write_memory_32(eventP + 10, ptr2addr(ram, event->data.ctlEnter.pControl));
      break;
    case ctlExitEvent:
      m68k_write_memory_16(eventP +  8, event->data.ctlExit.controlID);
      //m68k_write_memory_32(eventP + 10, event->data.ctlExit.pControl ? (uint32_t)((uint8_t *)event->data.ctlExit.pControl - ram) : 0);
      m68k_write_memory_32(eventP + 10, ptr2addr(ram, event->data.ctlExit.pControl));
      break;
    case ctlSelectEvent:
      m68k_write_memory_16(eventP +  8, event->data.ctlSelect.controlID);
      //m68k_write_memory_32(eventP + 10, event->data.ctlSelect.pControl ? (uint32_t)((uint8_t *)event->data.ctlSelect.pControl - ram) : 0);
      m68k_write_memory_32(eventP + 10, ptr2addr(ram, event->data.ctlSelect.pControl));
      m68k_write_memory_8 (eventP + 14, event->data.ctlSelect.on ? 1 : 0);
      m68k_write_memory_8 (eventP + 15, 0); // reserved
      m68k_write_memory_16(eventP + 16, event->data.ctlSelect.value);
      break;
    case ctlRepeatEvent:
      m68k_write_memory_16(eventP +  8, event->data.ctlRepeat.controlID);
      //m68k_write_memory_32(eventP + 10, event->data.ctlRepeat.pControl ? (uint32_t)((uint8_t *)event->data.ctlRepeat.pControl - ram) : 0);
      m68k_write_memory_32(eventP + 10, ptr2addr(ram, event->data.ctlRepeat.pControl));
      m68k_write_memory_32(eventP + 14, event->data.ctlRepeat.time);
      m68k_write_memory_16(eventP + 18, event->data.ctlRepeat.value);
      break;
    case lstEnterEvent:
      m68k_write_memory_16(eventP +  8, event->data.lstEnter.listID);
      //m68k_write_memory_32(eventP + 10, event->data.lstEnter.pList ? (uint32_t)((uint8_t *)event->data.lstEnter.pList - ram) : 0);
      m68k_write_memory_32(eventP + 10, ptr2addr(ram, event->data.lstEnter.pList));
      m68k_write_memory_16(eventP + 14, event->data.lstEnter.selection);
      break;
    case lstExitEvent:
      m68k_write_memory_16(eventP +  8, event->data.lstExit.listID);
      //m68k_write_memory_32(eventP + 10, event->data.lstExit.pList ? (uint32_t)((uint8_t *)event->data.lstExit.pList - ram) : 0);
      m68k_write_memory_32(eventP + 10, ptr2addr(ram, event->data.lstExit.pList));
      break;
    case lstSelectEvent:
      m68k_write_memory_16(eventP +  8, event->data.lstSelect.listID);
      //m68k_write_memory_32(eventP + 10, event->data.lstSelect.pList ? (uint32_t)((uint8_t *)event->data.lstSelect.pList - ram) : 0);
      m68k_write_memory_32(eventP + 10, ptr2addr(ram, event->data.lstSelect.pList));
      m68k_write_memory_16(eventP + 14, event->data.lstSelect.selection);
      break;
    case popSelectEvent:
      m68k_write_memory_16(eventP +  8, event->data.popSelect.controlID);
      //m68k_write_memory_32(eventP + 10, event->data.popSelect.controlP ? (uint32_t)((uint8_t *)event->data.popSelect.controlP - ram) : 0);
      m68k_write_memory_32(eventP + 10, ptr2addr(ram, event->data.popSelect.controlP));
      m68k_write_memory_16(eventP + 14, event->data.popSelect.listID);
      //m68k_write_memory_32(eventP + 16, event->data.popSelect.listP ? (uint32_t)((uint8_t *)event->data.popSelect.listP - ram) : 0);
      m68k_write_memory_32(eventP + 16, ptr2addr(ram, event->data.popSelect.listP));
      m68k_write_memory_16(eventP + 20, event->data.popSelect.selection);
      m68k_write_memory_16(eventP + 22, event->data.popSelect.priorSelection);
      break;
    case sclEnterEvent:
      m68k_write_memory_16(eventP +  8, event->data.sclEnter.scrollBarID);
      //m68k_write_memory_32(eventP + 10, event->data.sclEnter.pScrollBar ? (uint32_t)((uint8_t *)event->data.sclEnter.pScrollBar - ram) : 0);
      m68k_write_memory_32(eventP + 10, ptr2addr(ram, event->data.sclEnter.pScrollBar));
      break;
    case sclExitEvent:
      m68k_write_memory_16(eventP +  8, event->data.sclExit.scrollBarID);
      //m68k_write_memory_32(eventP + 10, event->data.sclExit.pScrollBar ? (uint32_t)((uint8_t *)event->data.sclExit.pScrollBar - ram) : 0);
      m68k_write_memory_32(eventP + 10, ptr2addr(ram, event->data.sclExit.pScrollBar));
      m68k_write_memory_16(eventP + 14, event->data.sclExit.value);
      m68k_write_memory_16(eventP + 16, event->data.sclExit.newValue);
      break;
    case sclRepeatEvent:
      m68k_write_memory_16(eventP +  8, event->data.sclRepeat.scrollBarID);
      //m68k_write_memory_32(eventP + 10, event->data.sclRepeat.pScrollBar ? (uint32_t)((uint8_t *)event->data.sclRepeat.pScrollBar - ram) : 0);
      m68k_write_memory_32(eventP + 10, ptr2addr(ram, event->data.sclRepeat.pScrollBar));
      m68k_write_memory_16(eventP + 14, event->data.sclRepeat.value);
      m68k_write_memory_16(eventP + 16, event->data.sclRepeat.newValue);
      m68k_write_memory_32(eventP + 18, event->data.sclRepeat.time);
      break;
    case frmGadgetEnterEvent:
      m68k_write_memory_16(eventP +  8, event->data.gadgetEnter.gadgetID);
      //a = event->data.gadgetEnter.gadgetP ? (uint32_t)((uint8_t *)event->data.gadgetEnter.gadgetP - ram) : 0;
      a = ptr2addr(ram, event->data.gadgetEnter.gadgetP);
      m68k_write_memory_32(eventP + 10, a);
      encode_gadget(a, event->data.gadgetEnter.gadgetP);
      break;
    case frmGadgetMiscEvent:
      m68k_write_memory_16(eventP +  8, event->data.gadgetMisc.gadgetID);
      //a = event->data.gadgetMisc.gadgetP ? (uint32_t)((uint8_t *)event->data.gadgetMisc.gadgetP - ram) : 0;
      a = ptr2addr(ram, event->data.gadgetMisc.gadgetP);
      m68k_write_memory_32(eventP + 10, a);
      m68k_write_memory_16(eventP + 14, event->data.gadgetMisc.selector);
      //m68k_write_memory_32(eventP + 16, event->data.gadgetMisc.dataP ? (uint32_t)((uint8_t *)event->data.gadgetMisc.dataP - ram) : 0);
      m68k_write_memory_32(eventP + 16, ptr2addr(ram, event->data.gadgetMisc.dataP));
      encode_gadget(a, event->data.gadgetMisc.gadgetP);
      break;
    case tblEnterEvent:
      m68k_write_memory_16(eventP +  8, event->data.tblEnter.tableID);
      //a = event->data.tblEnter.pTable ? (uint32_t)((uint8_t *)event->data.tblEnter.pTable - ram) : 0;
      a = ptr2addr(ram, event->data.tblEnter.pTable);
      m68k_write_memory_32(eventP + 10, a);
      m68k_write_memory_16(eventP + 14, event->data.tblEnter.row);
      m68k_write_memory_16(eventP + 16, event->data.tblEnter.column);
      break;
    case tblExitEvent:
      m68k_write_memory_16(eventP +  8, event->data.tblExit.tableID);
      //a = event->data.tblExit.pTable ? (uint32_t)((uint8_t *)event->data.tblExit.pTable - ram) : 0;
      a = ptr2addr(ram, event->data.tblExit.pTable);
      m68k_write_memory_32(eventP + 10, a);
      m68k_write_memory_16(eventP + 14, event->data.tblExit.row);
      m68k_write_memory_16(eventP + 16, event->data.tblExit.column);
      break;
    case tblSelectEvent:
      m68k_write_memory_16(eventP +  8, event->data.tblSelect.tableID);
      //a = event->data.tblSelect.pTable ? (uint32_t)((uint8_t *)event->data.tblSelect.pTable - ram) : 0;
      a = ptr2addr(ram, event->data.tblSelect.pTable);
      m68k_write_memory_32(eventP + 10, a);
      m68k_write_memory_16(eventP + 14, event->data.tblSelect.row);
      m68k_write_memory_16(eventP + 16, event->data.tblSelect.column);
      break;
    case winEnterEvent:
      //a = event->data.winEnter.enterWindow ? (uint32_t)((uint8_t *)event->data.winEnter.enterWindow - ram) : 0;
      a = ptr2addr(ram, event->data.winEnter.enterWindow);
      m68k_write_memory_32(eventP + 8, a);
      //a = event->data.winEnter.exitWindow ? (uint32_t)((uint8_t *)event->data.winEnter.exitWindow - ram) : 0;
      a = ptr2addr(ram, event->data.winEnter.exitWindow);
      m68k_write_memory_32(eventP + 12, a);
      break;
    case winExitEvent:
      //a = event->data.winExit.enterWindow ? (uint32_t)((uint8_t *)event->data.winExit.enterWindow - ram) : 0;
      a = ptr2addr(ram, event->data.winExit.enterWindow);
      m68k_write_memory_32(eventP + 8, a);
      //a = event->data.winExit.exitWindow ? (uint32_t)((uint8_t *)event->data.winExit.exitWindow - ram) : 0;
      a = ptr2addr(ram, event->data.winExit.exitWindow);
      m68k_write_memory_32(eventP + 12, a);
      break;
    case frmObjectFocusTakeEvent:
      m68k_write_memory_16(eventP +   8, event->data.frmObjectFocusTake.formID);
      m68k_write_memory_16(eventP +  10, event->data.frmObjectFocusTake.objectID);
      m68k_write_memory_32(eventP +  12, event->data.frmObjectFocusTake.dispatchHint);
      break;
    case frmObjectFocusLostEvent:
      m68k_write_memory_16(eventP +   8, event->data.frmObjectFocusLost.formID);
      m68k_write_memory_16(eventP +  10, event->data.frmObjectFocusLost.objectID);
      m68k_write_memory_32(eventP +  12, event->data.frmObjectFocusLost.dispatchHint);
      break;
    case inetSockReadyEvent:
      inetEvent = (INetEventType *)event;
      //m68k_write_memory_32(eventP +   8, (uint32_t)((uint8_t *)inetEvent->data.inetSockReady.sockH - ram));
      m68k_write_memory_32(eventP +   8, ptr2addr(ram, inetEvent->data.inetSockReady.sockH));
      m68k_write_memory_32(eventP +  12, inetEvent->data.inetSockReady.context);
      m68k_write_memory_8(eventP +   16, inetEvent->data.inetSockReady.inputReady);
      m68k_write_memory_8(eventP +   17, inetEvent->data.inetSockReady.outputReady);
      break;
    default:
      if (event->eType == inetSockStatusChangeEvent) {
        inetEvent = (INetEventType *)event;
        //m68k_write_memory_32(eventP +   8, (uint32_t)((uint8_t *)inetEvent->data.inetSockStatusChange.sockH - ram));
        m68k_write_memory_32(eventP +   8, ptr2addr(ram, inetEvent->data.inetSockStatusChange.sockH));
        m68k_write_memory_32(eventP +  12, inetEvent->data.inetSockStatusChange.context);
        m68k_write_memory_16(eventP +  16, inetEvent->data.inetSockStatusChange.status);
        m68k_write_memory_16(eventP +  18, inetEvent->data.inetSockStatusChange.sockErr);
      } else if (event->eType < firstUserEvent && !(event->eType >= firstWebLibEvent && event->eType < firstWebLibEvent + 256) && !(state->istate->flags & regFlagAcceptAnyEvent)) {
        sys_snprintf(buf, sizeof(buf)-1, "encode event %s (%d) incomplete", EvtGetEventName(event->eType), event->eType);
        emupalmos_panic(buf, EMUPALMOS_UNDECODED_EVENT);
      } else {
        for (i = 0; i < 16; i++) {
          m68k_write_memory_8(eventP + 8 + i, event->data.buffer[i]);
        }
      }
      break;
  }
}

void decode_rgb(uint32_t rgbP, RGBColorType *rgb) {
  if (rgbP && rgb) {
    rgb->index = m68k_read_memory_8(rgbP);
    rgb->r = m68k_read_memory_8(rgbP+1);
    rgb->g = m68k_read_memory_8(rgbP+2);
    rgb->b = m68k_read_memory_8(rgbP+3);
  }
}

void encode_rgb(uint32_t rgbP, RGBColorType *rgb) {
  if (rgbP && rgb) {
    m68k_write_memory_8(rgbP,     rgb->index);
    m68k_write_memory_8(rgbP + 1, rgb->r);
    m68k_write_memory_8(rgbP + 2, rgb->g);
    m68k_write_memory_8(rgbP + 3, rgb->b);
  }
}

void decode_rectangle(uint32_t rP, RectangleType *rect) {
  if (rP && rect) {
    rect->topLeft.x = m68k_read_memory_16(rP);
    rect->topLeft.y = m68k_read_memory_16(rP + 2);
    rect->extent.x  = m68k_read_memory_16(rP + 4);
    rect->extent.y  = m68k_read_memory_16(rP + 6);
  }
}

void encode_rectangle(uint32_t rP, RectangleType *rect) {
  if (rP && rect) {
    m68k_write_memory_16(rP,     rect->topLeft.x);
    m68k_write_memory_16(rP + 2, rect->topLeft.y);
    m68k_write_memory_16(rP + 4, rect->extent.x);
    m68k_write_memory_16(rP + 6, rect->extent.y);
  }
}

void decode_point(uint32_t pP, PointType *point) {
  if (pP && point) {
    point->x = m68k_read_memory_16(pP);
    point->y = m68k_read_memory_16(pP + 2);
  }
}

void encode_point(uint32_t pP, PointType *point) {
  if (pP && point) {
    m68k_write_memory_16(pP,     point->x);
    m68k_write_memory_16(pP + 2, point->y);
  }
}

void encode_deviceinfo(uint32_t deviceInfoP, DeviceInfoType *deviceInfo) {
  if (deviceInfoP && deviceInfo) {
    uint8_t *ram = pumpkin_heap_base();
    m68k_write_memory_32(deviceInfoP +  0, deviceInfo->serDevCreator);
    m68k_write_memory_32(deviceInfoP +  4, deviceInfo->serDevFtrInfo);
    m68k_write_memory_32(deviceInfoP +  8, deviceInfo->serDevMaxBaudRate);
    m68k_write_memory_32(deviceInfoP + 12, deviceInfo->serDevHandshakeBaud);
    //m68k_write_memory_32(deviceInfoP + 16, deviceInfo->serDevPortInfoStr ? ((uint8_t *)deviceInfo->serDevPortInfoStr - ram) : 0);
    m68k_write_memory_32(deviceInfoP + 16, ptr2addr(ram, deviceInfo->serDevPortInfoStr));
  }
}

void decode_NetSocketAddrType(uint32_t addrP, NetSocketAddrType *a) {
  if (addrP && a) {
    NetSocketAddrINType *addr = (NetSocketAddrINType *)a;
    addr->family = m68k_read_memory_16(addrP + 0);
    addr->port   = _NetSwap16(m68k_read_memory_16(addrP + 2));
    addr->addr   = m68k_read_memory_32(addrP + 4);
  }
}

void encode_NetSocketAddrType(uint32_t addrP, NetSocketAddrType *a) {
  if (addrP && a) {
    NetSocketAddrINType *addr = (NetSocketAddrINType *)a;
    m68k_write_memory_32(addrP + 0, addr->family);
    m68k_write_memory_32(addrP + 2, _NetSwap16(addr->port));
    m68k_write_memory_32(addrP + 4, addr->addr);
  }
}

/*
typedef struct {
  Char *    nameP;         // official name of host
  Char **   nameAliasesP;  // array of alias's for the name
  UInt16    addrType;      // address type of return addresses
  UInt16    addrLen;       // the length, in bytes, of the addresse
                           // Note this denotes length of a address, not # of addresses.
  UInt8 **  addrListP;     // array of ptrs to addresses in HBO
} NetHostInfoType;

typedef struct {
  NetHostInfoType hostInfo;         // high level results of call are here

  // The following fields contain the variable length data that hostInfo points to
  Char  name[netDNSMaxDomainName+1];      // hostInfo->name
  Char *aliasList[netDNSMaxAliases+1];    // +1 for 0 termination.
  Char  aliases[netDNSMaxAliases][netDNSMaxDomainName+1];

  NetIPAddr *addressList[netDNSMaxAddresses];
  NetIPAddr address[netDNSMaxAddresses];

} NetHostInfoBufType;
*/

void encode_NetHostInfoBufType(uint32_t bufP, NetHostInfoBufType *buf) {
  uint32_t i, j, offset, offset0;

  if (bufP && buf) {
    // hostInfo
    m68k_write_memory_32(bufP +  0, bufP + 16);
    m68k_write_memory_16(bufP +  8, buf->hostInfo.addrType);
    m68k_write_memory_16(bufP + 10, buf->hostInfo.addrLen);

    offset = 16;
    // name
    for (i = 0; i < netDNSMaxDomainName+1; i++, offset++) {
      m68k_write_memory_8(bufP + offset, buf->name[i]);
    }

    m68k_write_memory_32(bufP + 4, bufP + offset);

    // aliases
    offset0 = offset;
    for (i = 0; i < netDNSMaxAliases; i++, offset += 4) {
      m68k_write_memory_32(bufP + offset, bufP + offset0 + (netDNSMaxAliases+1)*4 + i*(netDNSMaxDomainName+1));
    }
    m68k_write_memory_32(bufP + offset, 0);
    offset += 4;
    for (i = 0; i < netDNSMaxAliases; i++) {
      for (j = 0; j < netDNSMaxDomainName+1; j++, offset++) {
        m68k_write_memory_8(bufP + offset, buf->aliases[i][j]);
      }
    }

    m68k_write_memory_32(bufP + 12, bufP + offset);

    // addresses
    offset0 = offset;
    for (i = 0; i < netDNSMaxAddresses; i++, offset += 4) {
      m68k_write_memory_32(bufP + offset, bufP + offset0 + netDNSMaxAddresses*4 + i*4);
    }
    for (i = 0; i < netDNSMaxAddresses; i++, offset += 4) {
      m68k_write_memory_32(bufP + offset, buf->address[i]);
    }
  }
}

/*
typedef struct {
  Char name[netConfigNameSize]; // name of configuration
} NetConfigNameType;
*/

void decode_NetConfigNameType(uint32_t nameArrayP, NetConfigNameType *nameArray) {
  uint32_t i;

  if (nameArrayP && nameArray) {
    for (i = 0; i < netConfigNameSize; i++) {
      nameArray->name[i] = m68k_read_memory_8(nameArrayP + i);
    }
  }
}

void encode_NetConfigNameType(uint32_t nameArrayP, NetConfigNameType *nameArray) {
  uint32_t i;

  if (nameArrayP && nameArray) {
    for (i = 0; i < netConfigNameSize; i++) {
      m68k_write_memory_8(nameArrayP + i, nameArray->name[i]);
    }
  }
}

void decode_INetURLType(uint32_t urlP, INetURLType *url) {
  uint8_t *ram;
  uint32_t addr;

  if (urlP && url) {
    ram = pumpkin_heap_base();
    url->version = m68k_read_memory_16(urlP);

    addr = m68k_read_memory_32(urlP + 2);
    url->schemeP = addr ? ram + addr : NULL;
    url->schemeLen = m68k_read_memory_16(urlP + 6);
    url->schemeEnum = m68k_read_memory_16(urlP + 8);

    addr = m68k_read_memory_32(urlP + 10);
    url->usernameP = addr ? ram + addr : NULL;
    url->usernameLen = m68k_read_memory_16(urlP + 14);

    addr = m68k_read_memory_32(urlP + 16);
    url->passwordP = addr ? ram + addr : NULL;
    url->passwordLen = m68k_read_memory_16(urlP + 20);

    addr = m68k_read_memory_32(urlP + 22);
    url->hostnameP = addr ? ram + addr : NULL;
    url->hostnameLen = m68k_read_memory_16(urlP + 26);

    url->port = m68k_read_memory_16(urlP + 28);

    addr = m68k_read_memory_32(urlP + 30);
    url->pathP = addr ? ram + addr : NULL;
    url->pathLen = m68k_read_memory_16(urlP + 34);

    addr = m68k_read_memory_32(urlP + 36);
    url->paramP = addr ? ram + addr : NULL;
    url->paramLen = m68k_read_memory_16(urlP + 40);

    addr = m68k_read_memory_32(urlP + 42);
    url->queryP = addr ? ram + addr : NULL;
    url->queryLen = m68k_read_memory_16(urlP + 46);

    addr = m68k_read_memory_32(urlP + 48);
    url->fragP = addr ? ram + addr : NULL;
    url->fragLen = m68k_read_memory_16(urlP + 52);
  }
}

void encode_INetURLType(uint32_t urlP, INetURLType *url) {
  uint8_t *ram;

  if (urlP && url) {
    ram = pumpkin_heap_base();
    m68k_write_memory_16(urlP, url->version);

    m68k_write_memory_32(urlP + 2, url->schemeP ? (url->schemeP - ram) : 0);
    m68k_write_memory_16(urlP + 6, url->schemeLen);
    m68k_write_memory_16(urlP + 8, url->schemeEnum);
    debug(DEBUG_INFO, "EmuPalmOS", "encode_INetURLType scheme 0x%08X %u \"%.*s\" %u",
      (UInt32)(url->schemeP - ram), url->schemeLen, url->schemeLen, url->schemeP, url->schemeEnum);

    m68k_write_memory_32(urlP + 10, url->usernameP ? (url->usernameP - ram) : 0);
    m68k_write_memory_16(urlP + 14, url->usernameLen);

    m68k_write_memory_32(urlP + 16, url->passwordP ? (url->passwordP - ram) : 0);
    m68k_write_memory_16(urlP + 20, url->passwordLen);

    m68k_write_memory_32(urlP + 22, url->hostnameP ? (url->hostnameP - ram) : 0);
    m68k_write_memory_16(urlP + 26, url->hostnameLen);

    m68k_write_memory_16(urlP + 28, url->port);

    m68k_write_memory_32(urlP + 30, url->pathP ? (url->pathP - ram) : 0);
    m68k_write_memory_16(urlP + 34, url->pathLen);
    debug(DEBUG_INFO, "EmuPalmOS", "encode_INetURLType path 0x%08X %u \"%.*s\"",
      (UInt32)((url->pathP - ram)), url->pathLen, url->pathLen, url->pathP);

    m68k_write_memory_32(urlP + 36, url->paramP ? (url->paramP - ram) : 0);
    m68k_write_memory_16(urlP + 40, url->paramLen);

    m68k_write_memory_32(urlP + 42, url->queryP ? (url->queryP - ram) : 0);
    m68k_write_memory_16(urlP + 46, url->queryLen);

    m68k_write_memory_32(urlP + 48, url->fragP ? (url->fragP - ram) : 0);
    m68k_write_memory_16(urlP + 52, url->fragLen);
  }
}

void encode_INetURLInfoType(uint32_t urlInfoP, INetURLInfoType *info) {
  if (urlInfoP && info) {
    m68k_write_memory_16(urlInfoP + 0, info->version);
    m68k_write_memory_16(urlInfoP + 2, info->flags);
    m68k_write_memory_32(urlInfoP + 4, info->undefined);
  }
}

void decode_FileInfoType(uint32_t fileInfoP, FileInfoType *fileInfo) {
  if (fileInfoP && fileInfo) {
    uint8_t *ram = pumpkin_heap_base();
    uint32_t a = m68k_read_memory_32(fileInfoP + 4);
    fileInfo->nameP = a ? (char *)ram + a : NULL;
    fileInfo->nameBufLen = m68k_read_memory_16(fileInfoP + 8);
  }
}

void encode_FileInfoType(uint32_t fileInfoP, FileInfoType *fileInfo) {
  uint32_t i;

  if (fileInfoP && fileInfo) {
    m68k_write_memory_32(fileInfoP + 0, fileInfo->attributes);
    if (fileInfo->nameP) {
      uint32_t a = m68k_read_memory_32(fileInfoP + 4);
      for (i = 0; i < fileInfo->nameBufLen && fileInfo->nameP[i]; i++) {
        m68k_write_memory_8(a + i, fileInfo->nameP[i]);
      }
      if (i < fileInfo->nameBufLen) {
        m68k_write_memory_8(a + i, 0);
      }
    }
  }
}

void decode_smfoptions(uint32_t selP, SndSmfOptionsType *options) {
  if (selP && options) {
    options->dwStartMilliSec = m68k_read_memory_32(selP);
    options->dwEndMilliSec = m68k_read_memory_32(selP + 4);
    options->amplitude = m68k_read_memory_16(selP + 8);
    options->interruptible = m68k_read_memory_8(selP + 10);
  }
}

void decode_sndcmd(uint32_t cmdP, SndCommandType *cmd) {
  if (cmdP && cmd) {
    cmd->cmd = m68k_read_memory_8(cmdP);
    cmd->param1 = m68k_read_memory_32(cmdP + 2);
    cmd->param2 = m68k_read_memory_16(cmdP + 6);
    cmd->param3 = m68k_read_memory_16(cmdP + 8);
  }
}

/*
typedef struct VolumeInfoTag {
        UInt32  attributes;                     // read-only etc.
        UInt32  fsType;                         // Filesystem type for this volume (defined below)
        UInt32  fsCreator;                      // Creator code of filesystem driver for this volume.  For use with VFSCustomControl().
        UInt32  mountClass;                     // mount class that mounted this volume

        // For slot based filesystems: (mountClass = vfsMountClass_SlotDriver)
        UInt16  slotLibRefNum;          // Library on which the volume is mounted
        UInt16  slotRefNum;                     // ExpMgr slot number of card containing volume
        UInt32  mediaType;                      // Type of card media (mediaMemoryStick, mediaCompactFlash, etc...)
        UInt32  reserved;                       // reserved for future use (other mountclasses may need more space)
} VolumeInfoType;
*/

void encode_VolumeInfoType(uint32_t volInfoP, VolumeInfoType *volInfo) {
  if (volInfoP && volInfo) {
    m68k_write_memory_32(volInfoP +  0, volInfo->attributes);
    m68k_write_memory_32(volInfoP +  4, volInfo->fsType);
    m68k_write_memory_32(volInfoP +  8, volInfo->fsCreator);
    m68k_write_memory_32(volInfoP + 12, volInfo->mountClass);
    m68k_write_memory_16(volInfoP + 16, volInfo->slotLibRefNum);
    m68k_write_memory_16(volInfoP + 18, volInfo->slotRefNum);
    m68k_write_memory_32(volInfoP + 20, volInfo->mediaType);
    m68k_write_memory_32(volInfoP + 24, volInfo->reserved);
  }
}

void decode_notify(uint32_t notifyP, SysNotifyParamType *notify) {
  char buf1[8], buf2[8];
  notif_union_t param;

  if (notifyP && notify) {
    uint8_t *ram = pumpkin_heap_base();
    notify->notifyType = m68k_read_memory_32(notifyP + 0);
    notify->broadcaster = m68k_read_memory_32(notifyP + 4);
    uint32_t notifyDetailsP = m68k_read_memory_32(notifyP + 8);
    uint32_t userDataP = m68k_read_memory_32(notifyP + 12);
    notify->userDataP = userDataP ? ram + userDataP : NULL;
    notify->handled = m68k_read_memory_8(notifyP + 16);

    pumpkin_id2s(notify->notifyType, buf1);
    if (notify->broadcaster) {
      pumpkin_id2s(notify->broadcaster, buf2);
    } else {
      sys_strcpy(buf2, "<none>");
    }
    debug(DEBUG_TRACE, "EmuPalmOS", "SysNotifyParamType '%s' from '%s' details 0x%08X handled %d", buf1, buf2, notifyDetailsP, notify->handled);

    if (notifyDetailsP) {
      notify->notifyDetailsP = &param;
      decode_notif(notify->notifyType, notifyDetailsP, (notif_union_t *)notify->notifyDetailsP);
    }
  }
}

void encode_notify(uint32_t notifyP, SysNotifyParamType *notify) {
  if (notifyP && notify) {
    uint8_t *ram = pumpkin_heap_base();
    uint32_t notifyDetailsP, userDataP;

    if (notify->notifyDetailsP) {
      notifyDetailsP = notifyP + 18; // after SysNotifyParamType
      encode_notif(notify->notifyType, notifyDetailsP, (notif_union_t *)notify->notifyDetailsP);
    } else {
      notifyDetailsP = 0;
    }

    userDataP = notify->userDataP ? ((uint8_t *)notify->userDataP - ram) : 0;

    m68k_write_memory_32(notifyP +  0, notify->notifyType);
    m68k_write_memory_32(notifyP +  4, notify->broadcaster);
    m68k_write_memory_32(notifyP +  8, notifyDetailsP);
    m68k_write_memory_32(notifyP + 12, userDataP);
    m68k_write_memory_8(notifyP +  16, notify->handled);
    m68k_write_memory_8(notifyP +  17, 0); // reserved2
  }
}

void decode_ExgSocketType(uint32_t sockP, ExgSocketType *sock) {
  if (sockP && sock) {
    char *ram = pumpkin_heap_base();
    sock->libraryRef = m68k_read_memory_16(sockP + 0);
    sock->socketRef = m68k_read_memory_32(sockP + 2);
    sock->target = m68k_read_memory_32(sockP + 6);
    sock->count = m68k_read_memory_32(sockP + 10);
    sock->length = m68k_read_memory_32(sockP + 14);
    sock->time = m68k_read_memory_32(sockP + 18);
    sock->appData = m68k_read_memory_32(sockP + 22);
    sock->goToCreator = m68k_read_memory_32(sockP + 26);
    sock->goToParams.dbCardNo = m68k_read_memory_16(sockP + 30);
    sock->goToParams.dbID = m68k_read_memory_32(sockP + 32);
    sock->goToParams.recordNum = m68k_read_memory_16(sockP + 36);
    sock->goToParams.uniqueID = m68k_read_memory_32(sockP + 38);
    sock->goToParams.matchCustom = m68k_read_memory_32(sockP + 42);
    uint16_t attr = m68k_read_memory_16(sockP + 46);
    sock->localMode  = (attr & 0x8000) != 0;
    sock->packetMode = (attr & 0x4000) != 0;
    sock->noGoTo     = (attr & 0x2000) != 0;
    sock->noStatus   = (attr & 0x1000) != 0;
    sock->preview    = (attr & 0x0800) != 0;
    sock->reserved   = 0;
    uint32_t description = m68k_read_memory_32(sockP + 48);
    uint32_t type = m68k_read_memory_32(sockP + 52);
    uint32_t name = m68k_read_memory_32(sockP + 56);
    sock->description = description ? ram + description : NULL;
    sock->type = type ? ram + type : NULL;
    sock->name = name ? ram + name : NULL;
  }
}

static int cpu_instr_callback(unsigned int pc);
static int cpu_instr_callback2(unsigned int pc);

// unsigned long Call68KFuncType(const void *emulStateP, unsigned long trapOrFunction, const void *argsOnStackP, unsigned long argsSizeAndwantA0)
static uint32_t call68K_func(uint32_t emulStateP, uint32_t trapOrFunction, uint32_t argsOnStackP, uint32_t argsSizeAndwantA0) {
  uint8_t *ram = pumpkin_heap_base();
  uint8_t *emulState;
  uint8_t *argsOnStack;
  m68ki_cpu_core old_cpu, aux_cpu;
  uint32_t argsSize, wantA0, selector, a4, a5, sp, r = 0;
  m68k_state_t *m68k_state;
  emu_state_t *state;

  debug(DEBUG_TRACE, "EmuPalmOS", "call68K_func(emulState=0x%08X, trapOrFn=0x%08X, args=0x%08X, argsSize=0x%08x)",
    emulStateP, trapOrFunction, argsOnStackP, argsSizeAndwantA0);

  // emulStateP: Pointer to the PACE emulation state. Supply the pointer that was passed to your ARM function by PACE.
  emulState = emulStateP ? ram + emulStateP : NULL;

  // argsOnStackP: Native (little-endian) pointer to a block of memory to be copied to the 68K stack prior to the function call. This memory normally contains the arguments for the 68K function being called. Call68KFuncType pops these values from the 68K stack before returning.
  argsOnStack = argsOnStackP ? ram + argsOnStackP : NULL;

  // argsSizeAndwantA0: The number of bytes, in little-endian format, from argsOnStackP that are to be copied to the 68K emulator stack. If the function or trap returns its result in 68K register A0 (as when the result is a pointer type), you must OR the byte count with kPceNativeWantA0.
  argsSize = argsSizeAndwantA0 & ~kPceNativeWantA0;
  wantA0 = (argsSizeAndwantA0 & kPceNativeWantA0) ? 1 : 0;
  debug(DEBUG_TRACE, "EmuPalmOS", "call68K_func argsSize %d, wantA0 %d", argsSize, wantA0);

  state = pumpkin_get_local_storage(emu_key);

  // trapOrFunction: The trap number AND’ed with kPceNativeTrapNoMask, or a pointer to the function to call. Any value less than kPceNativeTrapNoMask is treated as a trap number.
  if (trapOrFunction < kPceNativeTrapNoMask) {
    debug(DEBUG_TRACE, "EmuPalmOS", "call68K_func trap 0x%04X", 0xA000 | trapOrFunction);
    sp = m68k_get_reg(NULL, M68K_REG_SP);
    sp -= argsSize;
    debug(DEBUG_TRACE, "EmuPalmOS", "call68K_func argsOnStack 0x%08X (%u bytes):", argsOnStackP, argsSize);
    debug_bytes(DEBUG_TRACE, "EmuPalmOS", argsOnStack, argsSize);
    sys_memcpy(ram + sp, argsOnStack, argsSize);
    m68k_set_reg(M68K_REG_SP, sp);

    if (emulState) {
      // ARM apps store the syscall selector at offset 0x0C of emulState
      get4l(&selector, emulState, 0x0C);
      m68k_set_reg(M68K_REG_D2, selector);
    }

    palmos_systrap(0xA000 | trapOrFunction);

#if defined(LOGTRAP)
    logtrap_def *def = logtrap_get_def();
    if (def && state->lt) {
      def->rethook(state->lt, 0xFF00A000 | trapOrFunction);
    }
#endif

    r = m68k_get_reg(NULL, wantA0 ? M68K_REG_A0 : M68K_REG_D0);
    debug(DEBUG_TRACE, "EmuPalmOS", "call68K_func return %s=0x%08X", wantA0 ? "A0" : "D0", r);
    m68k_set_reg(M68K_REG_SP, sp + argsSize);

  } else {
    debug(DEBUG_TRACE, "EmuPalmOS", "call68K_func function 0x%08X", trapOrFunction);
    sp = m68k_get_reg(NULL, M68K_REG_SP);
    sp -= argsSize;
    debug(DEBUG_TRACE, "EmuPalmOS", "call68K_func argsOnStack 0x%08X (%u bytes):", argsOnStackP, argsSize);
    debug_bytes(DEBUG_TRACE, "EmuPalmOS", argsOnStack, argsSize);
    sys_memcpy(ram + sp, argsOnStack, argsSize);

    // return address: 0x00000000 so that m68k_execute aborts the loop
    sp -= 4;
    m68k_write_memory_32(sp, 0);

    a4 = m68k_get_reg(NULL, M68K_REG_A4);
    a5 = m68k_get_reg(NULL, M68K_REG_A5);
    m68k_get_context(&old_cpu);

    MemSet(&aux_cpu, sizeof(m68ki_cpu_core), 0);
    aux_cpu.palmos = 1;
    m68k_set_context(&aux_cpu);
    m68k_init();
    m68k_set_cpu_type(state->istate->heap_size == 0x00800000 ? M68K_CPU_TYPE_68000 : M68K_CPU_TYPE_68020);
    m68k_pulse_reset();
    m68k_set_reg(M68K_REG_PC, trapOrFunction);
    m68k_set_reg(M68K_REG_SP, sp);
    m68k_set_reg(M68K_REG_A4, a4);
    m68k_set_reg(M68K_REG_A5, a5);
    m68k_set_instr_hook_callback(cpu_instr_callback);
    m68k_set_instr_hook2_callback(cpu_instr_callback2);

    m68k_state = m68k_get_state();
    for (; !emupalmos_finished() && !thread_must_end() && !pumpkin_killed();) {
      if (pumpkin_audio_check(-1)) {
        EvtPumpEvents(0);
      }
      if (m68k_execute(m68k_state, 10000) == -1) break;
      pumpkin_yield();
    }
    r = m68k_get_reg(NULL, wantA0 ? M68K_REG_A0 : M68K_REG_D0);
    debug(DEBUG_TRACE, "EmuPalmOS", "call68K_func function 0x%08X returned %d (0x%08X) finished %d", trapOrFunction, r, r, emupalmos_finished());

    m68k_set_context(&old_cpu);
  }

  return r;
}

Int16 CallCompareFunction(UInt32 comparF, void *e1, void *e2, Int32 other) {
  uint32_t a, argsSize;
  uint8_t *p;
  Int16 r = 0;

  argsSize = sizeof(uint32_t) * 3;

  if ((p = pumpkin_heap_alloc(argsSize, "CallCompareFunction")) != NULL) {
    uint8_t *ram = pumpkin_heap_base();
    a = p - ram;
    m68k_write_memory_32(a, (uint8_t *)e1 - ram);
    m68k_write_memory_32(a + 4, (uint8_t *)e2 - ram);
    m68k_write_memory_32(a + 8, other);
    debug(DEBUG_TRACE, "EmuPalmOS", "CallCompareFunction 0x%08X 0x%08X 0x%08X %d ...", comparF, (uint32_t)((uint8_t *)e1 - ram), (uint32_t)((uint8_t *)e2 - ram), other);
    r = call68K_func(0, comparF, a, argsSize) & 0xFFFF;
    debug(DEBUG_TRACE, "EmuPalmOS", "CallCompareFunction returned %d", r);
    pumpkin_heap_free(p, "CallCompareFunction");
  }

  return r;
}

static void logtrap_install(emu_state_t *state, UInt32 creator);
static emu_state_t *emupalmos_new(void);

Err CallSndFunc(UInt32 addr, UInt32 data, UInt32 channel, UInt32 buffer, UInt32 nsamples) {
  // Err SndStreamBufferCallback(void *userdata, SndStreamRef channel, void *buffer, UInt32 numberofframes)
  emu_state_t *oldState, *state;
  uint32_t a, argsSize;
  uint8_t *p;
  Err r = 0;

  oldState = pumpkin_get_local_storage(emu_key);
  state = pumpkin_get_local_storage(emu2_key);
  if (state == NULL) {
    state = emupalmos_new();
    logtrap_install(state, pumpkin_get_app_creator());
    pumpkin_set_local_storage(emu2_key, state);
  }   
  pumpkin_set_local_storage(emu_key, state);

  argsSize = sizeof(uint32_t) * 4;

  if ((p = pumpkin_heap_alloc(argsSize + 1024, "CallSndFunc")) != NULL) {
    uint8_t *ram = pumpkin_heap_base();
    a = p - ram;
    m68k_set_reg(M68K_REG_SP, a + argsSize + 1024);
    m68k_write_memory_32(a, data);
    m68k_write_memory_32(a + 4, channel);
    m68k_write_memory_32(a + 8, buffer);
    m68k_write_memory_32(a + 12, nsamples);
    r = call68K_func(0, addr, a, argsSize) & 0xFFFF;
    debug(DEBUG_TRACE, "EmuPalmOS", "CallSndFunc(0x%08X 0x%08X %u 0x%08X %u): %d", addr, data, channel, buffer, nsamples, r);
    pumpkin_heap_free(p, "CallSndFunc");
  }

  pumpkin_set_local_storage(emu_key, oldState);

  return r;
}

Err CallSndFuncArm(UInt32 addr, UInt32 data, UInt32 channel, UInt32 buffer, UInt32 nsamples) {
  // Err SndStreamBufferCallback(void *userdata, SndStreamRef channel, void *buffer, UInt32 numberofframes)
  emu_state_t *oldState, *state;
  uint32_t stackAddr;
  uint8_t *ram = pumpkin_heap_base();
  Err err = 0;

  oldState = pumpkin_get_local_storage(emu_key);
  state = pumpkin_get_local_storage(emu2_key);
  if (state == NULL) {
    state = emupalmos_new();
    pumpkin_set_local_storage(emu2_key, state);
  }
  pumpkin_set_local_storage(emu_key, state);

  state = pumpkin_get_local_storage(emu_key);
  stackAddr = state->istate->armStack - ram;
  state->istate->armp->armSetReg(state->arm, 13, stackAddr + stackSize); // SP
  err = arm_native_call_sub(addr, 0, data, channel, buffer, nsamples);
  debug(DEBUG_TRACE, "ARM", "CallSndFuncArm(0x%08X 0x%08X %u 0x%08X %u): %d", addr, data, channel, buffer, nsamples, err);

  pumpkin_set_local_storage(emu_key, oldState);

  return err;
}

Err CallSndVFunc(UInt32 addr, UInt32 data, UInt32 channel, UInt32 buffer, UInt32 *nbytes) {
  // Err SndStreamVariableBufferCallback(void *userdata, SndStreamRef channel, void *buffer, UInt32 *bufferSizeP)
  emu_state_t *oldState;
  uint32_t a, argsSize;
  uint8_t *p;
  Err r = 0;

  oldState = emupalmos_install();

  argsSize = sizeof(uint32_t) * 4;

  if ((p = pumpkin_heap_alloc(argsSize + sizeof(UInt32) + 1024, "CallSndFunc")) != NULL) {
    uint8_t *ram = pumpkin_heap_base();
    a = p - ram;
    m68k_set_reg(M68K_REG_SP, a + argsSize + sizeof(UInt32) + 1024);
    m68k_write_memory_32(a, data);
    m68k_write_memory_32(a + 4, channel);
    m68k_write_memory_32(a + 8, buffer);
    m68k_write_memory_32(a + 12, a + argsSize);
    m68k_write_memory_32(a + argsSize, *nbytes);
    debug(DEBUG_TRACE, "EmuPalmOS", "CallSndVFunc 0x%08X 0x%08X %u 0x%08X %u ...", addr, data, channel, buffer, *nbytes);
    r = call68K_func(0, addr, a, argsSize) & 0xFFFF;
    *nbytes = m68k_read_memory_32(a + argsSize);
    pumpkin_heap_free(p, "CallSndFunc");
  }

  emupalmos_deinstall(oldState);

  return r;
}

Err CallSndVFuncArm(UInt32 addr, UInt32 data, UInt32 channel, UInt32 buffer, UInt32 *nbytes) {
  return 0;
}

Boolean CallPrgCallback(UInt32 addr, UInt32 data) {
  uint32_t a, argsSize;
  uint8_t *p;
  Boolean handled = false;

  debug(DEBUG_TRACE, "EmuPalmOS", "CallPrgCallback addr 0x%08X data 0x%08X", addr, data);
  argsSize = sizeof(uint32_t);

  if ((p = pumpkin_heap_alloc(argsSize, "CallPrg")) != NULL) {
    uint8_t *ram = pumpkin_heap_base();
    a = p - ram;
    m68k_write_memory_32(a, data);
    handled = (call68K_func(0, addr, a, argsSize) & 0xFF) != 0x00;
    pumpkin_heap_free(p, "CallPrg");
  }
  debug(DEBUG_TRACE, "EmuPalmOS", "CallPrgCallback handled %d", handled);

  return handled;
}

Boolean CallFormHandler(UInt32 addr, EventType *eventP) {
  uint32_t a, argsSize, eventOffset;
  uint8_t *p;
  Boolean handled = false;

  debug(DEBUG_TRACE, "EmuPalmOS", "CallFormHandler addr 0x%08X event %d", addr, eventP->eType);
  argsSize = sizeof(uint32_t);
  eventOffset = argsSize;

  if ((p = pumpkin_heap_alloc(argsSize + sizeof(EventType), "CallForm")) != NULL) {
    uint8_t *ram = pumpkin_heap_base();
    a = p - ram;
    m68k_write_memory_32(a, a + eventOffset);
    encode_event(a + eventOffset, eventP);
    handled = (call68K_func(0, addr, a, argsSize) & 0xFF) != 0x00;
    pumpkin_heap_free(p, "CallForm");
  }
  debug(DEBUG_TRACE, "EmuPalmOS", "CallFormHandler handled %d", handled);

  return handled;
}

Boolean CallGadgetHandler(UInt32 addr, FormGadgetTypeInCallback *gadgetP, UInt16 cmd, EventType *eventP) {
  uint32_t a, argsSize, gadgetOffset, eventOffset;
  uint8_t *p;
  Boolean handled = false;

  argsSize = sizeof(uint32_t) + sizeof(uint16_t) + sizeof(uint32_t);
  gadgetOffset = argsSize;
  eventOffset = argsSize + sizeof(FormGadgetTypeInCallback);

  if ((p = pumpkin_heap_alloc(argsSize + sizeof(FormGadgetTypeInCallback) + sizeof(EventType), "CallGadget")) != NULL) {
    uint8_t *ram = pumpkin_heap_base();
    a = p - ram;
    m68k_write_memory_32(a, a + gadgetOffset);
    m68k_write_memory_16(a + sizeof(uint32_t), cmd);
    m68k_write_memory_32(a + sizeof(uint32_t) + sizeof(uint16_t), eventP ? a + eventOffset : 0);
    encode_gadget(a + gadgetOffset, (FormGadgetType *)gadgetP);
    if (eventP) encode_event(a + eventOffset, eventP);
    handled = call68K_func(0, addr, a, argsSize);
    pumpkin_heap_free(p, "CallGadget");
  }

  return handled;
}

void CallListDrawItem(UInt32 addr, Int16 i, RectangleType *rect, char **text) {
  uint32_t a, argsSize, rectOffset;
  uint8_t *p;

  argsSize = sizeof(int16_t) + sizeof(uint32_t) + sizeof(uint32_t);
  rectOffset = argsSize;

  if ((p = pumpkin_heap_alloc(argsSize + sizeof(RectangleType), "CallList")) != NULL) {
    uint8_t *ram = pumpkin_heap_base();
    a = p - ram;
    m68k_write_memory_16(a, i);
    m68k_write_memory_32(a + sizeof(int16_t), a + rectOffset);
    m68k_write_memory_32(a + sizeof(int16_t) + sizeof(uint32_t), text ? (uint8_t *)&text[0] - ram : 0);
    encode_rectangle(a + rectOffset, rect);
    call68K_func(0, addr, a, argsSize);
    pumpkin_heap_free(p, "CallList");
  }
}

void CallTableDrawItem(UInt32 addr, TableType *tableP, Int16 row, Int16 column, RectangleType *rect) {
  uint32_t a, argsSize, rectOffset;
  uint8_t *p;

  debug(DEBUG_TRACE, "EmuPalmOS", "CallTableDrawItem(0x%08X, %p, %d, %d, [%d,%d,%d,%d])", addr, tableP, row, column, rect->topLeft.x, rect->topLeft.y, rect->extent.x, rect->extent.y);
  argsSize = sizeof(uint32_t) + sizeof(int16_t) + sizeof(int16_t) + sizeof(uint32_t);
  rectOffset = argsSize;

  if ((p = pumpkin_heap_alloc(argsSize + sizeof(RectangleType), "CallTable")) != NULL) {
    uint8_t *ram = pumpkin_heap_base();
    a = p - ram;
    m68k_write_memory_32(a, (uint8_t *)tableP - ram);
    m68k_write_memory_16(a + sizeof(uint32_t), row);
    m68k_write_memory_16(a + sizeof(uint32_t) + sizeof(int16_t), column);
    m68k_write_memory_32(a + sizeof(uint32_t) + sizeof(int16_t) + sizeof(int16_t), a + rectOffset);
    encode_rectangle(a + rectOffset, rect);
    call68K_func(0, addr, a, argsSize);
    pumpkin_heap_free(p, "CallTable");
  }
}

Boolean CallTableSaveData(UInt32 addr, TableType *tableP, Int16 row, Int16 column) {
  uint32_t a, argsSize;
  uint8_t *p;
  Boolean r = false;

  debug(DEBUG_TRACE, "EmuPalmOS", "CallTableSaveData(0x%08X, %p, %d, %d)", addr, tableP, row, column);
  argsSize = sizeof(uint32_t) + sizeof(int16_t) + sizeof(int16_t);

  if ((p = pumpkin_heap_alloc(argsSize, "CallTable")) != NULL) {
    uint8_t *ram = pumpkin_heap_base();
    a = p - ram;
    m68k_write_memory_32(a, (uint8_t *)tableP - ram);
    m68k_write_memory_16(a + sizeof(uint32_t), row);
    m68k_write_memory_16(a + sizeof(uint32_t) + sizeof(int16_t), column);
    r = call68K_func(0, addr, a, argsSize);
    pumpkin_heap_free(p, "CallTable");
  }

  return r;
}

Err CallTableLoadData(UInt32 addr, TableType *tableP, Int16 row, Int16 column, Boolean editable, MemHandle *dataH, Int16 *dataOffset, Int16 *dataSize, FieldPtr fld) {
  uint32_t a, argsSize, handleOffset, dOffset, d;
  uint16_t w;
  uint8_t *p;
  Err err = errNone;

  debug(DEBUG_TRACE, "EmuPalmOS", "CallTableLoadData(0x%08X, %p, %d, %d)", addr, tableP, row, column);
  argsSize = sizeof(uint32_t) + 3*sizeof(int16_t) + 4*sizeof(uint32_t);
  handleOffset = argsSize;
  dOffset = handleOffset + sizeof(MemHandle);

  if ((p = pumpkin_heap_alloc(argsSize +  sizeof(MemHandle) + 2*sizeof(Int16), "CallTable")) != NULL) {
    uint8_t *ram = pumpkin_heap_base();
    a = p - ram;
    m68k_write_memory_32(a, (uint8_t *)tableP - ram);
    m68k_write_memory_16(a + sizeof(uint32_t), row);
    m68k_write_memory_16(a + sizeof(uint32_t) + sizeof(int16_t), column);
    m68k_write_memory_8(a + sizeof(uint32_t) + 2*sizeof(int16_t), editable); // Boolean takes 2 bytes on the stack, but is written as a byte
    m68k_write_memory_32(a + sizeof(uint32_t) + 3*sizeof(int16_t), a + handleOffset);
    m68k_write_memory_32(a + sizeof(uint32_t) + 3*sizeof(int16_t) + sizeof(uint32_t), a + dOffset);
    m68k_write_memory_32(a + sizeof(uint32_t) + 3*sizeof(int16_t) + 2*sizeof(uint32_t), a + dOffset + 2);
    m68k_write_memory_32(a + sizeof(uint32_t) + 3*sizeof(int16_t) + 3*sizeof(uint32_t), (uint8_t *)fld - ram);
    err = call68K_func(0, addr, a, argsSize);
    get4b(&d, p, handleOffset);
    *dataH = d ? ram + d : NULL;
    get2b(&w, p, dOffset);
    *dataOffset = w;
    get2b(&w, p, dOffset + 2);
    *dataSize = w;
    pumpkin_heap_free(p, "CallTable");
  }

  return err;
}

Int16 CallDmCompare(UInt32 addr, UInt32 rec1, UInt32 rec2, Int16 other, UInt32 rec1SortInfo, UInt32 rec2SortInfo, UInt32 appInfoH) {
  uint32_t a, argsSize;
  uint8_t *p;
  uint32_t aux;
  Int16 r = 0;

  debug(DEBUG_TRACE, "EmuPalmOS", "CallDmCompare(0x%08X, 0x%08X, 0x%08X, %d, 0x%08X, 0x%08X, 0x%08X", addr, rec1, rec2, other, rec1SortInfo, rec2SortInfo, appInfoH);
  argsSize = 5*sizeof(uint32_t) + sizeof(int16_t);

  if ((p = pumpkin_heap_alloc(argsSize, "CallDmCompare")) != NULL) {
    uint8_t *ram = pumpkin_heap_base();
    a = p - ram;
    m68k_write_memory_32(a, rec1);
    m68k_write_memory_32(a +  4, rec2);
    m68k_write_memory_16(a +  8, other);
    m68k_write_memory_32(a + 10, rec1SortInfo);
    m68k_write_memory_32(a + 14, rec2SortInfo);
    m68k_write_memory_32(a + 18, appInfoH);
    aux = call68K_func(0, addr, a, argsSize);
    pumpkin_heap_free(p, "CallDmCompare");
    r = (int16_t)((int32_t)aux);
  }

  return r;
}

/*
typedef struct SysNotifyParamType {
UInt32 notifyType;
UInt32 broadcaster;
void * notifyDetailsP;
void * userDataP;
Boolean handled;
UInt8 reserved2;
} SysNotifyParamType;
*/

Err CallNotifyProc(UInt32 addr, SysNotifyParamType *notify, UInt32 detailsSize) {
  uint32_t a, argsSize, sysNotifyParamTypeSize, notifyOffset;
  uint8_t *p;
  Err err = dmErrInvalidParam;

  argsSize = sizeof(uint32_t);
  sysNotifyParamTypeSize = 4*sizeof(UInt32) + 2*sizeof(UInt8);
  notifyOffset = argsSize;

  if ((p = pumpkin_heap_alloc(argsSize + sysNotifyParamTypeSize + detailsSize, "CallNotify")) != NULL) {
    uint8_t *ram = pumpkin_heap_base();
    a = p - ram;
    m68k_write_memory_32(a, a + notifyOffset);
    encode_notify(a + notifyOffset, notify);
    err = call68K_func(0, addr, a, argsSize);
    pumpkin_heap_free(p, "CallNotify");
  }

  return err;
}

void CallSysKeyboardDialog(UInt32 addr, KeyboardType kbd) {
  uint32_t a, argsSize;
  uint8_t *p;

  debug(DEBUG_TRACE, "EmuPalmOS", "CallSysKeyboardDialog addr 0x%08X kbd %d", addr, kbd);
  argsSize = sizeof(uint16_t);

  if ((p = pumpkin_heap_alloc(argsSize, "CallSysKeyboardDialog")) != NULL) {
    uint8_t *ram = pumpkin_heap_base();
    a = p - ram;
    m68k_write_memory_8(a, kbd);
    call68K_func(0, addr, a, argsSize);
    pumpkin_heap_free(p, "CallSysKeyboardDialog");
  }
}

#ifdef ARMEMU
uint32_t arm_native_call_pce(uint32_t code, uint32_t userData) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  uint32_t emulStateAddr, stackAddr, callAddr, retAddr, sysAddr;
  uint32_t saveReg[16], r, i;
  uint8_t *ram = pumpkin_heap_base();
  MemHandle h;

  // r9 = x
  // [x] = y
  // [y + 2052] = sysAddr + 16

  // LDR r9, [r9]
  // LDR r9, [r9, #2052]
  // [r9 + 2052] = sysAddr + 16
  // r9 = sysAddr + 16
  // LDR r12, [r9, #-8]

  // the ARM syscall master table: four 32-bits addresses,
  // each pointing to a syscall function table
  sysAddr = (uint8_t *)state->systable - ram;

  retAddr = state->istate->armReturnAddr - ram;
  callAddr = state->istate->armCall68KAddr - ram;
  emulStateAddr = state->istate->armEmulState - ram;
  stackAddr = state->istate->armStack - ram;

  // save all ARM registers before emulation begins
  for (i = 0; i < 16; i++) {
    saveReg[i] = state->istate->armp->armGetReg(state->arm, i);
  }

  state->istate->armp->armSetReg(state->arm,  9, sysAddr + 16); // register r9 points to the end of the syscall master table
  state->istate->armp->armSetReg(state->arm, 15, code);    // PC
  state->istate->armp->armSetReg(state->arm, 14, retAddr); // LR

  if (state->istate->recursion == 0) {
    // initializa SP only if arm_native_call_pce() was not called recursively
    state->istate->armp->armSetReg(state->arm, 13, stackAddr + stackSize); // SP
  } else {
    debug(DEBUG_TRACE, "ARM", "recursion level %d detected in arm_native_call!", state->istate->recursion);
  }
  state->istate->recursion++;

  debug(DEBUG_TRACE, "ARM", "arm_native_call(0x%08X, 0x%08X) stack 0x%08X to 0x%08X return 0x%08X begin (%d)",
    code, userData, stackAddr, stackAddr + stackSize, retAddr, state->istate->recursion);

  // unsigned long NativeFuncType(const void *emulStateP, void *userData68KP, Call68KFuncType *call68KFuncP)
  // The first four registers r0-r3 (a1-a4) are used to pass argument values into a subroutine and to return a result value from a function
  state->istate->armp->armSetReg(state->arm, 0, emulStateAddr);
  state->istate->armp->armSetReg(state->arm, 1, userData);
  state->istate->armp->armSetReg(state->arm, 2, callAddr);

  if (state->istate->armp->armCodeRegion) {
    if ((h = MemPtrRecoverHandle(ram + code)) != NULL) {
      state->istate->armp->armCodeRegion(state->arm, code, code + MemHandleSize(h));
    } else {
      debug(DEBUG_TRACE, "ARM", "arm code address 0x%08X is not a locked handle", code);
      state->istate->armp->armCodeRegion(state->arm, 0, 0);
    }
  }

  if (userData) {
    debug(DEBUG_TRACE, "ARM", "userData 0x%08X:", userData);
    debug_bytes(DEBUG_TRACE, "ARM", ram + userData, 64);
  }

  pumpkin_set_pace(1);
  for (; !emupalmos_finished();) {
    if (state->istate->armp->armRun(state->arm, 1000, callAddr, call68K_func, retAddr)) break;
  }
  pumpkin_set_pace(0);

  // retrieve R0 and then restore all ARM registers
  r = state->istate->armp->armGetReg(state->arm, 0);
  for (i = 0; i < 16; i++) {
    state->istate->armp->armSetReg(state->arm, i, saveReg[i]);
  }

  debug(DEBUG_TRACE, "ARM", "arm_native_call(0x%08X, 0x%08X) end (%d)", code, userData, state->istate->recursion);
  state->istate->recursion--;

  return r;
}

uint32_t arm_native_call_sub(uint32_t code, uint32_t data, uint32_t p0, uint32_t p1, uint32_t p2, uint32_t p3) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  uint32_t callAddr, retAddr, sysAddr;
  uint8_t *ram = pumpkin_heap_base();

  sysAddr = (uint8_t *)state->systable - ram;
  retAddr = state->istate->armReturnAddr - ram;
  callAddr = state->istate->armCall68KAddr - ram;

  state->istate->armp->armSetReg(state->arm,  9, sysAddr + 16);
  put4l(sysAddr, ram, sysAddr + 16);
  put4l(sysAddr + 16, ram, sysAddr + 2052);

  state->istate->armp->armSetReg(state->arm, 15, code);    // PC
  state->istate->armp->armSetReg(state->arm, 14, retAddr); // LR
  debug(DEBUG_TRACE, "ARM", "arm_native_call_sub(0x%08X) 0x%08X return 0x%08X begin", code, state->istate->armp->armGetReg(state->arm, 13), retAddr);

  if (data) {
    state->istate->armp->armSetReg(state->arm, 10, data); // globals
  }

  state->istate->armp->armSetReg(state->arm, 0, p0);
  state->istate->armp->armSetReg(state->arm, 1, p1);
  state->istate->armp->armSetReg(state->arm, 2, p2);
  state->istate->armp->armSetReg(state->arm, 3, p3);

  for (; !emupalmos_finished();) {
    if (state->istate->armp->armRun(state->arm, 1000, callAddr, call68K_func, retAddr)) break;
  }

  debug(DEBUG_TRACE, "ARM", "arm_native_call_sub(0x%08X) end", code);
  return state->istate->armp->armGetReg(state->arm, 0);
}
#endif

// XXX used by trap 0xA7FF found in Palmkedex (see PceSysTrap.c)
void fake_cpu_instr_callback(unsigned int pc) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  logtrap_def *def = logtrap_get_def();
  if (def && state->lt) {
    def->rethook(state->lt, pc);
  }
}

static int cpu_instr_callback(unsigned int pc) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  uint16_t trap, selector;
  uint32_t trapsBase;
  char buf[128], *s;

#if defined(LOGTRAP)
  logtrap_def *def = logtrap_get_def();
  if (def && state->lt) {
    def->rethook(state->lt, pc);
    def->hook(state->lt, pc);
  }
#endif

  trapsBase = pumpkin_get_trapsbase();
  if ((pc & 1) == 0 && pc >= trapsBase && pc < (trapsBase + TRAPS_SIZE)) {
    trap = 0xA000 | ((pc - trapsBase) >> 1);
    if ((s = logtrap_trapname(state->lt, trap, &selector, 0)) != NULL) {
      if (logtrap_started(state->lt)) {
        debug(DEBUG_INFO, "logtrap", "simulating a direct call to trap %s (pc 0x%08X)", s, pc);
      }
      uint32_t a7 = m68k_get_reg(NULL, M68K_REG_A7);
      m68k_set_reg(M68K_REG_A7, a7+4);
      palmos_systrap(trap);
      m68k_set_reg(M68K_REG_A7, a7);
      return 0;
    }
    sys_snprintf(buf, sizeof(buf)-1, "trap 0x%04X unknown (pc 0x%08X)", trap, pc);
    emupalmos_panic(buf, EMUPALMOS_INVALID_TRAP);
    return -1;
  }

  return 0;
}

static int cpu_instr_callback2(unsigned int pc) {
#if defined(LOGTRAP)
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  logtrap_def *def;

  def = logtrap_get_def();

  if (def && state->lt && def->hook2) {
    def->hook2(state->lt, pc);
  }
#endif
  return 0;
}

static void enumArmPlugincallback(pumpkin_plugin_t *plugin, void *data) {
  emu_state_t *state = (emu_state_t *)data;
  char buf[8];

  if (state->istate->armp == NULL) {
    pumpkin_id2s(plugin->id, buf);
    debug(DEBUG_TRACE, "ARM", "using external ARM emulator '%s'", buf);
    state->istate->armp = plugin->pluginMain(NULL);
  } else {
    debug(DEBUG_INFO, "ARM", "ignoring external ARM emulator '%s'", buf);
  }
}

static emu_state_t *emupalmos_new(void) {
  emu_state_t *state;
  UInt32 creator, regSize;
  RegFlagsType *regFlagsP;

  if ((state = sys_calloc(1, sizeof(emu_state_t))) != NULL) {
    if ((state->istate = sys_calloc(1, sizeof(emu_internal_state_t))) != NULL) {
      creator = pumpkin_get_app_creator();
      if ((regFlagsP = pumpkin_reg_get(creator, regFlagsID, &regSize)) != NULL) {
        state->istate->flags = regFlagsP->flags;
        MemPtrFree(regFlagsP);
      }

#ifdef ARMEMU
      uint8_t *ram = pumpkin_heap_base();
      uint32_t size = pumpkin_heap_size();
      uint32_t *dalFunctions, *bootFunctions, *uiFunctions;
      uint32_t i;

      pumpkin_enum_plugins(armPluginType, enumArmPlugincallback, state);

      if (state->istate->armp == NULL) {
        debug(DEBUG_INFO, "ARM", "using builtin ARM emulator");
        state->istate->uarm.armInit = uarmInit;
        state->istate->uarm.armFinish = uarmFinish;
        state->istate->uarm.armGetReg = uarmGetReg;
        state->istate->uarm.armSetReg = uarmSetReg;
        state->istate->uarm.armRun = uarmRun;
        state->istate->uarm.armDisasm = uarmDisasm;
        state->istate->armp = &state->istate->uarm;
      }

      state->arm = state->istate->armp->armInit(ram, size);

      // fill the ARM syscall tables for DAL, BOOT and UI functions
      state->systable = pumpkin_heap_alloc(4096, "sysTable");
      dalFunctions  = pumpkin_heap_alloc(0x1000, "dalFunctions");
      bootFunctions = pumpkin_heap_alloc(0x1000, "bootFunctions");
      uiFunctions   = pumpkin_heap_alloc(0x1000, "uiFunctions");
      state->systable[1] = (uint8_t *)dalFunctions  - ram;
      state->systable[2] = (uint8_t *)bootFunctions - ram;
      state->systable[3] = (uint8_t *)uiFunctions   - ram;

      state->istate->armReturnAddr = pumpkin_heap_alloc(0x8, "returnAddr");
      state->istate->armCall68KAddr = pumpkin_heap_alloc(0x8, "call68kAddr");
      state->istate->armEmulState = pumpkin_heap_alloc(0x100, "emulState");
      state->istate->armStack = pumpkin_heap_alloc(stackSize, "stack");
      state->istate->heap_size = pumpkin_heap_size();
      state->istate->trapsBase = pumpkin_get_trapsbase();

      // each syscall is identified by a special address of the form 0x04G0NNNN,
      // where G is the group (1, 2, or 3) and NNNN is the function "number" (multiple of 4).
      // if the PC reaches such address, emupalmos_arm_syscall will be called.
      for (i = 0; i < 0x1000 / 4; i++) {
        dalFunctions[i]  = 0x04000000 | 0x00100000 | (i << 2); // group 1: DAL
        bootFunctions[i] = 0x04000000 | 0x00200000 | (i << 2); // group 2: BOOT
        uiFunctions[i]   = 0x04000000 | 0x00300000 | (i << 2); // group 3: UI
      }
#endif
    } else {
      sys_free(state);
      state = NULL;
    }
  }

  return state;
}

static void emupalmos_destroy(emu_state_t *state) {
  if (state) {
#ifdef ARMEMU
    uint8_t *ram = pumpkin_heap_base();
    state->istate->armp->armFinish(state->arm);
    pumpkin_heap_free(ram + state->systable[1], "dalFunctions");
    pumpkin_heap_free(ram + state->systable[2], "bootFunctions");
    pumpkin_heap_free(ram + state->systable[3], "uiFunctions");
    pumpkin_heap_free(state->systable, "sysTable");

    pumpkin_heap_free(state->istate->armReturnAddr, "returnAddr");
    pumpkin_heap_free(state->istate->armCall68KAddr, "call68kAddr");
    pumpkin_heap_free(state->istate->armEmulState, "emulState");
    pumpkin_heap_free(state->istate->armStack, "stack");
#endif
    if (state->istate) sys_free(state->istate);
    sys_free(state);
  }
}

static void *logtrap_alloc(uint32_t size, void *data) {
  return sys_calloc(1, size);
}

static void *logtrap_realloc(void *p, uint32_t size, void *data) {
  return sys_realloc(p, size);
}

static void logtrap_free(void *p, void *data) {
  sys_free(p);
}

static void logtrap_print(char *s, void *data) {
  debug(DEBUG_INFO, "logtrap", "%s", s);
}

static uint8_t logtrap_read8(uint32_t addr, void *data) {
  return cpu_read_byte(addr);
}

static uint16_t logtrap_read16(uint32_t addr, void *data) {
  return cpu_read_word(addr);
}

static uint32_t logtrap_read32(uint32_t addr, void *data) {
  return cpu_read_long(addr);
}

static uint32_t logtrap_getreg(uint32_t reg, void *data) {
  if (reg == logtrap_SP) {
    reg = M68K_REG_SP;
  } else if (reg >= logtrap_A0 && reg < logtrap_A0 + 8) {
    reg = M68K_REG_A0 + reg - logtrap_A0;
  } else if (reg >= logtrap_D0 && reg < logtrap_D0 + 8) {
    reg = M68K_REG_D0 + reg - logtrap_D0;
  } else {
    return 0;
  }

  return m68k_get_reg(NULL, reg);
}

int emupalmos_init(logtrap_def *def) {
  def->alloc = logtrap_alloc;
  def->realloc = logtrap_realloc;
  def->free = logtrap_free;
  def->print = logtrap_print;
  def->read8 = logtrap_read8;
  def->read16 = logtrap_read16;
  def->read32 = logtrap_read32;
  def->getreg = logtrap_getreg;
  logtrap_global_init(def);

  m68k_init_once();

  return 0;
}

static void palmos_systrap_init(emu_state_t *state) {
  uint8_t *native, *addr;
  uint32_t szfunc, nativeSize;

  nativeSize = sizeof(SysFormPointerArrayToStrings_code) + /*sizeof(FrmDrawForm_code) +*/
               sizeof(SysBinarySearch_code) + sizeof(SysLibLoad_code) + sizeof(SysLibInstall_code);
  state->istate->hNative = MemHandleNew(nativeSize);
  native = MemHandleLock(state->istate->hNative);
  addr = native;

  szfunc = sizeof(SysFormPointerArrayToStrings_code);
  MemMove(addr, SysFormPointerArrayToStrings_code, szfunc);
  state->SysFormPointerArrayToStrings_addr = emupalmos_trap_out(addr);
  addr += szfunc;

  //szfunc = sizeof(FrmDrawForm_code);
  //MemMove(addr, FrmDrawForm_code, szfunc);
  //state->FrmDrawForm_addr = emupalmos_trap_out(addr);
  //addr += szfunc;

  szfunc = sizeof(SysBinarySearch_code);
  MemMove(addr, SysBinarySearch_code, szfunc);
  state->SysBinarySearch_addr = emupalmos_trap_out(addr);
  addr += szfunc;

  szfunc = sizeof(SysLibLoad_code);
  MemMove(addr, SysLibLoad_code, szfunc);
  state->SysLibLoad_addr = emupalmos_trap_out(addr);
  addr += szfunc;

  szfunc = sizeof(SysLibInstall_code);
  MemMove(addr, SysLibInstall_code, szfunc);
  state->SysLibInstall_addr = emupalmos_trap_out(addr);
  addr += szfunc;
}

static void palmos_systrap_finish(emu_state_t *state) {
  if (state && state->istate->hNative) {
    MemHandleUnlock(state->istate->hNative);
    MemHandleFree(state->istate->hNative);
  }
}

emu_state_t *emupalmos_install(void) {
  emu_state_t *oldState, *state;

  state = emupalmos_new();
  oldState = pumpkin_get_local_storage(emu_key);
  pumpkin_set_local_storage(emu_key, state);

  return oldState;
}

void emupalmos_deinstall(emu_state_t *oldState) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  pumpkin_set_local_storage(emu_key, oldState);
  palmos_systrap_finish(state);
  emupalmos_destroy(state);
}

void emupalmos_memory_hooks(
  uint8_t (*read_byte)(uint32_t address),
  uint16_t (*read_word)(uint32_t address),
  uint32_t (*read_long)(uint32_t address),
  void (*write_byte)(uint32_t address, uint8_t value),
  void (*write_word)(uint32_t address, uint16_t value),
  void (*write_long)(uint32_t address, uint32_t value)) {

  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  state->read_byte = read_byte;
  state->read_word = read_word;
  state->read_long = read_long;
  state->write_byte = write_byte;
  state->write_word = write_word;
  state->write_long = write_long;
}

static uint8_t *getParamBlock(uint16_t launchCode, void *param, uint8_t *ram) {
  uint8_t *p = NULL;
  char *s;
  uint32_t a, len, paramBlockSize;

  switch (launchCode) {
    case sysAppLaunchCmdGoTo:
      p = pumpkin_heap_alloc(18, "paramBlock");
      a = p - ram;
      encode_launch(launchCode, a, (launch_union_t *)param);
      break;
    case sysAppLaunchCmdGoToURL:
      s = (char *)param;
      if (s && s[0]) {
        len = StrLen(s);
        p = pumpkin_heap_alloc(len + 1, "paramBlock");
        MemMove(p, s, len);
        debug(DEBUG_INFO, "EmuPalmOS", "getParamBlock sysAppLaunchCmdGoToURL [%s]", s);
      }
      break;
    case sysAppLaunchCmdOpenDB:
      p = pumpkin_heap_alloc(6, "paramBlock");
      a = p - ram;
      encode_launch(launchCode, a, (launch_union_t *)param);
      break;
    case sysAppLaunchCmdSystemReset:
      p = pumpkin_heap_alloc(2, "paramBlock");
      a = p - ram;
      encode_launch(launchCode, a, (launch_union_t *)param);
      break;
    case sysAppLaunchCmdNotify:
      paramBlockSize = pumpkin_get_param_size(); // SysNotifyParamType + details
      if (paramBlockSize > 0) {
        p = pumpkin_heap_alloc(paramBlockSize, "paramBlock");
        a = p - ram;
        debug(DEBUG_INFO, "EmuPalmOS", "alloc %u bytes for param block at %p (0x%08X)", paramBlockSize, p, a);
        encode_notify(a, param);
      } else {
        debug(DEBUG_ERROR, "EmuPalmOS", "paramBlockSize is zero, no param block will be allocated");
      }
      break;
    default:
      if (launchCode >= sysAppLaunchCmdCustomBase) {
        p = pumpkin_heap_alloc(sizeof(launch_union_t), "paramBlock");
        MemMove(p, param, sizeof(launch_union_t));
      }
      break;
  }

  return p;
}

static void freeParamBlock(uint16_t launchCode, uint8_t *p) {
  switch (launchCode) {
    case sysAppLaunchCmdNotify:
      debug(DEBUG_INFO, "EmuPalmOS", "free param block at %p", p);
      pumpkin_heap_free(p, "paramBlock");
      break;
  }
}

static void logtrap_install(emu_state_t *state, UInt32 creator) {
  logtrap_def *def;
  logtrap_t *lt;
  UInt32 logtrap_creator;
  char *logtrap;

  if (state) {
    def = logtrap_get_def();
    if (def && (lt = logtrap_init(def)) != NULL) {
      state->lt = lt;

      if ((logtrap = pumpkin_get_string_option("logtrap")) != NULL) {
        pumpkin_s2id(&logtrap_creator, logtrap);
        if (logtrap_creator == creator) {
          debug(DEBUG_INFO, "logtrap", "installing logtrap for creator '%s'", logtrap);
          logtrap_start(lt, state->istate->disasm, NULL);
        }
      }
    }
  }
}

static void logtrap_deinstall(emu_state_t *state) {
  if (state) {
    if (state->lt) {
      logtrap_finish(state->lt);
      state->lt = NULL;
    }
  }
}

static uint32_t decode_datachain(emu_state_t *state, uint8_t *p8, uint32_t i, uint32_t m, uint32_t st, uint8_t *start, uint32_t dataStart) {
  uint32_t j, k, k0, n;
  uint8_t b;

  for (k = 0; !state->istate->panic;) {
    b = p8[i++];
    if (b == 0x00) {
      debug(DEBUG_TRACE, "EmuPalmOS", "data chain %d end %d (0x%04X) i 0x%04X", m, st+k, st+k, i);
      break;
    }
    if ((b & 0x80) == 0x80) {
      n = b & 0x7F;
      debug(DEBUG_TRACE, "EmuPalmOS", "%3d 0x%02X 0x80 block %3d bytes (0x%08X to 0x%08X)",
        i-1, b, n+1, dataStart + st + k, dataStart + st + k + n);
      for (j = 0, k0 = k; j < n+1; j++) {
        start[k++] = p8[i++];
      }
      debug_bytes(DEBUG_TRACE, "EmuPalmOS", &start[k0], n+1);
    } else if ((b & 0xC0) == 0x40) {
      n = b & 0x3F;
      debug(DEBUG_TRACE, "EmuPalmOS", "%3d 0x%02X 0x40 block %3d bytes (0x%08X to 0x%08X = 0x00)",
        i-1, b, n+1, dataStart + st + k, dataStart + st + k + n);
      for (j = 0; j < n+1; j++) {
        start[k++] = 0x00;
      }
    } else if ((b & 0xE0) == 0x20) {
      n = b & 0x1F;
      b = p8[i++];
      debug(DEBUG_TRACE, "EmuPalmOS", "%3d 0x%02X 0x20 block %3d bytes (0x%08X to 0x%08X = 0x%02X)",
        i-1, b, n+2, dataStart + st + k, dataStart + st + k + n+1, b);
      for (j = 0; j < n+2; j++) {
        start[k++] = b;
      }
    } else if ((b & 0xF0) == 0x10) {
      n = b & 0x0F;
      debug(DEBUG_TRACE, "EmuPalmOS", "%3d 0x%02X 0x10 block %3d bytes (0x%08X to 0x%08X = 0xFF)",
        i-1, b, n+1, dataStart + st + k, dataStart + st + k + n);
      for (j = 0; j < n+1; j++) {
        start[k++] = 0xFF;
      }
    } else if (b == 0x01) {
      debug(DEBUG_TRACE, "EmuPalmOS", "0x01 block");
      start[k++] = 0x00;
      start[k++] = 0x00;
      start[k++] = 0x00;
      start[k++] = 0x00;
      start[k++] = 0xFF;
      start[k++] = 0xFF;
      start[k++] = p8[i++];
      start[k++] = p8[i++];
    } else if (b == 0x02) {
      debug(DEBUG_TRACE, "EmuPalmOS", "0x01 block");
      start[k++] = 0x00;
      start[k++] = 0x00;
      start[k++] = 0x00;
      start[k++] = 0x00;
      start[k++] = 0xFF;
      start[k++] = p8[i++];
      start[k++] = p8[i++];
      start[k++] = p8[i++];
    } else if (b == 0x03) {
      debug(DEBUG_TRACE, "EmuPalmOS", "0x01 block");
      start[k++] = 0xA9;
      start[k++] = 0xF0;
      start[k++] = 0x00;
      start[k++] = 0x00;
      start[k++] = p8[i++];
      start[k++] = p8[i++];
      start[k++] = 0x00;
      start[k++] = p8[i++];
    } else if (b == 0x04) {
      debug(DEBUG_TRACE, "EmuPalmOS", "0x01 block");
      start[k++] = 0xA9;
      start[k++] = 0xF0;
      start[k++] = 0x00;
      start[k++] = p8[i++];
      start[k++] = p8[i++];
      start[k++] = p8[i++];
      start[k++] = 0x00;
      start[k++] = p8[i++];
    }
  }

  return i;
}

static uint32_t decode_xrefs(emu_state_t *state, uint8_t *ram, uint32_t i, uint8_t *data0, uint32_t dataStart, uint32_t dataSize, uint32_t codeStart) {
  uint32_t m, count, xr;
  uint32_t segment, relocbase;
  int32_t offset, value;
  uint8_t b;
  int8_t d;

  for (m = 0; m < 3 && !state->istate->panic; m++) {
    i += get4b(&count, data0, i);
    debug(DEBUG_INFO, "EmuPalmOS", "decoding %d xrefs for chain %d at 0x%04X", count, m, i);
    if (m == 0) {
      // chain 0 base is at the end of data segment
      relocbase = dataStart + dataSize;
    } else {
      // chain 1 base is at the beginning of code segment
      relocbase = codeStart;
    }
    segment = dataStart + dataSize;
    offset = 0;

    for (xr = 0; xr < count && !state->istate->panic; xr++) {
      b = data0[i++];
      if (b & 0x80) {
        // relative 8 bits signed delta
        d = b;
        d <<= 1;
        offset += d;
        get4b((uint32_t *)&value, ram, segment + offset);
        debug(DEBUG_TRACE, "EmuPalmOS", " 8-bits data xref %2d at 0x%04X: %5d 0x%08X 0x%08X", xr, i-1, d, segment + offset, value);
      } else {
        if (b & 0x40) {
          // relative 15 bits unsigned delta
          int16_t w = b;
          w <<= 8;
          w |= data0[i++];
          w <<= 2;
          w >>= 1;
          offset += w;
          get4b((uint32_t *)&value, ram, segment + offset);
          debug(DEBUG_TRACE, "EmuPalmOS", "16-bits data xref %2d at 0x%04X: %5d 0x%08X 0x%08X", xr, i-2, w, segment + offset, value);
        } else {
          // absolute 31 bits offset
          int32_t l = b;
          l <<= 8;
          l |= data0[i++];
          l <<= 8;
          l |= data0[i++];
          l <<= 8;
          l |= data0[i++];
          l <<= 2;
          l >>= 1;
          offset = l;
          get4b((uint32_t *)&value, ram, segment + offset);
          debug(DEBUG_TRACE, "EmuPalmOS", "31-bits data xref %2d at 0x%04X: %5d 0x%08X 0x%08X", xr, i-4, l, segment + offset, value);
        }
      }
      if (m < 2) put4b(value + relocbase, ram, segment + offset);
    }
  }

  return i;
}

uint32_t emupalmos_main(uint16_t launchCode, void *param, uint16_t flags) {
  MemHandle hAmdc0, hAmdd0, hAmdi0, hCode0, hCode1, hCodeN, hData0, hData, hStack, hSysAppInfo;
  uint8_t *amdc0, *amdd0, *amdi0, *code0, *code1, *data0, *data, *stack, *sysAppInfo, *paramBlock;
  uint32_t pc, a5, a7, st;
  uint32_t sysAppInfoStart, stackStart, codeStart, codeSize, dataStart, data0Size, dataSize;
  uint32_t  aboveSize, jumpTableSize, jumpTableOffset;
  uint8_t *p8, *start;
  uint32_t i, m, count, creator;
  uint32_t paramBlockStart;
  int32_t code1_xrefs, data0_xrefs, offset;
  uint8_t *ram = pumpkin_heap_base();
  m68ki_cpu_core main_cpu;
  emu_state_t *oldState, *state;
  uint32_t r = 0;

  debug(DEBUG_INFO, "EmuPalmOS", "emupalmos_main launch code %d, param block %p, flags 0x%04X", launchCode, param, flags);

#ifdef ARMEMU
  // amdc 0 segment
  hAmdc0 = DmGet1Resource('amdc', 0);
  amdc0 = hAmdc0 ? MemHandleLock(hAmdc0) : NULL;

  if (amdc0) {
    codeStart = amdc0 - ram;
    state = emupalmos_new();
    oldState = pumpkin_get_local_storage(emu_key);
    pumpkin_set_local_storage(emu_key, state);
    state->istate->armp->armDisasm(state->arm, debug_getsyslevel("ADISASM") == DEBUG_TRACE);

    paramBlock = getParamBlock(launchCode, param, ram);
    paramBlockStart = paramBlock ? paramBlock - ram : 0;

    hSysAppInfo = MemHandleNew(sizeof(SysAppInfoType));
    sysAppInfo = MemHandleLock(hSysAppInfo);
    MemSet(sysAppInfo, MemHandleSize(hSysAppInfo), 0);
    sysAppInfoStart = sysAppInfo - ram;
    put2l(launchCode, sysAppInfo, 0);
    put4l(paramBlockStart, sysAppInfo, 2); // cmdPBP
    put2l(flags | sysAppLaunchFlagNewGlobals | sysAppLaunchFlagDataRelocated, sysAppInfo, 6); // launch flags
    put4l((uint8_t *)hAmdc0 - ram, sysAppInfo, 12); // codeH

    state->sysAppInfoStart = sysAppInfoStart;
    palmos_systrap_init(state);

    // amdi 0 segment
    hAmdi0 = DmGet1Resource('amdi', 0);
    amdi0 = hAmdi0 ? MemHandleLock(hAmdi0) : NULL;

    if (amdi0) {
      debug(DEBUG_TRACE, "EmuPalmOS", "amdi0 begin");
      debug_bytes(DEBUG_TRACE, "EmuPalmOS", amdi0, MemHandleSize(amdi0));
      debug(DEBUG_TRACE, "EmuPalmOS", "amdi0 end");
      get4b(&aboveSize, amdi0, 0);
      get4b(&dataSize, amdi0, 4);
      get4b(&jumpTableSize, amdi0, 8);
      get4b(&jumpTableOffset, amdi0, 12);
      hData = MemHandleNew(dataSize + aboveSize);
      debug(DEBUG_INFO, "EmuPalmOS", "dataSize %d aboveSize %d jumpTable %d %d", dataSize, aboveSize, jumpTableSize, jumpTableOffset);
      data = MemHandleLock(hData);
      MemSet(data, dataSize + aboveSize, 0);
      dataStart = data - ram;
      MemHandleUnlock(hAmdi0);
      DmReleaseResource(hAmdi0);
    } else {
      aboveSize = 0;
      dataSize = 0;
      dataStart = 0;
      hData = 0;
      data = NULL;
    }

    // amdd 0 segment
    hAmdd0 = DmGet1Resource('amdd', 0);
    amdd0 = hAmdd0 ? MemHandleLock(hAmdd0) : NULL;

    if (amdd0) {
      data0Size = MemHandleSize(hAmdd0);
      debug(DEBUG_TRACE, "EmuPalmOS", "amdd0 begin");
      debug_bytes(DEBUG_TRACE, "EmuPalmOS", amdd0, data0Size);
      debug(DEBUG_TRACE, "EmuPalmOS", "amdd0 end");

      i = get4b((uint32_t *)&code1_xrefs, amdd0, 0);
      for (m = 0; m < 3 && !state->istate->panic; m++) {
        i += get4b((uint32_t *)&offset, amdd0, i);
        st = dataSize + offset;
        debug(DEBUG_INFO, "EmuPalmOS", "decoding data chain %d", m);
        debug(DEBUG_INFO, "EmuPalmOS", "data global offset %d (0x%04X)", offset, offset);
        debug(DEBUG_INFO, "EmuPalmOS", "data start %d (0x%04X)", st, st);
        start = &data[st];
        p8 = amdd0;
        i = decode_datachain(state, p8, i, m, st, start, dataStart);
      }

      debug(DEBUG_TRACE, "EmuPalmOS", "data begin");
      debug_bytes(DEBUG_TRACE, "EmuPalmOS", data, dataSize);
      debug(DEBUG_TRACE, "EmuPalmOS", "data end");

      data0_xrefs = i;
      if (data0_xrefs < data0Size - 12) {
        debug(DEBUG_INFO, "EmuPalmOS", "data xrefs at 0x%04X", data0_xrefs);
        i = decode_xrefs(state, ram, i, amdd0, dataStart, dataSize, codeStart);
      } else {
        debug(DEBUG_INFO, "EmuPalmOS", "no data xrefs");
      }

      code1_xrefs = i;
      if (code1_xrefs < data0Size - 12) {
        debug(DEBUG_INFO, "EmuPalmOS", "code xrefs at 0x%04X", code1_xrefs);

        for (m = 0; m < 3 && !state->istate->panic; m++) {
          i += get4b(&count, amdd0, i);
          debug(DEBUG_INFO, "EmuPalmOS", "decoding %d xrefs for chain %d at 0x%04X", count, m, i);
          if (count) {
            //emupalmos_panic("Unsupported code xrefs.", EMUPALMOS_INVALID_XREF);
            break;
          }
        }
      } else {
        debug(DEBUG_INFO, "EmuPalmOS", "no code xrefs");
      }

      debug(DEBUG_TRACE, "EmuPalmOS", "data begin (fixed)");
      debug_bytes(DEBUG_TRACE, "EmuPalmOS", data, dataSize);
      debug(DEBUG_TRACE, "EmuPalmOS", "data end");
      MemHandleUnlock(hAmdd0);
      DmReleaseResource(hAmdd0);
    }

    creator = pumpkin_get_app_creator();
    emupalmos_finish(0);

    uint32_t stackAddr = state->istate->armStack - ram;
    state->istate->armp->armSetReg(state->arm, 13, stackAddr + stackSize); // SP

    arm_native_call_sub(codeStart, dataStart + dataSize, 0, 0, 0, 0);

    MemHandleUnlock(hSysAppInfo);
    MemHandleFree(hSysAppInfo);

    pumpkin_set_local_storage(emu_key, oldState);
    palmos_systrap_finish(state);
    emupalmos_destroy(state);

    MemHandleUnlock(hAmdc0);
    DmReleaseResource(hAmdc0);

    return r;
  }
#endif

  // code 0 segment
  hCode0 = DmGet1Resource('code', 0);
  code0 = hCode0 ? MemHandleLock(hCode0) : NULL;

  // code 1 segment
  hCode1 = DmGet1Resource('code', 1);
  code1 = hCode1 ? MemHandleLock(hCode1) : NULL;

  // data 0 segment
  hData0 = DmGet1Resource('data', 0);
  data0 = hData0 ? MemHandleLock(hData0) : NULL;

  if (code1) {
      state = emupalmos_new();
      oldState = pumpkin_get_local_storage(emu_key);
      pumpkin_set_local_storage(emu_key, state);
      state->istate->disasm = debug_getsyslevel("DISASM") == DEBUG_TRACE;
      state->istate->armp->armDisasm(state->arm, debug_getsyslevel("ADISASM") == DEBUG_TRACE);

      codeStart = code1 - ram;
      codeSize = MemHandleSize(hCode1);

      paramBlock = getParamBlock(launchCode, param, ram);
      paramBlockStart = paramBlock ? paramBlock - ram : 0;

      /*
      Fields of SysAppInfoType.
      Currently only cmd, cmdPBP, launchFlags and codeH are filled in.

      0x00 Int16       cmd;              // command code for app
      0x02 MemPtr      cmdPBP;           // cmd ParamBlock
      0x06 UInt16      launchFlags;      // launch flags

      0x08 UInt32      taskID;           // AMX task ID of task that app runs in
      0x0C MemHandle   codeH;            // handle of the main code segment
      0x10 DmOpenRef   dbP;              // Application database access pointer of App
      0x14 UInt8       *stackP;          // stack chunk for the App
      0x18 UInt8       *globalsChunkP;   // globals chunk for the App

      0x1C UInt16      memOwnerID;       // owner ID for Memory Manager chunks
      0x1E MemPtr      dmAccessP;        // pointer to linked list of opened DB's
      0x22 Err         dmLastErr;        // Last error from Data Manager
      0x24 MemPtr      errExceptionP;    // ErrTry,Catch exception list

      PalmOS v3.0 fields begin here
      0x28 UInt8       *a5Ptr;           // A5 pointer for this app
      0x2C UInt8       *stackEndP;       // stack chunk end for the App (last byte)
      0x30 UInt8       *globalEndP;      // global chunk end for the App (last byte)
      0x34 struct SysAppInfoType *rootP; // Points to the SysAppInfoType first allocated for this thread.
      0x38 MemPtr      extraP;           // unused pointer for the App.
      */

      hSysAppInfo = MemHandleNew(sizeof(SysAppInfoType));
      sysAppInfo = MemHandleLock(hSysAppInfo);
      MemSet(sysAppInfo, MemHandleSize(hSysAppInfo), 0);
      sysAppInfoStart = sysAppInfo - ram;
      m68k_write_memory_16(sysAppInfoStart, launchCode);
      m68k_write_memory_32(sysAppInfoStart +  2, paramBlockStart); // cmdPBP
      m68k_write_memory_16(sysAppInfoStart +  6, flags | sysAppLaunchFlagNewGlobals | sysAppLaunchFlagDataRelocated); // launch flags
      m68k_write_memory_32(sysAppInfoStart + 12, (uint8_t *)hCode1 - ram); // codeH
      debug(DEBUG_TRACE, "EmuPalmOS", "sysAppInfoStart 0x%08X", sysAppInfoStart);
      debug(DEBUG_TRACE, "EmuPalmOS", "cmdPBP %p 0x%08X", paramBlock, paramBlockStart);

      if (code0) {
        debug(DEBUG_TRACE, "EmuPalmOS", "code0 begin");
        debug_bytes(DEBUG_TRACE, "EmuPalmOS", code0, MemHandleSize(hCode0));
        debug(DEBUG_TRACE, "EmuPalmOS", "code0 end");
        get4b(&aboveSize, code0, 0);
        get4b(&dataSize, code0, 4);
        get4b(&jumpTableSize, code0, 8);
        get4b(&jumpTableOffset, code0, 12);
        hData = MemHandleNew(dataSize + aboveSize);
        debug(DEBUG_INFO, "EmuPalmOS", "dataSize %d aboveSize %d jumpTable %d %d", dataSize, aboveSize, jumpTableSize, jumpTableOffset);
        data = MemHandleLock(hData);
        MemSet(data, dataSize + aboveSize, 0);
        dataStart = data - ram;
/*
        XXX is this necessary ?
        if (aboveSize > 0) {
          put4b(sysAppInfoStart, data, dataSize);
        }
*/
      } else {
        aboveSize = 0;
        dataSize = 0;
        dataStart = 0;
        hData = 0;
        data = NULL;
      }

      data0_xrefs = 0;
      code1_xrefs = 0;

      if (data0) {
        data0Size = MemHandleSize(hData0);
        debug(DEBUG_TRACE, "EmuPalmOS", "data0 begin");
        debug_bytes(DEBUG_TRACE, "EmuPalmOS", data0, data0Size);
        debug(DEBUG_TRACE, "EmuPalmOS", "data0 end");

        i = get4b((uint32_t *)&code1_xrefs, data0, 0);

        for (m = 0; m < 3 && !state->istate->panic; m++) {
          i += get4b((uint32_t *)&offset, data0, i);
          st = dataSize + offset;
          debug(DEBUG_INFO, "EmuPalmOS", "decoding data chain %d", m);
          debug(DEBUG_INFO, "EmuPalmOS", "data A5 offset %d (0x%04X)", offset, offset);
          debug(DEBUG_INFO, "EmuPalmOS", "data start %d (0x%04X)", st, st);
          start = &data[st];
          p8 = data0;

          i = decode_datachain(state, p8, i, m, st, start, dataStart);
        }

        debug(DEBUG_TRACE, "EmuPalmOS", "data begin");
        debug_bytes(DEBUG_TRACE, "EmuPalmOS", data, dataSize);
        debug(DEBUG_TRACE, "EmuPalmOS", "data end");

        data0_xrefs = i;
        if (data0_xrefs < data0Size - 12) {
          debug(DEBUG_INFO, "EmuPalmOS", "data xrefs at 0x%04X", data0_xrefs);
          i = decode_xrefs(state, ram, i, data0, dataStart, dataSize, codeStart);
        } else {
          debug(DEBUG_INFO, "EmuPalmOS", "no data xrefs");
        }

        code1_xrefs = i;
        if (code1_xrefs < data0Size - 12) {
          debug(DEBUG_INFO, "EmuPalmOS", "code xrefs at 0x%04X", code1_xrefs);

          for (m = 0; m < 3 && !state->istate->panic; m++) {
            i += get4b(&count, data0, i);
            debug(DEBUG_INFO, "EmuPalmOS", "decoding %d xrefs for chain %d at 0x%04X", count, m, i);
            if (count) {
              //emupalmos_panic("Unsupported code xrefs.", EMUPALMOS_INVALID_XREF);
              break;
            }
          }
        } else {
          debug(DEBUG_INFO, "EmuPalmOS", "no code xrefs");
        }

        debug(DEBUG_TRACE, "EmuPalmOS", "data begin (fixed)");
        debug_bytes(DEBUG_TRACE, "EmuPalmOS", data, dataSize);
        debug(DEBUG_TRACE, "EmuPalmOS", "data end");
      }

      hStack = MemHandleNew(stackSize);
      stack = MemHandleLock(hStack);
      MemSet(stack, stackSize, 0);
      stackStart = stack - ram;

      pc = codeStart;
      a5 = dataStart + dataSize; // On PalmOS, register a5 points to the end of the global data
      a7 = stackStart + stackSize - 16;
      state->stackStart = stackStart;
      state->sysAppInfoStart = sysAppInfoStart;

      MemSet(&main_cpu, sizeof(m68ki_cpu_core), 0);
      main_cpu.palmos = 1;
      m68k_set_context(&main_cpu);
      m68k_init();
      m68k_set_cpu_type(state->istate->heap_size == 0x00800000 ? M68K_CPU_TYPE_68000 : M68K_CPU_TYPE_68020);
      m68k_pulse_reset();
      m68k_set_reg(M68K_REG_PC, pc);
      m68k_set_reg(M68K_REG_SP, a7);
      m68k_set_reg(M68K_REG_A5, a5);
      m68k_set_instr_hook_callback(cpu_instr_callback);
      m68k_set_instr_hook2_callback(cpu_instr_callback2);

      palmos_systrap_init(state);

      debug(DEBUG_INFO, "EmuPalmOS", "code  segment from 0x%08X to 0x%08X size 0x%04X", codeStart,  codeStart  + codeSize  - 1, codeSize);
      debug(DEBUG_INFO, "EmuPalmOS", "stack segment from 0x%08X to 0x%08X size 0x%04X", stackStart, stackStart + stackSize - 1, stackSize);
      if (dataSize+aboveSize) debug(DEBUG_INFO, "EmuPalmOS", "data  segment from 0x%08X to 0x%08X size 0x%04X", dataStart,  dataStart  + dataSize + aboveSize - 1, dataSize+ aboveSize);

      if (!state->istate->panic) {
        creator = pumpkin_get_app_creator();
        logtrap_install(state, creator);
        emupalmos_finish(0);
        for (; !emupalmos_finished() && !thread_must_end() && !pumpkin_killed();) {
          if (pumpkin_audio_check(-1)) {
            EvtPumpEvents(0);
          }
          if (m68k_execute(&state->m68k_state, 10000) == -1) break;
          pumpkin_yield();
          if (state->istate->regionStarted) {
            int64_t d = sys_get_clock() - state->istate->lastRegionUpdate;
            if (d > 5000) {
              debug(DEBUG_INFO, "EmuPalmOS", "forcing dirtyRegionEnd after %d us", (int32_t)d);
              pumpkin_screen_dirty(WinGetDisplayWindow(), state->istate->firstX, state->istate->firstY, state->istate->lastX, state->istate->lastY);
              pumpkin_dirty_region_mode(dirtyRegionEnd);
              state->istate->regionStarted = false;
            }
          }
        }
        logtrap_deinstall(state);
      }

      if (state->istate->panic) {
        SysFatalAlert(state->istate->panic);
        sys_free(state->istate->panic);
        pumpkin_app_crashed();
        r = 1;
      }

      if (paramBlock) {
        freeParamBlock(launchCode, paramBlock);
      }

      pumpkin_set_local_storage(emu_key, oldState);
      palmos_systrap_finish(state);
      emupalmos_destroy(state);

      state = pumpkin_get_local_storage(emu2_key);
      if (state) {
        palmos_systrap_finish(state);
        emupalmos_destroy(state);
        pumpkin_set_local_storage(emu_key, NULL);
      }

      if (hData) MemHandleUnlock(hData);
      if (hData) MemHandleFree(hData);
      MemHandleUnlock(hStack);
      MemHandleFree(hStack);
      MemHandleUnlock(hSysAppInfo);
      MemHandleFree(hSysAppInfo);
  }

  if (hData0) MemHandleUnlock(hData0);
  if (hData0) DmReleaseResource(hData0);
  if (hCode0) MemHandleUnlock(hCode0);
  if (hCode0) DmReleaseResource(hCode0);
  if (hCode1) MemHandleUnlock(hCode1);
  if (hCode1) DmReleaseResource(hCode1);

  // prc-tools crt calls DmGet1Resource twice for each code resource >= 2,
  // but calls DmReleaseResource just once. So we have to account for the missing DmReleaseResource here.
  for (i = 2;; i++) {
    if ((hCodeN = DmGet1Resource('code', i)) == NULL) break;
    DmReleaseResource(hCodeN);
    DmReleaseResource(hCodeN);
  }

  return r;
}

void emupalmos_disasm(int m68k, int arm) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  logtrap_disasm(state->lt, m68k);
  state->istate->disasm = m68k;
  state->istate->armp->armDisasm(state->arm, arm);
}

#define DBREAD_SIZE 65488

// Boolean deleteProc(const char *nameP, UInt16 version, LocalID dbID, void *userDataP)
Err ExgDBReadARM(uint32_t readProc, uint32_t deleteProc, uint32_t userData, LocalID *dbID, Boolean *needReset, Boolean keepDates) {
  uint8_t *ram = pumpkin_heap_base();
  uint32_t bufferSize, data, size, *sizeP;
  uint8_t *buf, *dataP;
  char pathName[32];
  FileRef fileRef;
  UInt16 cardNo;
  UInt32 totalSize, numBytesWritten;
  Err err = sysErrParamErr;

  debug(DEBUG_TRACE, "ARM", "ExgDBReadARM(readProc=0x%08X, deleteProc=0x%08X, userData=0x%08X, keepDates=%d)", readProc, deleteProc, userData, keepDates);
  if (userData) {
    debug_bytes(DEBUG_TRACE, "ARM", ram + userData, 32);
  }

  // XXX keepDates ignored
  *needReset = false; // XXX always set to false

  if (readProc && dbID) {
    bufferSize = sizeof(uint32_t) + DBREAD_SIZE;
    if ((buf = pumpkin_heap_alloc(bufferSize, "ExgDBReadARM")) != NULL) {
      StrNPrintF(pathName, sizeof(pathName)-1, "/tmpdb.prc");
      if ((err = VFSFileOpen(1, pathName, vfsModeCreate | vfsModeWrite, &fileRef)) == errNone) {
        size = buf - (uint8_t *)pumpkin_heap_base();
        sizeP = (uint32_t *)buf;
        *sizeP = DBREAD_SIZE;
        data = size + sizeof(uint32_t);
        dataP = buf + sizeof(uint32_t);
        totalSize = 0;
        for (;;) {
          // Err readProc(void *dataP, UInt32 *sizeP, void *userDataP)
          err = arm_native_call_sub(readProc, 0, data, size, userData, 0);
          debug(DEBUG_TRACE, "ARM", "ExgDBReadARM readProc err=%d size=%u", err, *sizeP);
          if (err != errNone) break;
          if (*sizeP > 0) {
            if ((err = VFSFileWrite(fileRef, *sizeP, dataP, &numBytesWritten)) != errNone) break;
            totalSize += *sizeP;
          }
          if (*sizeP < DBREAD_SIZE) break;
        }
        VFSFileClose(fileRef);
        if (err == errNone) {
          if (totalSize > 0) {
            err = VFSImportDatabaseFromFile(1, pathName, &cardNo, dbID);
          } else {
            err = errNone;
          }
        }
        VFSFileDelete(1, pathName);
      }
      pumpkin_heap_free(buf, "ExgDBReadARM");
    }
  }

  return err;
}

uint8_t *emupalmos_ram(void) {
  return pumpkin_heap_base();
}

emu_state_t *m68k_get_emu_state(void) {
  return pumpkin_get_local_storage(emu_key);
}

m68k_state_t *m68k_get_state(void) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  return &state->m68k_state;
}

char *m68k_trapname(uint16_t trap, uint16_t *selector, int follow) {
  emu_state_t *state = pumpkin_get_local_storage(emu_key);
  return logtrap_trapname(state->lt, trap, selector, follow);
}
