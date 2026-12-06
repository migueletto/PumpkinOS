#include <PalmOS.h>
#include <PalmCompatibility.h>
#include <VFSMgr.h>
#include <INetMgr.h>
#include <palmOnePhotoCommon.h>
#include <palmOnePhoto.h>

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

void palmos_photolibtrap(uint16_t trap) {
  uint32_t sp;
  uint16_t idx;
  char buf[256];
  Err err;

  sp = m68k_get_reg(NULL, M68K_REG_SP);
  idx = 0;

  switch (trap) {
    case sysLibTrapOpen: {
      // Err PhotoLibOpen(UInt16 refNum)
      uint16_t refNum = ARG16;
      err = PalmPhotoLibOpen(refNum);
      debug(DEBUG_TRACE, "EmuPalmOS", "PhotoLibOpen(refNum=%u): %d", refNum, err);
      m68k_set_reg(M68K_REG_D0, err);
      }
      break;
    case sysLibTrapClose: {
      // Err PhotoLibClose(UInt16 refNum)
      uint16_t refNum = ARG16;
      err = PalmPhotoLibClose(refNum);
      debug(DEBUG_TRACE, "EmuPalmOS", "PhotoLibClose(refNum=%u): %d", refNum, err);
      m68k_set_reg(M68K_REG_D0, err);
      }
      break;
    case sysLibTrapSleep: {
      // Err PhotoLibSleep(UInt16 refNum)
      uint16_t refNum = ARG16;
      err = PalmPhotoLibSleep(refNum);
      debug(DEBUG_TRACE, "EmuPalmOS", "PhotoLibSleep(refNum=%u): %d", refNum, err);
      m68k_set_reg(M68K_REG_D0, err);
      }
      break;
    case sysLibTrapWake: {
      // Err PhotoLibWake(UInt16 refNum)
      uint16_t refNum = ARG16;
      err = PalmPhotoLibWake(refNum);
      debug(DEBUG_TRACE, "EmuPalmOS", "PhotoLibWake(refNum=%u): %d", refNum, err);
      m68k_set_reg(M68K_REG_D0, err);
      }
      break;
    case sysLibTrapBase + 29: {
      // Err PalmPhotoLibGetVersion(UInt16 refNum, UInt32 sdkVersion, UInt32 *libVersionP)
      uint16_t refNum = ARG16;
      uint32_t sdkVersion = ARG32;
      uint32_t libVersionP = ARG32;
      UInt32 libVersion;
      err = PalmPhotoLibGetVersion(refNum, sdkVersion, &libVersion);
      if (err == errNone && libVersionP) m68k_write_memory_16(libVersionP, libVersion);
      debug(DEBUG_TRACE, "EmuPalmOS", "PalmPhotoLibGetVersion(refNum=%u, sdkVersion=%u, libVersionP=0x%08X): %d", refNum, sdkVersion, libVersionP, err);
      m68k_set_reg(M68K_REG_D0, err);
      }
      break;
    default:
      sys_snprintf(buf, sizeof(buf)-1, "PhotoLib trap 0x%04X (%d) not mapped", trap, trap - sysLibTrapCustom);
      emupalmos_panic(buf, EMUPALMOS_INVALID_TRAP);
      break;
  }
}
