#include <PalmOS.h>

#include <unicorn/unicorn.h>

#include "sys.h"
#include "pumpkin.h"
#include "RegistryMgr.h"
#include "logtrap.h"
#include "armemu.h"
#include "armp.h"
#include "emupalmosinc.h"
#include "disasm.h"
#include "debug.h"

#define unicornArmPluginId 'ucAr'

#define ARM_SYSCALL_BASE 0x04100000
#define ARM_SYSCALL_SIZE 0x00210000

static arm_plugin_t ucarm;

struct arm_emu_t {
  uc_engine *uc;
  uc_hook trace1;
  uc_hook trace2;
  uc_hook trace3;
  uc_hook trace4;
  uc_hook trace5;
  uc_hook trace6;
  uc_hook trace7;
  uint32_t call68KAddr;
  call68KFunc_f f;
  uint8_t *buf;
  uint32_t size;
  uint32_t startAddr, endAddr, returnAddr;
  int invalidIns;
  int disasm;
  uint32_t reg[16];
  uint32_t monitored;
  uint32_t killCheck;
  uint32_t runCount;

  int armScreenWrite;
  uint32_t displayStartAddr, displayEndAddr;
  uint32_t displayWidth, displayHeight, displayDepth, displayPitch, pixelSize;
  uint32_t x0, y0, x1, y1, lastY;
  uint32_t count;
  int displayWrite;
};

static uint32_t ucarmGetReg(arm_emu_t *arm, uint32_t reg) {
  uc_err err;
  uint32_t r = 0;

  if (reg < 13) {
    reg = UC_ARM_REG_R0 + reg;
  } else switch (reg) {
    case 13: reg = UC_ARM_REG_R13; break;
    case 14: reg = UC_ARM_REG_R14; break;
    case 15: reg = UC_ARM_REG_R15; break;
    default:
      debug(DEBUG_ERROR, "ARM", "ucarmGetReg invalid register %u", reg);
      break;
  }
  if ((err = uc_reg_read(arm->uc, reg, &r)) != UC_ERR_OK) {
    debug(DEBUG_ERROR, "ARM", "uc_reg_read error: %s", uc_strerror(err));
  }

  return r;
}

static void ucarmSetReg(arm_emu_t *arm, uint32_t reg, uint32_t value) {
  uc_err err;
  uint32_t r = value;

  if (reg < 13) {
    reg = UC_ARM_REG_R0 + reg;
  } else switch (reg) {
    case 13: reg = UC_ARM_REG_R13; break;
    case 14: reg = UC_ARM_REG_R14; break;
    case 15: reg = UC_ARM_REG_R15; break;
    default:
      debug(DEBUG_ERROR, "ARM", "ucarmSetReg invalid register %u", reg);
      break;
  }

  if ((err = uc_reg_write(arm->uc, reg, &r)) != UC_ERR_OK) {
    debug(DEBUG_ERROR, "ARM", "uc_reg_write error: %s", uc_strerror(err));
  }
}

static void ucarmPanic(uc_engine *uc, char *msg) {
  debug(DEBUG_ERROR, "ARM", "%s", msg);
  uc_emu_stop(uc);
  emupalmos_panic(msg, EMUPALMOS_INVALID_INSTRUCTION);
}

