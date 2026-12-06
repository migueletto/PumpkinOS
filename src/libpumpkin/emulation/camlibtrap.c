#include <PalmOS.h>
#include <PalmCompatibility.h>
#include <VFSMgr.h>
#include <INetMgr.h>
#include <palmOneCamera.h>

#include "sys.h"
#ifdef ARMEMU
#include "armemu.h"
#include "armp.h"
#endif
#include "pumpkin.h"
#include "logtrap.h"
#include "m68k/m68k.h"
#include "m68k/m68kcpu.h"
#include "emupalmos.h"
#include "debug.h"

void palmos_camlibtrap(uint16_t trap) {
  uint32_t sp;
  uint16_t idx;
  char buf[256];
  Err err;

  sp = m68k_get_reg(NULL, M68K_REG_SP);
  idx = 0;

  switch (trap) {
    case sysLibTrapOpen: {
      // Err CamLibOpen(UInt16 refNum)
      uint16_t refNum = ARG16;
      err = CamLibOpen(refNum);
      debug(DEBUG_TRACE, "EmuPalmOS", "CamLibOpen(refNum=%u): %d", refNum, err);
      m68k_set_reg(M68K_REG_D0, err);
      }
      break;
    case sysLibTrapClose: {
      // Err CamLibClose(UInt16 refNum)
      uint16_t refNum = ARG16;
      err = CamLibClose(refNum);
      debug(DEBUG_TRACE, "EmuPalmOS", "CamLibClose(refNum=%u): %d", refNum, err);
      m68k_set_reg(M68K_REG_D0, err);
      }
      break;
    case sysLibTrapSleep: {
      // Err CamLibSleep(UInt16 refNum)
      uint16_t refNum = ARG16;
      err = CamLibSleep(refNum);
      debug(DEBUG_TRACE, "EmuPalmOS", "CamLibSleep(refNum=%u): %d", refNum, err);
      m68k_set_reg(M68K_REG_D0, err);
      }
      break;
    case sysLibTrapWake: {
      // Err CamLibWake(UInt16 refNum)
      uint16_t refNum = ARG16;
      err = CamLibWake(refNum);
      debug(DEBUG_TRACE, "EmuPalmOS", "CamLibWake(refNum=%u): %d", refNum, err);
      m68k_set_reg(M68K_REG_D0, err);
      }
      break;
    case kCamLibTrapGetVersion: {
      // Err CamLibGetVersion(UInt16 refNum, UInt32 sdkVersion, UInt32 *libVersionP)
      uint16_t refNum = ARG16;
      uint32_t sdkVersion = ARG32;
      uint32_t libVersionP = ARG32;
      UInt32 libVersion;
      err = CamLibGetVersion(refNum, sdkVersion, &libVersion);
      if (err == errNone && libVersionP) m68k_write_memory_16(libVersionP, libVersion);
      debug(DEBUG_TRACE, "EmuPalmOS", "CamLibGetVersion(refNum=%u, sdkVersion=%u, libVersionP=0x%08X): %d", refNum, sdkVersion, libVersionP, err);
      m68k_set_reg(M68K_REG_D0, err);
      }
      break;
    case kCamLibTrapControl: {
      // Err CamLibControl(UInt16 refNum, CamLibControlType cmdId, void *parameterP)
      uint16_t refNum = ARG16;
      uint16_t cmdId = ARG16;
      uint32_t parameterP = ARG32;
      void *parameter = emupalmos_trap_in(parameterP, trap, 2);
      err = CamLibControl(refNum, cmdId, parameter);
      debug(DEBUG_TRACE, "EmuPalmOS", "CamLibControl(refNum=%u, cmdId=%u, parameter=0x%08X): %d", refNum, cmdId, parameterP, err);
      m68k_set_reg(M68K_REG_D0, err);
      }
      break;
    default:
      sys_snprintf(buf, sizeof(buf)-1, "CamLib trap 0x%04X (%d) not mapped", trap, trap - sysLibTrapCustom);
      emupalmos_panic(buf, EMUPALMOS_INVALID_TRAP);
      break;
  }
}