static void ucarmHookCode(uc_engine *uc, uint64_t address, uint32_t size, void *user_data) {
  arm_emu_t *arm = (arm_emu_t *)user_data;
  uint32_t addr = (uint32_t)address;
  uint32_t r, r0, r1, r2, r3, sp, lr, i, j;
  size_t mode;
  char buf[256], *s;

  arm->runCount++;
  if (arm->runCount >= 1024) {
    arm->runCount = 0;
    pumpkin_yield();
  }

  if (addr == arm->call68KAddr) {
    r0 = ucarmGetReg(arm, 0);
    r1 = ucarmGetReg(arm, 1);
    r2 = ucarmGetReg(arm, 2);
    r3 = ucarmGetReg(arm, 3);
    debug(DEBUG_TRACE, "ARM", "ucarmHookCode call68KAddr 0x%08X r0=0x%08X r1=0x%08X r2=0x%08X r3=0x%08X ...", addr, r0, r1, r2, r3);
    r = arm->f(r0, r1, r2, r3);
    debug(DEBUG_TRACE, "ARM", "ucarmHookCode call68KAddr r0=0x%08X", r);
    ucarmSetReg(arm, 0, r);

    // PC <-- LR
    lr = ucarmGetReg(arm, 14);
    debug(DEBUG_TRACE, "ARM", "ucarmHookCode return to 0x%08X", lr);
    ucarmSetReg(arm, 15, lr);

    if (emupalmos_finished() || ((arm->killCheck & 0x10) && pumpkin_killed())) {
      uc_emu_stop(uc);
      ucarmSetReg(arm, 15, arm->returnAddr);
    }
    arm->killCheck++;
    return;
  }

  if (addr >= 0x04000000) {
    if (arm->armScreenWrite) {
      pumpkin_dirty_region_mode(dirtyRegionReset);
    }

    // native ARM syscall emulation: the address identifies which syscall is being called,
    // no matter which instruction is contained in that address.
    uint32_t group, function;
    group = (addr & 0x00F00000) >> 20;
    function = addr & 0xFFFF;
    r0 = ucarmGetReg(arm, 0);
    r1 = ucarmGetReg(arm, 1);
    r2 = ucarmGetReg(arm, 2);
    r3 = ucarmGetReg(arm, 3);
    sp = ucarmGetReg(arm, 13);
    lr = ucarmGetReg(arm, 14);
    ucarmSetReg(arm, 0, emupalmos_arm_syscall(group, function, r0, r1, r2, r3, sp));
    ucarmSetReg(arm, 14, lr);
    ucarmSetReg(arm, 15, lr); // return from subroutine

    if (emupalmos_finished()) {
      uc_emu_stop(uc);
      ucarmSetReg(arm, 15, arm->returnAddr);
    }
    return;
  }

  if (arm->startAddr && arm->endAddr && (addr < arm->startAddr || addr >= arm->endAddr)) {
    StrNPrintF(buf, sizeof(buf)-1, "pc 0x%08X is outside of code region 0x%08X to 0x%08X", addr, arm->startAddr, arm->endAddr);
    ucarmPanic(uc, buf);
    return;
  }

  if (arm->disasm) {
    buf[0] = 0;
    s = buf;
    for (i = 0, j = 0; i < 15; i++) {
      r = ucarmGetReg(arm, i);
      if (r != arm->reg[i]) {
        if (j == 0) {
          *s++ = '(';
        } else {
          *s++ = ' ';
        }
        sys_sprintf(s, "R%u=%08X", i, r);
        s += (i < 10) ? 11 : 12;
        j++;
      }
      arm->reg[i] = r;
    }
    if (j > 0) {
      *s++ = ')';
      *s++ = 0;
    }

    uc_query(arm->uc, UC_QUERY_MODE, &mode);
    if (mode == UC_MODE_THUMB) {
      if (size == 4) {
        uint32_t instr1 = *(uint16_t *)(arm->buf + addr);
        uint32_t instr2 = *(uint16_t *)(arm->buf + addr + 2);
        debug(DEBUG_TRACE, "ARM", "%08X: (thumb 4 bytes) %04X %04X %s", addr, instr1, instr2, buf);
      } else {
        uint16_t instr = *(uint16_t *)(arm->buf + addr);
        disasm(arm->reg[15], addr, instr, buf, 1);
      }
    } else {
      if (size == 4) {
        uint32_t instr = *(uint32_t *)(arm->buf + addr);
        disasm(arm->reg[15], addr, instr, buf, 0);
      } else {
        debug(DEBUG_ERROR, "ARM", "%08X: (wrong size %u) %s", addr, size, buf);
      }
    }
  }
}

static char *memAccessType(uc_mem_type type, char *buf, uint32_t len) {
  char stype[16], *s;

  switch (type) {
    case UC_MEM_READ:           s = "read";  break;
    case UC_MEM_WRITE:          s = "write"; break;
    case UC_MEM_FETCH:          s = "fetch"; break;
    case UC_MEM_READ_UNMAPPED:  s = "read unmapped"; break;
    case UC_MEM_WRITE_UNMAPPED: s = "write unmapped"; break;
    case UC_MEM_FETCH_UNMAPPED: s = "fetch unmapped"; break;
    case UC_MEM_WRITE_PROT:     s = "write prot"; break;
    case UC_MEM_READ_PROT:      s = "read prot"; break;
    case UC_MEM_FETCH_PROT:     s = "fetch prot"; break;
    case UC_MEM_READ_AFTER:     s = "read after"; break;
    default: StrNPrintF(stype, sizeof(stype)-1, "type %d", type); s = stype; break;
  }

  StrNCopy(buf, s, len-1);

  return buf;
}

static bool ucarmHookInvalidMem(uc_engine *uc, uc_mem_type type, uint64_t address, int size, int64_t value, void *user_data) {
  uint32_t addr = (uint32_t)address;
  char stype[64], buf[256];

  memAccessType(type, stype, sizeof(stype));
  StrNPrintF(buf, sizeof(buf)-1, "%s access to %u byte(s) at address 0x%08X", stype, size, addr);
  ucarmPanic(uc, buf);

  return false;
}

static bool ucarmHookScreenMem(uc_engine *uc, uc_mem_type type, uint64_t address, int size, int64_t value, void *user_data) {
  arm_emu_t *arm = (arm_emu_t *)user_data;
  uint32_t addr = (uint32_t)address;
  uint32_t offset, x, y;

  if (addr >= arm->displayStartAddr && addr < arm->displayEndAddr && arm->pixelSize > 0) {
    offset = addr - arm->displayStartAddr;
    y = offset / arm->displayPitch;
    x = (offset % arm->displayPitch) / arm->pixelSize;

    if (x < arm->x0) arm->x0 = x;
    if (x > arm->x1) arm->x1 = x;
    if (y < arm->y0) arm->y0 = y;
    if (y > arm->y1) arm->y1 = y;

    if ((x == arm->displayWidth-1 && y == arm->displayHeight-1) ||
        ((y > arm->lastY && y - arm->lastY > 1) || y < arm->lastY) ||
        arm->count >= 1024) {

      if (arm->x1 >= arm->x0 && arm->y1 >= arm->y0) {
        debug(DEBUG_TRACE, "ARM", "display update write %d,%d %d,%d", arm->x0, arm->y0, arm->x1 - arm->x0 + 1, arm->y1 - arm->y0 + 1);
        pumpkin_screen_dirty(WinGetDisplayWindow(), arm->x0, arm->y0, arm->x1 - arm->x0 + 1, arm->y1 - arm->y0 + 1);
        pumpkin_dirty_region_mode(dirtyRegionReset);
        pumpkin_dirty_region_mode(dirtyRegionEnd);
        arm->displayWrite = 0;
        arm->x0 = arm->displayWidth;
        arm->y0 = arm->displayHeight;
        arm->x1 = 0;
        arm->y1 = 0;
        arm->lastY = y;
        arm->count = 0;
        return true;
      }
    }

    if (arm->displayWrite == 0) {
      pumpkin_dirty_region_mode(dirtyRegionBegin);
      arm->displayWrite = 1;
    }
    arm->lastY = y;
    arm->count++;
  }

  return true;
}

/*
static bool ucarmHookTest(uc_engine *uc, uc_mem_type type, uint64_t address, int size, int64_t value, void *user_data) {
  arm_emu_t *arm = (arm_emu_t *)user_data;
  uint32_t addr = (uint32_t)address;
  char stype[64];

  memAccessType(type, stype, sizeof(stype));
  debug(DEBUG_INFO, "ARM", "%s access to %u byte(s) at monitored memory address 0x%08X offset %u value 0x%08X",
    stype, size, arm->monitored, addr - arm->monitored, (uint32_t)value);

  return true;
}
*/

static bool ucarmHookLowMem(uc_engine *uc, uc_mem_type type, uint64_t address, int size, int64_t value, void *user_data) {
  uint32_t addr = (uint32_t)address;
  char stype[64];

  memAccessType(type, stype, sizeof(stype));
  debug(DEBUG_INFO, "ARM", "%s access to %u byte(s) at low memory address 0x%08X", stype, size, addr);

  return true;
}

static bool ucarmHookHighMem(uc_engine *uc, uc_mem_type type, uint64_t address, int size, int64_t value, void *user_data) {
  uint32_t addr = (uint32_t)address;
  char stype[64];
  
  if (addr < ARM_SYSCALL_BASE || addr >= ARM_SYSCALL_BASE + ARM_SYSCALL_SIZE) {
    memAccessType(type, stype, sizeof(stype));
    debug(DEBUG_INFO, "ARM", "%s access to %u byte(s) at high memory address 0x%08X", stype, size, addr);
  }
      
  return true;
}

static bool ucarmHookInvalidInstruction(uc_engine *uc, void *user_data) {
  arm_emu_t *arm = (arm_emu_t *)user_data;
  char buf[256];
  uint32_t pc;
  bool r;

  switch (arm->invalidIns) {
    case 0:
      arm->invalidIns = 1;
      arm->disasm = 1;
      r = true;
      break;
    case 1:
      arm->invalidIns = 0;
      arm->disasm = 0;
      pc = ucarmGetReg(arm, 15);
      StrNPrintF(buf, sizeof(buf)-1, "invalid instruction pc=0x%08X", pc);
      ucarmPanic(uc, buf);
      if (arm->startAddr == 0 && arm->endAddr == 0) {
        debug(DEBUG_INFO, "ARM", "since code region is not set, it may be just an invalid code address");
      }
      r = false;
      break;
  }

  return r;
}

static arm_emu_t *ucarmInit(uint8_t *buf, uint32_t size) {
  arm_emu_t *arm;
  UInt32 regSize;
  RegFlagsType *regFlagsP;
  uc_err err;

  if ((arm = sys_calloc(1, sizeof(arm_emu_t))) != NULL) {
    if ((err = uc_open(UC_ARCH_ARM, UC_MODE_ARM, &arm->uc)) == 0) {

      WinLegacyGetAddr(&arm->displayStartAddr, &arm->displayEndAddr);

      if ((regFlagsP = pumpkin_reg_get(pumpkin_get_app_creator(), regFlagsID, &regSize)) != NULL) {
        arm->armScreenWrite = regFlagsP->flags & regFlagARMScreenWrite;
        MemPtrFree(regFlagsP);
      }

      uc_ctl_set_cpu_model(arm->uc, UC_CPU_ARM_PXA255);
      uc_hook_add(arm->uc, &arm->trace2, UC_HOOK_MEM_INVALID,  ucarmHookInvalidMem,  arm, 1, 0);
      uc_hook_add(arm->uc, &arm->trace3, UC_HOOK_INSN_INVALID, ucarmHookInvalidInstruction, arm, 1, 0);
      uc_hook_add(arm->uc, &arm->trace4, UC_HOOK_MEM_READ|UC_HOOK_MEM_WRITE, ucarmHookLowMem, arm, 0, 1023);
      uc_hook_add(arm->uc, &arm->trace6, UC_HOOK_MEM_READ|UC_HOOK_MEM_WRITE, ucarmHookHighMem, arm, size, 0xFFFFFFFF);

      // this can be used to trace which ARM instruction writes to a specifica memory address range:
      //arm->monitored = 0x00004BC8;
      //uc_hook_add(arm->uc, &arm->trace7, UC_HOOK_MEM_WRITE, ucarmHookTest, arm, arm->monitored, arm->monitored + 19);

      if (arm->armScreenWrite) {
        debug(DEBUG_INFO, "ARM", "enabling ARM screen write monitor from 0x%08X to 0x%08X", arm->displayStartAddr, arm->displayEndAddr);
        uc_hook_add(arm->uc, &arm->trace5, UC_HOOK_MEM_WRITE, ucarmHookScreenMem, arm, arm->displayStartAddr, arm->displayEndAddr);
      }

      // map main memory
      err = uc_mem_map_ptr(arm->uc, 0, size, UC_PROT_ALL, buf);
      if (err) debug(DEBUG_ERROR, "ARM", "uc_mem_map_ptr error: %s", uc_strerror(err));

      // map virtual ARM syscall memory
      err = uc_mem_map(arm->uc, ARM_SYSCALL_BASE, ARM_SYSCALL_SIZE, UC_PROT_READ|UC_PROT_EXEC);
      if (err) debug(DEBUG_ERROR, "ARM", "uc_mem_map error: %s", uc_strerror(err));

      arm->buf = buf;
      arm->size = size;
    } else {
      debug(DEBUG_ERROR, "ARM", "uc_open error: %s", uc_strerror(err));
      sys_free(arm);
      arm = NULL;
    }
  }

  return arm;
}

static void ucarmFinish(arm_emu_t *arm) {
  if (arm) {
    uc_close(arm->uc);
    sys_free(arm);
  }
}

static void ucarmDisasm(arm_emu_t *arm, int disasm) {
  arm->disasm = disasm;
}

static void ucarmCodeRegion(arm_emu_t *arm, uint32_t startAddr, uint32_t endAddr) {
  arm->startAddr = startAddr;
  arm->endAddr = endAddr;
  if (arm->startAddr && arm->endAddr) {
    debug(DEBUG_TRACE, "ARM", "code region from 0x%08X to 0x%08X", startAddr, endAddr);
  }
}

static int ucarmRun(arm_emu_t *arm, uint32_t n, uint32_t call68KAddr, call68KFunc_f f, uint32_t returnAddr) {
  uint32_t pc, i;
  uc_err err;

  arm->call68KAddr = call68KAddr;
  arm->f = f;
  arm->returnAddr = returnAddr;

  // XXX for some reason, hooking all memory space makes the emulation faster,
  // when compared to hooking just startAddr to endAddr.
  // Also, uc_hook_add can not be called just once in ucarmInit.
  // It must be called here, paired with uc_hook_del, oherwise the emulator
  // will behave weirdly, causing the emulated ARM code to crash (don't know why...)
  uc_hook_add(arm->uc, &arm->trace1, UC_HOOK_CODE, ucarmHookCode, arm, 1, 0);

  if (arm->armScreenWrite) {
    WinScreenGetAttribute(winScreenWidth,  &arm->displayWidth);
    WinScreenGetAttribute(winScreenHeight, &arm->displayHeight);
    WinScreenGetAttribute(winScreenDepth,  &arm->displayDepth);
    switch (arm->displayDepth) {
      case  8:
        arm->pixelSize = 1;
        break;
      case 16:
        arm->pixelSize = 2;
        break;
    }
    arm->displayPitch = arm->displayWidth * arm->pixelSize;
    arm->displayWrite = 0;
    arm->x0 = arm->displayWidth;
    arm->y0 = arm->displayHeight;
    arm->x1 = 0;
    arm->y1 = 0;
    arm->lastY = 0;
    arm->count = 0;
  }

  for (i = 0; i < 16; i++) {
    arm->reg[i] = 0;
  }
  pc = ucarmGetReg(arm, 15);
  arm->reg[15] = pc;
  err = uc_emu_start(arm->uc, pc, returnAddr, 0, 0);
  if (err) debug(DEBUG_ERROR, "ARM", "uc_emu_start error: %s", uc_strerror(err));
  pc = ucarmGetReg(arm, 15);

  if (arm->armScreenWrite && arm->displayWrite && arm->x1 >= arm->x0 && arm->y1 >= arm->y0) {
    debug(DEBUG_TRACE, "ARM", "display update end   %d,%d %d,%d", arm->x0, arm->y0, arm->x1 - arm->x0 + 1, arm->y1 - arm->y0 + 1);
    pumpkin_screen_dirty(WinGetDisplayWindow(), arm->x0, arm->y0, arm->x1 - arm->x0 + 1, arm->y1 - arm->y0 + 1);
    pumpkin_dirty_region_mode(dirtyRegionReset);
    pumpkin_dirty_region_mode(dirtyRegionEnd);
  }

  // XXX uc_hook_del() can impact performance, take some measurements later...
  uc_hook_del(arm->uc, arm->trace1);

  return pc == returnAddr || err ? -1 : 0;
}

static void *PluginMain(void *p) {
  ucarm.armInit = ucarmInit;
  ucarm.armFinish = ucarmFinish;
  ucarm.armGetReg = ucarmGetReg;
  ucarm.armSetReg = ucarmSetReg;
  ucarm.armRun = ucarmRun;
  ucarm.armCodeRegion = ucarmCodeRegion;
  ucarm.armDisasm = ucarmDisasm;

  return &ucarm;
}

#ifdef NO_DLIB
pluginMainF UnicornPluginInit(UInt32 *type, UInt32 *id)
#else
pluginMainF PluginInit(UInt32 *type, UInt32 *id)
#endif
{
  uc_engine *uc;
  uc_err err;
  uint32_t version;

  if ((err = uc_open(UC_ARCH_ARM, UC_MODE_ARM, &uc)) == 0) {
    version = uc_version(NULL, NULL);
    debug(DEBUG_INFO, "ARM", "unicorn version 0x%08X", version);
    uc_close(uc);
  } else {
    debug(DEBUG_ERROR, "ARM", "uc_open error: %s", uc_strerror(err));
  }

  *type = armPluginType;
  *id = unicornArmPluginId;

  return PluginMain;
}
