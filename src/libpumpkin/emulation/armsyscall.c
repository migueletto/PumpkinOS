#include <PalmOS.h>
#include <VFSMgr.h>
#include <DLServer.h>
#include <INetMgr.h>

#ifdef ARMEMU
#include "armemu.h"
#include "armp.h"
#endif
#include "logtrap.h"
#include "m68k/m68k.h"
#include "m68k/m68kcpu.h"
#include "emupalmosinc.h"
#include "emupalmos.h"
#include "bytes.h"
#include "debug.h"

#define strArg(a) (a ? ((char *)(ram + a)) : "")

#define READ16(a) (((uint16_t *)ram)[(a)>>1])
#define READ32(a) (((uint32_t *)ram)[(a)>>2])

#define WRITE32(a,v) (*(&(((uint32_t *)ram)[(a)>>2])) = (v))

#undef ARG16
#undef ARG32

#define ARG16() getarg16(ram, &v_arg, r2, r3, sp)
#define ARG32() getarg32(ram, &v_arg, r2, r3, sp)

typedef struct {
  UInt32 dbType;
  UInt32 dbCreator;
  UInt32 revision;
  UInt32 entries;
  UInt32 rsrcTypeData0;
  UInt32 rsrcTypeCode0;
  UInt32 rsrcTypeCode1;
  UInt16 rsrcIDData0;
  UInt16 rsrcIDCode0;
  UInt16 rsrcIDCode1;
  UInt16 reserved;
} SysModuleDescriptorType;

static uint16_t getarg16(uint8_t *ram, uint32_t *i, uint32_t r2, uint32_t r3, uint32_t sp) {
  uint16_t r = 0;

  switch (*i) {
    case 0:
    case 1:
      // does not happen
      break;
    case 2:
      r = r2;
      break;
    case 3:
      r = r3;
      break;
    default:
      r = ((uint16_t *)ram)[(sp >> 1) + (*i) - 4];
      break;
  }

  *i = *i + 1;

  return r;
}

static uint32_t getarg32(uint8_t *ram, uint32_t *i, uint32_t r2, uint32_t r3, uint32_t sp) {
  uint32_t r = 0;

  switch (*i) {
    case 0:
    case 1:
      // does not happen
      break;
    case 2:
      r = r2;
      break;
    case 3:
      r = r3;
      break;
    default:
      r = ((uint32_t *)ram)[(sp >> 2) + (*i) - 4];
      break;
  }

  *i = *i + 1;

  return r;
}

uint32_t emupalmos_arm_syscall(uint32_t group, uint32_t function, uint32_t r0, uint32_t r1, uint32_t r2, uint32_t r3, uint32_t sp) {
  uint8_t *ram = pumpkin_heap_base();
  char st[8], st2[8], buf[256];
  UInt32 value, r;
  Err err;

  switch (group) {
    case 1: // DAL
      switch (function) {
        case 0x204:
          // HALOEMGetDeviceID
          debug(DEBUG_ERROR, "ARM", "undocumented arm syscall HALOEMGetDeviceID(0x%08X, 0x%08X, 0x%08X, 0x%08X)", r0, r1, r2, r3);
          r0 = 0;
          break;
        default:
          sys_snprintf(buf, sizeof(buf)-1, "unmapped arm syscall 0x%04X in DAL", function);
          emupalmos_panic(buf, EMUPALMOS_INVALID_TRAP);
          r0 = 0;
          break;
      }
      break;
    case 2: // BOOT
      switch (function) {
        case 0x50: {
          // BitmapType *BmpCreate(Coord width, Coord height, UInt8 depth, ColorTableType *colorTableP, UInt16 *error)
          ColorTableType *colorTableP = r3 ? (ColorTableType *)(ram + r3) : NULL;
          UInt16 error;
          BitmapType *bmp = BmpCreate(r0, r1, r2, colorTableP, &error);
          r = bmp ? (uint8_t *)bmp - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall BmpCreate(%d, %d, %d, 0x%08X): 0x%08X", r0, r1, r2, r3, r);
          r0 = r;
          }
          break;
        case 0x54: {
          // Err BmpDelete(BitmapType *bitmapP)
          BitmapType *bmp = r0 ? (BitmapType *)(ram + r0) : NULL;
          err = BmpDelete(bmp);
          debug(DEBUG_TRACE, "ARM", "arm syscall BmpDelete(0x%08X): %d", r0, err);
          r0 = err;
          }
          break;
        case 0x58: {
          // UInt8 BmpGetBitDepth(const BitmapType *bitmapP)
          BitmapType *bmp = r0 ? (BitmapType *)(ram + r0) : NULL;
          r = BmpGetBitDepth(bmp);
          debug(DEBUG_TRACE, "ARM", "arm syscall BmpGetBitDepth(0x%08X): %d", r0, r);
          r0 = r;
          }
          break;
        case 0x5C: {
          // void *BmpGetBits(BitmapType *bitmapP)
          BitmapType *bmp = r0 ? (BitmapType *)(ram + r0) : NULL;
          uint8_t *bits = BmpGetBits(bmp);
          r = bits ? bits - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall BmpGetBits(0x%08X): 0x%08X", r0, r);
          r0 = r;
          }
          break;
        case 0x64: {
          // void BmpGetDimensions(const BitmapType *bitmapP, Coord *widthP, Coord *heightP, UInt16 *rowBytesP)
          BitmapType *bmp = r0 ? (BitmapType *)(ram + r0) : NULL;
          Coord *widthP = r1 ? (Coord *)(ram + r1) : NULL;
          Coord *heightP = r2 ? (Coord *)(ram + r2) : NULL;
          UInt16 *rowBytesP = r3 ? (UInt16 *)(ram + r3) : NULL;
          BmpGetDimensions(bmp, widthP, heightP, rowBytesP);
          debug(DEBUG_TRACE, "ARM", "arm syscall BmpGetDimensions(0x%08X, 0x%08X, 0x%08X, 0x%08X)", r0, r1, r2, r3);
          }
          break;
        case 0x104: {
          // Err DlkGetSyncInfo(UInt32 *succSyncDateP, UInt32 *lastSyncDateP, DlkSyncStateType *syncStateP, Char *nameBufP, Char *logBufP, Int32 *logLenP)
          UInt32 *succSyncDateP = r0 ? (UInt32 *)(ram + r0) : NULL;
          UInt32 *lastSyncDateP = r1 ? (UInt32 *)(ram + r1) : NULL;
          DlkSyncStateType *syncStateP = r2 ? (DlkSyncStateType *)(ram + r2) : NULL;
          char *nameBufP = r3 ? (char *)(ram + r3) : NULL;
          //char *logBufP = r4 ? (char *)(ram + r4) : NULL;
          //Int32 *logLenP = r5 ? (Int32 *)(ram + r5) : NULL;
          err = DlkGetSyncInfo(succSyncDateP, lastSyncDateP, syncStateP, nameBufP, NULL, NULL);
          debug(DEBUG_TRACE, "ARM", "arm syscall DlkGetSyncInfo(0x%08X, 0x%08X, 0x%08X, 0x%08X): %d", r0, r1, r2, r3, err);
          r0 = err;
          }
          break;
        case 0x12C: {
          // Err DmDatabaseInfo(LocalID dbID, Char *nameP, UInt16 *attributesP, UInt16 *versionP, UInt32 *crDateP, UInt32 *modDateP,
          //   UInt32 *bckUpDateP, UInt32 *modNumP, LocalID *appInfoIDP, LocalID *sortInfoIDP, UInt32 *typeP, UInt32 *creatorP)
          uint32_t a[13];
          int k;
          a[0] = r0; a[1] = r1; a[2] = r2; a[3] = r3;
          for (k = 4; k < 13; k++) a[k] = READ32(sp + (k - 4) * 4);
          LocalID dbID = a[0];
          Err err = DmDatabaseInfo(0, dbID,
            a[1] ? (char *)(ram + a[1]) : NULL,
            a[2] ? (UInt16 *)(ram + a[2]) : NULL,
            a[3] ? (UInt16 *)(ram + a[3]) : NULL,
            a[4] ? (UInt32 *)(ram + a[4]) : NULL,
            a[5] ? (UInt32 *)(ram + a[5]) : NULL,
            a[6] ? (UInt32 *)(ram + a[6]) : NULL,
            a[7] ? (UInt32 *)(ram + a[7]) : NULL,
            a[8] ? (LocalID *)(ram + a[8]) : NULL,
            a[9] ? (LocalID *)(ram + a[9]) : NULL,
            a[10] ? (UInt32 *)(ram + a[10]) : NULL,
            a[11] ? (UInt32 *)(ram + a[11]) : NULL);
          debug(DEBUG_TRACE, "ARM", "arm syscall DmDatabaseInfo(0x%08X, 0x%08X [%s], ...): %d", dbID, a[1], a[1] ? (char *)(ram + a[1]) : "", err);
          r0 = err;
          }
          break;
        case 0x15C: {
          // LocalID DmFindDatabase(const Char *nameP) XXX cardNo parameter does not exist
          char *nameP = r0 ? (char *)(ram + r0) : NULL;
          LocalID dbID = nameP ? DmFindDatabase(0, nameP) : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall DmFindDatabase(0x%08X [%s]): 0x%08X", r0, nameP ? nameP : "", dbID);
          r0 = dbID;
          }
          break;
        case 0x170: {
          // UInt16 DmFindResource(DmOpenRef dbP, DmResType resType, DmResID resID, MemHandle resH)
          DmOpenRef dbP = r0 ? (DmOpenRef)(ram + r0) : NULL;
          MemHandle resH = r3 ? (MemHandle)(ram + r3) : NULL;
          r = DmFindResource(dbP, r1, r2, resH);
          pumpkin_id2s(r1, st);
          debug(DEBUG_TRACE, "ARM", "arm syscall DmFindResource(0x%08X, '%s', %u, 0x%08X): %u", r0, st, r2, r3, r);
          r0 = r;
          }
          break;
        case 0x180: {
          // MemHandle DmGet1Resource(DmResType type, DmResID resID)
          MemHandle h = DmGet1Resource(r0, r1);
          r = h ? (uint8_t *)h - ram : 0;
          pumpkin_id2s(r0, st);
          debug(DEBUG_TRACE, "ARM", "arm syscall DmGet1Resource('%s', %u): 0x%08X", st, r1, r);
          r0 = r;
          }
          break;
        case 0x1A4: {
          // MemHandle DmGetResource(DmResType type, DmResID resID)
          MemHandle h = DmGetResource(r0, r1);
          r = h ? (uint8_t *)h - ram : 0;
          pumpkin_id2s(r0, st);
          debug(DEBUG_TRACE, "ARM", "arm syscall DmGetResource('%s', %u): 0x%08X", st, r1, r);
          r0 = r;
          }
          break;
        case 0x1A8: {
          // MemHandle DmGetResourceIndex(DmOpenRef dbP, UInt16 index)
          DmOpenRef dbP = r0 ? (DmOpenRef)(ram + r0) : NULL;
          MemHandle h = DmGetResourceIndex(dbP, r1);
          r = h ? (uint8_t *)h - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall DmGetResourceIndex(0x%08X, %u): 0x%08X", r0, r1, r);
          r0 = r;
          }
          break;
        case 0x1E8: {
          // DmOpenRef DmOpenDatabase(LocalID dbID, UInt16 mode) XXX cardNo parameter does not exist 
          DmOpenRef dbP = DmOpenDatabase(0, r0, r1);
          r = dbP ? (uint8_t *)dbP - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall DmOpenDatabase(0x%08X, 0x%04X): 0x%08X", r0, r1, r);
          r0 = r;
          }
          break;
        case 0x1F0: {
          // Err DmOpenDatabaseInfo(DmOpenRef dbP, LocalID *dbIDP, UInt16 *openCountP, UInt16 *modeP, Boolean *resDBP)
          // XXX 0x1F4 is DmOpenDatabaseInfoV40
          DmOpenRef dbP = r0 ? (DmOpenRef)(ram + r0) : NULL;
          LocalID *dbIDP = r1 ? (LocalID *)(ram + r1) : NULL;
          UInt16 *openCountP = r2 ? (UInt16 *)(ram + r2) : NULL;
          UInt16 *modeP = r3 ? (UInt16 *)(ram + r3) : NULL;
          uint32_t addr = *(uint32_t *)(ram + sp);
          Boolean *resDBP = addr ? (Boolean *)(ram + addr) : NULL;
          err = DmOpenDatabaseInfo(dbP, dbIDP, openCountP, modeP, NULL, resDBP);
          debug(DEBUG_TRACE, "ARM", "arm syscall DmOpenDatabaseInfo(0x%08X, 0x%08X, 0x%08X, 0x%08X, 0x%08X): %d", r0, r1, r2, r3, addr, err);
          r0 = err;
          }
          break;
        case 0x210: {
          debug(DEBUG_TRACE, "ARM", "arm syscall DmQueryRecord(0x%08X, %u)", r0, r1);
          MemHandle h = DmQueryRecord((DmOpenRef)(ram + r0), r1);
          r0 = h ? (uint8_t *)h - ram : 0;
          }
          break;
        case 0x220: {
          // Err DmReleaseResource(MemHandle resourceH)
          MemHandle h = r0 ? (MemHandle)(ram + r0) : NULL;
          err = DmReleaseResource(h);
          debug(DEBUG_TRACE, "ARM", "arm syscall DmReleaseResource(0x%08X): %d", r0, err);
          r0 = err;
          }
          break;
        case 0x264: {
          // Err DmWrite(void *recordP, UInt32 offset, const void *srcP, UInt32 bytes)
          void *recordP = r0 ? (void *)(ram + r0) : NULL;
          void *srcP = r2 ? (void *)(ram + r2) : NULL;
          err = DmWrite(recordP, r1, srcP, r3);
          debug(DEBUG_TRACE, "ARM", "arm syscall DmWrite(0x%08X, %u, 0x%08X, %u): %d", r0, r1, r2, r3, err);
          r0 = err;
          }
          break;
        case 0x278:
          // UInt16 ErrAlertCustom(Err errCode, Char *errMsgP, Char *preMsgP, Char *postMsgP)
          r = ErrAlertCustom(r0, r1 ? (char *)(ram + r1) : NULL, r2 ? (char *)(ram + r2) : NULL, r3 ? (char *)(ram + r3) : NULL);
          debug(DEBUG_TRACE, "ARM", "arm syscall ErrAlertCustom(%d, 0x%08X [%s], 0x%08X, 0x%08X): %u", r0, r1, strArg(r1), r2, r3, r);
          r0 = r;
          break;
        case 0x27C: {
          // void ErrDisplayFileLineMsg(const Char *const filename, UInt16 lineNo, const Char *const msg)
          void *filename = r0 ? (void *)(ram + r0) : NULL;
          void *msg = r2 ? (void *)(ram + r2) : NULL;
          ErrDisplayFileLineMsg(filename, r1, msg);
          debug(DEBUG_TRACE, "ARM", "arm syscall ErrDisplayFileLineMsg(0x%08X [%s], %u, 0x%08X [%s])", r0, strArg(r0), r1, r2, strArg(r2));
          }
          break;
        case 0x2A0:
          // Err EvtFlushKeyQueue(void)
          r0 = EvtFlushKeyQueue();
          debug(DEBUG_TRACE, "ARM", "arm syscall EvtFlushKeyQueue(): %d", r0);
          break;
        case 0x2A8:
          // Err EvtFlushPenQueue(void)
          r0 = EvtFlushPenQueue();
          debug(DEBUG_TRACE, "ARM", "arm syscall EvtFlushPenQueue(): %d", r0);
          break;
        case 0x2AC: {
          //  void EvtGetPen(Int16 *pScreenX, Int16 *pScreenY, Boolean *pPenDown)
          Int16 *pScreenX = r0 ? (Int16 *)(ram + r0) : NULL;
          Int16 *pScreenY = r1 ? (Int16 *)(ram + r1) : NULL;
          Boolean *pPenDown = r2 ? (Boolean *)(ram + r2) : NULL;
          EvtGetPen(pScreenX, pScreenY, pPenDown);
          UInt32 density;
          WinScreenGetAttribute(winScreenDensity, &density);
          debug(DEBUG_TRACE, "ARM", "arm syscall EvtGetPen(0x%08X [%d], 0x%08X [%d], 0x%08X [%d]) (coordSys=%d/%d density=%d)",
            r0, pScreenX ? *pScreenX : 0, r1, pScreenY ? *pScreenY : 0, r2, pPenDown ? *pPenDown : 0,
            WinGetCoordinateSystem(), WinGetRealCoordinateSystem(), density);
          }
          break;
        case 0x2CC:
          // Err EvtResetAutoOffTimer(void)
          r0 = EvtResetAutoOffTimer();
          debug(DEBUG_TRACE, "ARM", "arm syscall EvtResetAutoOffTimer(): %d", r0);
          break;
        case 0x2FC: {
          // Err ExgDBRead(ExgDBReadProcPtr readProcP, ExgDBDeleteProcPtr deleteProcP, void *userDataP, LocalID *dbIDP, Boolean *needResetP, Boolean keepDates)
          LocalID *dbID = r3 ? (LocalID *)(ram + r3) : NULL;
          uint32_t addr = *(uint32_t *)(ram + sp);
          Boolean *needReset = (Boolean *)(ram + addr);
          Boolean keepDates = *(uint32_t *)(ram + sp + 4);
          err = ExgDBReadARM(r0, r1, r2, dbID, needReset, keepDates);
          debug(DEBUG_TRACE, "ARM", "arm syscall ExgDBRead(0x%08X, 0x%08X, 0x%08X, 0x%08X, 0x%08X, %d): %d", r0, r1, r2, r3, addr, keepDates, err);
          r0 = err;
          }
          break;
        case 0x318:
          // Err ExgGetDefaultApplication(UInt32 *creatorIDP, UInt16 id, const Char *dataTypeP)
          debug(DEBUG_TRACE, "ARM", "arm syscall ExgGetDefaultApplication(0x%08X, 0x%04X, \"%s\") not implemented", r0, r1, strArg(r2));
          r0 = 0xffff;
          break;
        case 0x348:
          // Err ExgRegisterDatatype(UInt32 creatorID, UInt16 id, const Char *dataTypesP, const Char *descriptionsP, UInt16 flags)
          pumpkin_id2s(r0, st);
          debug(DEBUG_TRACE, "ARM", "arm syscall ExgRegisterDatatype('%s', 0x%04X, %p, %p, ___) not implemented", st, r1, strArg(r2), strArg(r3));
          r0 = 0xffff;
          break;
        case 0x354:
          // Err ExgSetDefaultApplication(UInt32 creatorID, UInt16 id, const Char *dataTypeP)
          pumpkin_id2s(r0, st);
          debug(DEBUG_TRACE, "ARM", "arm syscall ExgSetDefaultApplication('%s', 0x%04X, \"%s\") not implemented", st, r1, strArg(r2));
          r0 = 0xffff;
          break;
        case 0x394: {
          // Err FileClose(FileHand stream)
          Err err = FileClose(r0 ? (FileHand)(ram + r0) : NULL);
          debug(DEBUG_TRACE, "ARM", "arm syscall FileClose(0x%08X): %d", r0, err);
          r0 = err;
          }
          break;
        case 0x398: {
          // Err FileControl(FileOpEnum op, FileHand stream, void *valueP, Int32 *valueLenP)
          Err err = FileControl(r0, r1 ? (FileHand)(ram + r1) : NULL, r2 ? (void *)(ram + r2) : NULL, r3 ? (Int32 *)(ram + r3) : NULL);
          debug(DEBUG_TRACE, "ARM", "arm syscall FileControl(%d, 0x%08X, 0x%08X, 0x%08X): %d", r0, r1, r2, r3, err);
          r0 = err;
          }
          break;
        case 0x3A0: {
          // Err FileDelete(const Char *nameP)
          // Err FileDeleteV40(UInt16 cardNo, const Char *nameP)
          uint32_t nameAddr = function == 0x39C ? r0 : r1;
          Err err = FileDelete(0, strArg(nameAddr));
          debug(DEBUG_TRACE, "ARM", "arm syscall FileDelete(0x%08X [%s]): %d", nameAddr, strArg(nameAddr), err);
          r0 = err;
          }
          break;
        case 0x3A4:
        case 0x3A8: {
          // FileHand FileOpen(const Char *nameP, UInt32 type, UInt32 creator, UInt32 openMode, Err *errP)
          // FileHand FileOpenV40(UInt16 cardNo, const Char *nameP, UInt32 type, UInt32 creator, UInt32 openMode, Err *errP)
          uint32_t nameAddr, type, creator, openMode, errAddr;
          if (function == 0x3A4) {
            nameAddr = r0; type = r1; creator = r2; openMode = r3; errAddr = READ32(sp);
          } else {
            nameAddr = r1; type = r2; creator = r3; openMode = READ32(sp); errAddr = READ32(sp + 4);
          }
          FileHand f = FileOpen(0, strArg(nameAddr), type, creator, openMode, errAddr ? (Err *)(ram + errAddr) : NULL);
          r = f ? (uint8_t *)f - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall FileOpen(0x%08X [%s], 0x%08X, 0x%08X, 0x%08X, 0x%08X): 0x%08X", nameAddr, strArg(nameAddr), type, creator, openMode, errAddr, r);
          r0 = r;
          }
          break;
        case 0x3AC: {
          // Int32 FileReadLow(FileHand stream, void *baseP, Int32 offset, Boolean dataStoreBased, Int32 objSize, Int32 numObj, Err *errP)
          int32_t objSize = READ32(sp);
          int32_t numObj = READ32(sp + 4);
          uint32_t errAddr = READ32(sp + 8);
          Int32 n = FileReadLow(r0 ? (FileHand)(ram + r0) : NULL, r1 ? (void *)(ram + r1) : NULL, (int32_t)r2, r3 != 0, objSize, numObj, errAddr ? (Err *)(ram + errAddr) : NULL);
          debug(DEBUG_TRACE, "ARM", "arm syscall FileReadLow(0x%08X, 0x%08X, %d, %d, %d, %d, 0x%08X): %d", r0, r1, r2, r3, objSize, numObj, errAddr, n);
          r0 = n;
          }
          break;
        case 0x3B0: {
          // Err FileSeek(FileHand stream, Int32 offset, FileOriginEnum origin)
          Err err = FileSeek(r0 ? (FileHand)(ram + r0) : NULL, (int32_t)r1, r2);
          debug(DEBUG_TRACE, "ARM", "arm syscall FileSeek(0x%08X, %d, %d): %d", r0, r1, r2, err);
          r0 = err;
          }
          break;
        case 0x3B4: {
          // Int32 FileTell(FileHand stream, Int32 *fileSizeP, Err *errP)
          Int32 pos = FileTell(r0 ? (FileHand)(ram + r0) : NULL, r1 ? (Int32 *)(ram + r1) : NULL, r2 ? (Err *)(ram + r2) : NULL);
          debug(DEBUG_TRACE, "ARM", "arm syscall FileTell(0x%08X, 0x%08X, 0x%08X): %d", r0, r1, r2, pos);
          r0 = pos;
          }
          break;
        case 0x3B8: {
          // Err FileTruncate(FileHand stream, Int32 newSize)
          Err err = FileTruncate(r0 ? (FileHand)(ram + r0) : NULL, (int32_t)r1);
          debug(DEBUG_TRACE, "ARM", "arm syscall FileTruncate(0x%08X, %d): %d", r0, r1, err);
          r0 = err;
          }
          break;
        case 0x3BC: {
          // Int32 FileWrite(FileHand stream, const void *dataP, Int32 objSize, Int32 numObj, Err *errP)
          uint32_t errAddr = READ32(sp);
          Int32 n = FileWrite(r0 ? (FileHand)(ram + r0) : NULL, r1 ? (void *)(ram + r1) : NULL, (int32_t)r2, (int32_t)r3, errAddr ? (Err *)(ram + errAddr) : NULL);
          debug(DEBUG_TRACE, "ARM", "arm syscall FileWrite(0x%08X, 0x%08X, %d, %d, 0x%08X): %d", r0, r1, r2, r3, errAddr, n);
          r0 = n;
          }
          break;
        case 0x3E0:
          // Int16 FntBaseLine(void)
          r0 = FntBaseLine();
          debug(DEBUG_TRACE, "ARM", "arm syscall FntBaseLine(): %d", r0);
          break;
        case 0x3E4:
          // Int16 FntCharHeight(void)
          r0 = FntCharHeight();
          debug(DEBUG_TRACE, "ARM", "arm syscall FntCharHeight(): %d", r0);
          break;
        case 0x3EC: {
          // Int16 FntCharsWidth(Char const *chars, Int16 len)
          char *chars = r0 ? (char *)(ram + r0) : NULL;
          r = FntCharsWidth(chars, r1);
          debug(DEBUG_TRACE, "ARM", "arm syscall FntCharsWidth(0x%08X \"%.*s\", %d): %d", r0, r1, chars, r1, r);
          r0 = r;
          }
          break;
        case 0x3F0:
          // Int16 FntCharWidth(Char ch)
          r = FntCharWidth(r0);
          debug(DEBUG_TRACE, "ARM", "arm syscall FntCharWidth(%d '%c'): %d", r0, r0, r);
          r0 = r;
          break;
        case 0x410:
          // FontID FntSetFont(FontID font)
          r = FntSetFont(r0);
          debug(DEBUG_TRACE, "ARM", "arm syscall FntSetFont(%d): %d", r0, r);
          r0 = r;
          break;
        case 0x424: {
          // Err FtrGet(UInt32 creator, UInt16 featureNum, UInt32 *valueP)
          r = FtrGet(r0, r1, &value);
          pumpkin_id2s(r0, st);
          char *name;
          if (r0 == sysFileCSystem && (name = FtrPsysName(r1)) != NULL) {
            debug(DEBUG_TRACE, "ARM", "arm syscall FtrGet('%s', %s, 0x%08X [0x%08X]): %d", st, name, r2, value, r);
          } else {
            debug(DEBUG_TRACE, "ARM", "arm syscall FtrGet('%s', %u, 0x%08X [0x%08X]): %d", st, r1, r2, value, r);
          }
          if (r == 0 && r2) {
            put4l(value, ram, r2);
          }
          r0 = r;
          }
          break;
        case 0x430:
          // Err FtrPtrFree(UInt32 creator, UInt16 featureNum)
          pumpkin_id2s(r0, st);
          err = FtrPtrFree(r0, r1);
          debug(DEBUG_TRACE, "ARM", "arm syscall FtrPtrFree('%s', %u): %d", st, r1, err);
          r0 = err;
          break;
        case 0x434: {
          // Err FtrPtrNew(UInt32 creator, UInt16 featureNum, UInt32 size, void **newPtrP)
          pumpkin_id2s(r0, st);
          void *newPtr;
          err = FtrPtrNew(r0, r1, r2, &newPtr);
          if (err == 0 && r3) {
            put4l((uint8_t *)newPtr - ram, ram, r3);
          }
          debug(DEBUG_TRACE, "ARM", "arm syscall FtrPtrNew('%s', %u, %u, 0x%08X): %d", st, r1, r2, r3, err);
          r0 = err;
          }
          break;
        case 0x43C:
          // Err FtrSet(UInt32 creator, UInt16 featureNum, UInt32 newValue)
          pumpkin_id2s(r0, st);
          err = FtrSet(r0, r1, r2);
          debug(DEBUG_TRACE, "ARM", "arm syscall FtrSet('%s', %u, 0x%08X): %d", st, r1, r2, err);
          r0 = err;
          break;
        case 0x440:
          // Err FtrUnregister(UInt32 creator, UInt16 featureNum)
          pumpkin_id2s(r0, st);
          err = FtrUnregister(r0, r1);
          debug(DEBUG_TRACE, "ARM", "arm syscall FtrUnregister('%s', %u): %d", st, r1, err);
          r0 = err;
          break;
        case 0x48C:
          // UInt32 KeyCurrentState(void)
          r0 = KeyCurrentState();
          //debug(DEBUG_TRACE, "ARM", "arm syscall KeyCurrentState(): 0x%08X", r0);
          break;
        case 0x490: {
          // Err KeyRates(Boolean set, UInt16 *initDelayP, UInt16 *periodP, UInt16 *doubleTapDelayP, Boolean *queueAheadP)
          UInt16 *initDelayP = r1 ? (UInt16 *)(ram + r1) : NULL;
          UInt16 *periodP = r2 ? (UInt16 *)(ram + r2) : NULL;
          UInt16 *doubleTapDelayP = r3 ? (UInt16 *)(ram + r3) : NULL;
          uint32_t queueAheadAddr = READ32(sp);
          Boolean *queueAheadP = queueAheadAddr ? (Boolean *)(ram + queueAheadAddr) : NULL;
          Err err = KeyRates(r0 != 0, initDelayP, periodP, doubleTapDelayP, queueAheadP);
          debug(DEBUG_TRACE, "ARM", "arm syscall KeyRates(%d, 0x%08X, 0x%08X, 0x%08X, 0x%08X): %d", r0, r1, r2, r3, queueAheadAddr, err);
          r0 = err;
          }
          break;
        case 0x494:
          // UInt32 KeySetMask(UInt32 keyMask)
          r =  KeySetMask(r0);
          debug(DEBUG_TRACE, "ARM", "arm syscall KeySetMask(0x%08X): 0x%08X", r0, r);
          r0 = r;
          break;
        case 0x4B8: {
          // Err MemChunkFree(MemPtr chunkDataP)
          void *p = r0 ? ram + r0 : NULL;
          err = MemChunkFree(p);
          debug(DEBUG_TRACE, "ARM", "arm syscall MemChunkFree(0x%04X): %d", r0, err);
          r0 = err;
          }
          break;
        case 0x4BC: {
          // MemPtr MemChunkNew(UInt16 heapID, UInt32 size, UInt16 attr)
          MemPtr p = MemChunkNew(r0, r1, r2);
          r = p ? (uint8_t *)p - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall MemChunkNew(%u, %u, 0x%04X): 0x%08X", r0, r1, r2, r);
          r0 = r;
          break;
          }
        case 0x4DC: {
          MemHandle h = r0 ? (MemHandle)(ram + r0) : NULL;
          r = MemHandleFree(h);
          debug(DEBUG_TRACE, "ARM", "arm syscall MemHandleFree(0x%08X): %d", r0, r);
          r0 = r;
          }
          break;
        case 0x4C0: {
          // Int16 MemCmp(const void *s1, const void *s2, Int32 numBytes)
          void *s1 = r0 ? (void *)(ram + r0) : NULL;
          void *s2 = r1 ? (void *)(ram + r1) : NULL;
          r = MemCmp(s1, s2, r2);
          debug(DEBUG_TRACE, "ARM", "arm syscall MemCmp(0x%08X, 0x%08X, %d): %d", r0, r1, r2, r);
          r0 = r;
          }
          break;
        case 0x4E4: {
          MemHandle h = r0 ? (MemHandle)(ram + r0) : NULL;
          uint8_t *p = MemHandleLock(h);
          r = p ? p - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall MemHandleLock(0x%08X): 0x%08X", r0, r);
          r0 = r;
          }
          break;
        case 0x500: {
          // UInt32 MemHandleSize(MemHandle h)
          MemHandle h = r0 ? (MemHandle)(ram + r0) : NULL;
          r = MemHandleSize(h);
          debug(DEBUG_TRACE, "ARM", "arm syscall MemHandleSize(0x%08X): %u", r0, r);
          r0 = r;
          }
          break;
        case 0x508:
          debug(DEBUG_TRACE, "ARM", "arm syscall MemHandleUnlock(0x%08X)", r0);
          r0 = MemHandleUnlock((MemHandle)(ram + r0));
          break;
        case 0x518: {
          // UInt16 MemHeapFlags(UInt16 heapID)
          r =  MemHeapFlags(r0);
          debug(DEBUG_TRACE, "ARM", "arm syscall MemHandleFlags(%u): 0x%04X", r0, r);
          r0 = r;
          }
          break;
        case 0x520: {
          // Err MemHeapFreeBytes(UInt16 heapID, UInt32 *freeP, UInt32 *maxP)
          UInt32 *freeP = r1 ? (UInt32 *)(ram + r1) : NULL;
          UInt32 *maxP = r2 ? (UInt32 *)(ram + r2) : NULL;
          r = MemHeapFreeBytes(r0, freeP, maxP);
          debug(DEBUG_TRACE, "ARM", "arm syscall MemHeapFreeBytes(%u, 0x%08X, 0x%08X): %d", r0, r1, r2, r);
          r0 = r;
          }
          break;
        case 0x530: {
          // MemHeapPtr (?)
          debug(DEBUG_TRACE, "ARM", "arm syscall MemHeapPtr(%u): 0x%08X", r0, 0);
          r0 = 0;
          }
          break;
        case 0x538: {
          // UInt32 DMemHeapSize(UInt16 heapID)
          r = MemHeapSize(r0);
          debug(DEBUG_TRACE, "ARM", "arm syscall MemHeapSize(%u): %u", r0, r);
          r0 = 0;
          }
          break;
        case 0x558: {
          // Err MemMove(void *dstP, const void *sP, Int32 numBytes)
          void *dstP = r0 ? ram + r0 : NULL;
          void *sP = r1 ? ram + r1 : NULL;
          err = MemMove(dstP, sP, r2);
          debug(DEBUG_TRACE, "ARM", "arm syscall MemMove(0x%08X, 0x%08X, %d): %d", r0, r1, r2, err);
          r0 = err;
          }
          break;
        case 0x560: {
          // UInt16 MemNumHeaps(void) (?)
          r0 = MemNumHeaps(0);
          debug(DEBUG_TRACE, "ARM", "arm syscall MemNumHeaps(): %d", r0);
          }
          break;
        case 0x578: {
          // Boolean MemPtrDataStorage(MemPtr p)
          void *p = r0 ? ram + r0 : NULL;
          r = MemPtrDataStorage(p);
          debug(DEBUG_TRACE, "ARM", "arm syscall MemPtrDataStorage(0x%08X): %d", r0, r);
          r0 = r;
          }
          break;
        case 0x584: {
          // MemPtr MemPtrNew(UInt32 size)
          void *p = MemPtrNew(r0);
          r = p ? (uint8_t *)p - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall MemPtrNew(%u): 0x%08X", r0, r);
          r0 = r;
          }
          break;
        case 0x58C: {
          // MemHandle MemPtrRecoverHandle(MemPtr p)
          void *p = r0 ? ram + r0 : NULL;
          MemHandle h = MemPtrRecoverHandle(p);
          r = h ? (uint8_t *)h - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall MemPtrRecoverHandle(0x%08X): 0x%08X", r0, r);
          r0 = r;
          }
          break;
        case 0x59C: {
          // UInt32 MemPtrSize(MemPtr p)
          void *p = r0 ? ram + r0 : NULL;
          r = MemPtrSize(p);
          debug(DEBUG_TRACE, "ARM", "arm syscall MemPtrSize(0x%08X): %u", r0, r);
          r0 = r;
          }
          break;
        case 0x5A4: {
          // Err MemPtrUnlock(MemPtr p)
          void *p = r0 ? ram + r0 : NULL;
          err = MemPtrUnlock(p);
          debug(DEBUG_TRACE, "ARM", "arm syscall MemPtrUnlock(0x%08X): %d", r0, err);
          r0 = err;
          }
          break;
        case 0x5A8:
          // Err MemSemaphoreRelease(Boolean writeAccess)
          r0 = errNone;
          break;
        case 0x5AC:
          // Err MemSemaphoreReserve(Boolean writeAccess)
          r0 = errNone;
          break;
        case 0x5B0: {
          // Err MemSet(void *dstP, Int32 numBytes, UInt8 value)
          void *dstP = r0 ? ram + r0 : NULL;
          err = MemSet(dstP, r1, r2);
          debug(DEBUG_TRACE, "ARM", "arm syscall MemSet(0x%08X, %d, %u): %d", r0, r1, r2, err);
          r0 = err;
          }
          break;
        case 0x5F8:
          // UInt32 PrefGetPreference(SystemPreferencesChoice choice)
          r = PrefGetPreference(r0);
          debug(DEBUG_TRACE, "ARM", "arm syscall PrefGetPreference(%u): %u", r0, r);
          r0 = r;
          break;
        case 0x610:
          // void PrefSetPreference(SystemPreferencesChoice choice, UInt32 value)
          PrefSetPreference(r0, r1);
          debug(DEBUG_TRACE, "ARM", "arm syscall PrefSetPreference(%u, %u)", r0, r1);
          break;
        case 0x770: {
          // Int32 StrAToI(const Char *str)
          char *str = r0 ? (char *)(ram + r0) : NULL;
          r = StrAToI(str);
          debug(DEBUG_TRACE, "ARM", "arm syscall StrAToI(0x%08X): %d", r0, r);
          r0 = r;
          }
          break;
        case 0x774: {
          // Int16 StrCaselessCompare(const Char *s1, const Char *s2)
          char *s1 = r0 ? (char *)(ram + r0) : NULL;
          char *s2 = r1 ? (char *)(ram + r1) : NULL;
          r = StrCaselessCompare(s1, s2);
          debug(DEBUG_TRACE, "ARM", "arm syscall StrCaselessCompare(0x%08X, 0x%08X): %d", r0, r1, r);
          r0 = r;
          }
          break;
        case 0x778: {
          // Char *StrCat(Char *dst, const Char *src)
          char *s1 = r0 ? (char *)(ram + r0) : NULL;
          char *s2 = r1 ? (char *)(ram + r1) : NULL;
          char *s = StrCat(s1, s2);
          r = s ? (uint8_t *)s - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall StrCat(0x%08X, 0x%08X): 0x%08X", r0, r1, r);
          r0 = r;
          }
          break;
        case 0x77C: {
          // Char *StrChr(const Char *str, WChar chr)
          char *str = r0 ? (char *)(ram + r0) : NULL;
          char *s = StrChr(str, r1);
          r = s ? (uint8_t *)s - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall StrChr(0x%08X, %d): 0x%08X", r0, r1, r);
          r0 = r;
          }
          break;
        case 0x780: {
          // Int16 StrCompare(const Char *s1, const Char *s2)
          char *s1 = r0 ? (char *)(ram + r0) : NULL;
          char *s2 = r1 ? (char *)(ram + r1) : NULL;
          r = StrCompare(s1, s2);
          debug(DEBUG_TRACE, "ARM", "arm syscall StrCompare(0x%08X, 0x%08X): %d", r0, r1, r);
          r0 = r;
          }
          break;
        case 0x788: {
          // Char *StrCopy(Char *dst, const Char *src)
          void *dst = r0 ? ram + r0 : NULL;
          void *src = r1 ? ram + r1 : NULL;
          char *s = StrCopy(dst, src);
          r = s ? (uint8_t *)s - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall StrCopy(0x%08X, 0x%08X): 0x%08X", r0, r1, r);
          r0 = r;
          }
          break;
        case 0x790: {
          // Char *StrIToA(Char *s, Int32 i)
          void *s = r0 ? ram + r0 : NULL;
          char *p = StrIToA(s, r1);
          r = p ? (uint8_t *)p - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall StrIToA(0x%08X, %d): 0x%08X", r0, r1, r);
          r0 = r;
          }
          break;
        case 0x798: {
          // UInt16 StrLen(const Char *src)
          void *src = r0 ? ram + r0 : NULL;
          r = StrLen(src);
          debug(DEBUG_TRACE, "ARM", "arm syscall StrLen(0x%08X): %u", r0, r);
          r0 = r;
          }
          break;
        case 0x7B0: {
          // Char *StrNCopy(Char *dst, const Char *src, Int16 n)
          char *dst = r0 ? (char *)(ram + r0) : NULL;
          char *src = r1 ? (char *)(ram + r1) : NULL;
          char *s = StrNCopy(dst, src, r2);
          r = s ? (uint8_t *)s - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall StrNCopy(0x%08X, 0x%08X, %d): 0x%08X", r0, r1, r2, r);
          r0 = r;
          }
          break;
        case 0x7B4:
        case 0x7C0: {
          // Int16 StrPrintF(Char *s, const Char *formatStr, ...)
          // Int16 StrVPrintF(Char *s, const Char *formatStr, _Palm_va_list arg)
          char *s = r0 ? (char *)(ram + r0) : NULL;
          char *f = r1 ? (char *)(ram + r1) : NULL;
          int vararg = function == 0x7C0;
          Int16 res = 0;
          if (s && f) {
            int i, j = 0, t = 0, sz = 0, arglen = 0;
            uint32_t arg, v_arg;
            char *p, *q, fmt[16];
            if (vararg) {
              v_arg = r2;
            } else {
              v_arg = 2;
            }
            for (i = 0, p = s; f[i]; i++) {
              switch (t) {
                case 0:
                  if (f[i] == '%') {
                    j = 0;
                    fmt[j++] = f[i];
                    arglen = -1;
                    sz = 4;
                    t = 1;
                  } else {
                    *p++ = f[i];
                  }
                  break;
                case 1:
                  switch (f[i]) {
                    case 'h':
                    case 'H':
                      fmt[j++] = f[i];
                      sz = 2;
                      break;
                    case 'l':
                    case 'L':
                      fmt[j++] = f[i];
                      sz = 8;
                      break;
                    case 'd':
                    case 'i':
                    case 'u':
                    case 'x':
                    case 'X':
                      if (vararg) {
                        switch (sz) {
                          case 1:  arg = READ16(v_arg) & 0xff; v_arg += 2; break;
                          case 2:  arg = READ16(v_arg); v_arg += 2; break;
                          case 4:  arg = READ32(v_arg); v_arg += 4; break;
                          case 8:  arg = READ32(v_arg); v_arg += 4; arg = READ32(v_arg); v_arg += 4; break;
                          default: arg = READ16(v_arg); v_arg += 2; break;
                        }
                      } else {
                        switch (sz) {
                          case 1:  arg = ARG16() & 0xff; break;
                          case 2:  arg = ARG16(); break;
                          case 4:  arg = ARG32(); break;
                          case 8:  arg = ARG32(); arg = ARG32(); break;
                          default: arg = ARG16(); break;
                        }
                      }
                      fmt[j++] = f[i];
                      fmt[j] = 0;
                      sys_sprintf(p, fmt, arg);
                      p += sys_strlen(p);
                      t = 0;
                      break;
                    case 'c':
                    case 'C':
                      if (vararg) {
                        arg = READ16(v_arg) & 0xff;
                        v_arg += 2;
                      } else {
                        arg = ARG16() & 0xff;
                      }
                      fmt[j++] = f[i];
                      fmt[j] = 0;
                      sys_sprintf(p, fmt, arg);
                      p += sys_strlen(p);
                      t = 0;
                      break;
                    case 's':
                      if (vararg) {
                        arg = READ32(v_arg);
                        v_arg += 4;
                      } else {
                        arg = ARG32();
                      }
                      q = (char *)(ram + arg);
                      fmt[j++] = f[i];
                      fmt[j] = 0;
                      if (arglen < 0) {
                        sys_sprintf(p, fmt, q);
                      } else {
                        sys_sprintf(p, fmt, arglen, q);
                      }
                      p += sys_strlen(p);
                      t = 0;
                      break;
                    case '*':
                      if (vararg) {
                        arglen = READ16(v_arg);
                        v_arg += 2;
                      } else {
                        arglen = ARG16();
                      }
                      break;
                    case '%':
                      *p++ = f[i];
                      t = 0;
                      break;
                    default:
                      fmt[j++] = f[i];
                      break;
                  }
                  break;
              }
            }
            *p = 0;
            res = sys_strlen(s);
          }
          if (vararg) {
            debug(DEBUG_TRACE, "ARM", "arm syscall StrVPrintF(\"%s\", \"%s\", 0x%08X): %d", s, f, r2, res);
          } else {
            debug(DEBUG_TRACE, "ARM", "arm syscall StrPrintF(\"%s\", \"%s\", ...): %d", s, f, res);
          }
          r0 = res;
          }
          break;
        case 0x7B8: {
          // Char *StrStr(const Char *str, const Char *token)
          void *str = r0 ? ram + r0 : NULL;
          void *token = r1 ? ram + r1 : NULL;
          char *s = StrStr(str, token);
          r = s ? (uint8_t *)s - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall StrStr(0x%08X, 0x%08X): 0x%08X", r0, r1, r);
          r0 = r;
          }
          break;
        case 0x800: {
          // Err SysCurAppDatabase(LocalID *dbIDP)
          LocalID *dbIDP = r0 ? (LocalID *)(ram + r0) : NULL;
          err = SysCurAppDatabase(NULL, dbIDP);
          debug(DEBUG_TRACE, "ARM", "arm syscall SysCurAppDatabase(0x%08X): %d", r0, err);
          r0 = err;
          }
          break;
        case 0x804: {
          // Err SysCurAppDatabaseV40(UInt16 *cardNoP, LocalID *dbIDP)
          UInt16 *cardNoP = r0 ? (UInt16 *)(ram + r0) : NULL;
          LocalID *dbIDP = r1 ? (LocalID *)(ram + r1) : NULL;
          err = SysCurAppDatabase(cardNoP, dbIDP);
          debug(DEBUG_TRACE, "ARM", "arm syscall SysCurAppDatabaseV40(0x%08X, 0x%08X): %u", r0, r1, err);
          r0 = err;
          }
          break;
        case 0x81C:
          // In PalmOS 6, SysEventAvail is an alias to EvtSysEventAvail
          // Boolean EvtSysEventAvail(Boolean ignorePenUps)
          r = EvtSysEventAvail(r0);
          //debug(DEBUG_TRACE, "ARM", "arm syscall SysEventAvail(%d): %d", r0, r);
          r0 = r;
          break;
        case 0x824:
          // #define SysEventGet(eventP, timeOut) EvtGetEvent((EventType *)eventP, timeOut)
          if (r0) {
            EventType event;
            EvtGetEvent(&event, r1);
            debug(DEBUG_TRACE, "ARM", "arm syscall EvtGetEvent(0x%08X [%d], %d)", r0, event.eType, r1);
            uint8_t *p = (uint8_t  *)(ram + r0);
            put4l(event.eType, p, 0);
            put1(event.penDown, p, 4);
            put4l(event.tapCount, p, 8);
            put2l(event.screenX, p, 12);
            put2l(event.screenY, p, 14);
            // XXX encode rest of EventType structure
          } else {
            debug(DEBUG_TRACE, "ARM", "arm syscall EvtGetEvent(0x%08X, %d)", r0, r1);
          }
          break;
        case 0x82C: {
          // Err SysFindModule(UInt32 dbType, UInt32 dbCreator, UInt16 rsrcID, UInt32 flags, UInt32 *refNumP)
          pumpkin_id2s(r0, st);
          pumpkin_id2s(r1, st2);
          uint32_t addr = READ32(sp);
          WRITE32(addr, 9); // XXX simulating a module with ID 9 for testing
          r = errNone;
          debug(DEBUG_TRACE, "ARM", "arm syscall SysFindModule(type='%s', creator='%s', id=%u, flags=0x%08X, refNumP=0x%08X [%u]): %d", st, st2, r2, r3, addr, READ32(addr), r);
          r0 = r;
          }
          break;
        case 0x834: {
          // SysAppInfoPtr SysGetAppInfo(SysAppInfoPtr *uiAppPP, SysAppInfoPtr *actionCodeAppPP)
          // XXX uiAppPP and actionCodeAppPP ignored
          emu_state_t *state = pumpkin_get_local_storage(emu_key);
          r = state->sysAppInfoStart;
          debug(DEBUG_TRACE, "ARM", "arm syscall SysGetAppInfo(0x%08X, 0x%08X): 0x%08X", r0, r1, r);
          r0 = r;
          }
          break;
        case 0x838: {
          // Err SysGetEntryAddresses(UInt32 refNum, UInt32 entryNumStart, UInt32 entryNumEnd, void **addressesP)
          r = sysErrParamErr;
          if (r3 && r2 >= r1) {
            if (r0 == 9) {
              for (uint32_t i = 0; i < r2 - r1 + 1; i++) {
                WRITE32(r3 + i*4, 0x00000000);
              }
              r = errNone;
            }
          }
          debug(DEBUG_TRACE, "ARM", "arm syscall SysGetEntryAddresses(refNum=%u, entryNumStart=%u, entryNumEnd=%u, addressesP=0x%08X): %d", r0, r1, r2, r3, r);
          r0 = r;
          }
          break;
        case 0x84C:
          // Boolean SysHandleEvent(EventPtr eventP)
          if (r0) {
            EventType event;
            MemSet(&event, sizeof(EventType), 0);
            uint8_t *p = (uint8_t  *)(ram + r0);
            uint8_t u8;
            uint32_t u32;
            get4l(&u32, p, 0);
            event.eType = u32; // XXX 32 -> 16 bits
            get1(&event.penDown, p, 4);
            get1(&u8, p, 8);
            event.tapCount = u8;
            get2l((uint16_t *)&event.screenX, p, 12);
            get2l((uint16_t *)&event.screenY, p, 14);
            // XXX decode rest of EventType structure
            r = SysHandleEvent(&event);
            debug(DEBUG_TRACE, "ARM", "arm syscall SysHandleEvent(0x%08X [%d]): %d", r0, event.eType, r);
            r0 = r;
          }
          break;
        case 0x87C: {
          // https://wiki.palmoid.com/doku.php?id=syslinkerstub
          // void SysLinkerStub(const SysModuleDescriptorType *moduleP, UInt32 clientID, void **dispatchTablePP)
          debug(DEBUG_TRACE, "ARM", "arm syscall SysLinkerStub(moduleP=0x%08X, clientID=%u, dispatchTablePP=0x%08X)", r0, r1, r2);
          if (r0) {
            SysModuleDescriptorType *mod = (SysModuleDescriptorType *)(ram + r0);
            pumpkin_id2s(mod->dbType, st);
            debug(DEBUG_TRACE, "ARM", "module dbType '%s'", st);
            pumpkin_id2s(mod->dbCreator, st);
            debug(DEBUG_TRACE, "ARM", "module dbCreator '%s'", st);
            debug(DEBUG_TRACE, "ARM", "module revision %u", mod->revision);
            debug(DEBUG_TRACE, "ARM", "module entries %u", mod->entries);
            pumpkin_id2s(mod->rsrcTypeData0, st);
            debug(DEBUG_TRACE, "ARM", "module rsrcTypeData0 '%s'", st);
            pumpkin_id2s(mod->rsrcTypeCode0, st);
            debug(DEBUG_TRACE, "ARM", "module rsrcTypeCode0 '%s'", st);
            pumpkin_id2s(mod->rsrcTypeCode1, st);
            debug(DEBUG_TRACE, "ARM", "module rsrcTypeCode1 '%s'", st);
            debug(DEBUG_TRACE, "ARM", "module rsrcIDData0 %u", mod->rsrcIDData0);
            debug(DEBUG_TRACE, "ARM", "module rsrcIDCode0 %u", mod->rsrcIDCode0);
            debug(DEBUG_TRACE, "ARM", "module rsrcIDCode1 %u", mod->rsrcIDCode1);
          }
          }
          break;
        case 0x880: {
          // Err SysLoadModule(UInt32 dbType, UInt32 dbCreator, UInt16 rsrcID, UInt32 flags, UInt32 *refNumP)
          pumpkin_id2s(r0, st);
          pumpkin_id2s(r1, st2);
          uint32_t addr = READ32(sp);
          WRITE32(addr, 9); // XXX simulating a module with ID 9 for testing
          r = errNone;
          debug(DEBUG_TRACE, "ARM", "arm syscall SysLoadModule(type='%s', creator='%s', id=%u, flags=0x%08X, refNumP=0x%08X [%u]): %d", st, st2, r2, r3, addr, READ32(addr), r);
          r0 = r;
          }
          break;
        case 0x8B8:
          // Int16 SysRandom(Int32 newSeed)
          r = SysRandom(r0);
          debug(DEBUG_TRACE, "ARM", "arm syscall SysRandom(%d): %d", r0, r);
          r0 = r;
          break;
        case 0x8E8:
          // Err SysTaskDelay(Int32 delay)
          // in ARM syscall, SysTaskDelay() accepts delay in milliseconds, not ticks
          r = SysTaskDelayMs(r0);
          debug(DEBUG_TRACE, "ARM", "arm syscall SysTaskDelay(%d): %d", r0, r);
          r0 = r;
          break;
        case 0x8F4:
          // UInt16 SysTicksPerSecond(void)
          r0 = SysTicksPerSecondMs(); // XXX is it ticks or ms ?
          debug(DEBUG_TRACE, "ARM", "arm syscall SysTicksPerSecond(): %u", r0);
          break;
        case 0x924:
          // UInt32 TimGetSeconds(void)
          r0 = TimGetSeconds();
          debug(DEBUG_TRACE, "ARM", "arm syscall TimGetSecods(): %u", r0);
          break;
        case 0x928:
          // UInt32 TimGetTicks(void)
          // in ARM syscall, TimGetTicks() returns milliseconds, not ticks
          r0 = TimGetTicksMs();
          //debug(DEBUG_TRACE, "ARM", "arm syscall TimGetTicks(): %u", r0);
          break;
        case 0x92C: {
          // void TimSecondsToDateTime(UInt32 seconds, DateTimeType *dateTimeP)
          DateTimeType *dateTimeP = (DateTimeType *)(ram + r1);
          TimSecondsToDateTime(r0, dateTimeP);
          debug(DEBUG_TRACE, "ARM", "arm syscall TimSecondsToDateTime(%u, 0x%08X)", r0, r1);
          }
          break;
        case 0xA3C: {
          // Err VFSDirCreate(UInt16 volRefNum, const Char *dirNameP)
          err = VFSDirCreate(r0, strArg(r1));
          debug(DEBUG_TRACE, "ARM", "arm syscall VFSDirCreate(%u, 0x%08X [%s]): %d", r0, r1, strArg(r1), err);
          r0 = err;
          }
          break;
        case 0xA40: {
          // Err VFSDirEntryEnumerate(FileRef dirRef, UInt32 *dirEntryIteratorP, FileInfoType *infoP)
          uint32_t proxyP = r0;
          UInt32 *dirEntryIteratorP = (UInt32 *)(ram + r1);
          FileRefProxy *proxy = (FileRefProxy *)(ram + proxyP);
          r = vfsErrFileBadRef;
          if (proxy && proxy->magic == FILEREF_MAGIC) {
            uint32_t addr = r2;
            FileInfoType info;
            uint32_t nameP;
            get4l(&nameP, ram, addr + 4);
            info.nameP = nameP ? (char *)ram + nameP : NULL;
            get2l(&info.nameBufLen, ram, addr + 8);
            r = VFSDirEntryEnumerate(proxy->ref, dirEntryIteratorP, &info);
            put4l(info.attributes, ram, addr);
          }
          debug(DEBUG_TRACE, "ARM", "arm syscall VFSDirEntryEnumerate(0x%08X, 0x%08X [%d], 0x%08X): %d", r0, r1, *dirEntryIteratorP, r2, r);
          r0 = r;
          }
          break;
        case 0xA54: {
          // Err VFSFileClose(FileRef fileRef)
          uint32_t proxyP = r0;
          FileRefProxy *proxy = (FileRefProxy *)(ram + proxyP);
          r = vfsErrFileBadRef;
          if (proxy && proxy->magic == FILEREF_MAGIC) {
            r = VFSFileClose(proxy->ref);
            proxy->magic = 0;
            if (proxy) pumpkin_heap_free(proxy, "FileProxy");
          }
          debug(DEBUG_TRACE, "ARM", "arm syscall VFSFileClose(0x%08X): %d", r0, r);
          r0 = r;
          }
          break;
        case 0xA58: {
          // Err VFSFileCreate(UInt16 volRefNum, const Char *pathNameP)
          char *name = (char *)(ram + r1);
          r = VFSFileCreate(r0, name);
          debug(DEBUG_TRACE, "ARM", "arm syscall VFSFileCreate(%u, \"%s\"): %d", r0, name, r);
          r0 = r;
          }
          break;
        case 0xA68: {
          // Err VFSFileDelete(UInt16 volRefNum, const Char *pathNameP)
          char *name = (char *)(ram + r1);
          r = VFSFileDelete(r0, name);
          debug(DEBUG_TRACE, "ARM", "arm syscall VFSFileDelete(%u, \"%s\"): %d", r0, name, r);
          r0 = r;
          }
          break;
        case 0xA78: {
          // Err VFSFileOpen(UInt16 volRefNum, const Char *pathNameP, UInt16 openMode, FileRef *fileRefP)
          char *name = (char *)(ram + r1);
          uint32_t fileRefP = r3;
          FileRef fileRef = NULL;
          r = VFSFileOpen(r0, name, r2, fileRefP ? &fileRef : NULL);
          if (fileRefP) {
            FileRefProxy *proxy = pumpkin_heap_alloc(sizeof(FileRefProxy), "FileProxy");
            if (proxy) {
              proxy->magic = FILEREF_MAGIC;
              proxy->ref = fileRef;
              put4l((uint8_t *)proxy - ram, ram, fileRefP);
            }
          }
          debug(DEBUG_TRACE, "ARM", "arm syscall VFSFileOpen(%u, \"%s\", 0x%04X, 0x%08X): %d", r0, name, r2, r3, r);
          r0 = r;
          }
          break;
        case 0xA7C: {
          // Err VFSFileRead(FileRef fileRef, UInt32 numBytes, void *bufP, UInt32 *numBytesReadP)
          uint32_t proxyP = r0;
          FileRefProxy *proxy = (FileRefProxy *)(ram + proxyP);
          UInt32 nread = 0;
          r = vfsErrFileBadRef;
          if (proxy && proxy->magic == FILEREF_MAGIC) {
            void *bufP = (void *)(ram + r2);
            UInt32 *numBytesReadP = r3 ? (UInt32 *)(ram + r3) : NULL;
            r = VFSFileRead(proxy->ref, r1, bufP, &nread);
            if (numBytesReadP) *numBytesReadP = nread;
          }
          debug(DEBUG_TRACE, "ARM", "arm syscall VFSFileRead(0x%08X, %u, 0x%08X, 0x%08X [%u]): %d",
            r0, r1, r2, r3, nread, r);
          r0 = r;
          }
          break;
        case 0xA8C: {
          // Err VFSFileSeek(FileRef fileRef, FileOrigin origin, Int32 offset)
          uint32_t proxyP = r0;
          FileRefProxy *proxy = (FileRefProxy *)(ram + proxyP);
          r = vfsErrFileBadRef;
          if (proxy && proxy->magic == FILEREF_MAGIC) {
            r = VFSFileSeek(proxy->ref, r1, r2);
          }
          debug(DEBUG_TRACE, "ARM", "arm syscall VFSFileSeek(0x%08X, %u, %d): %d", r0, r1, r2, r);
          r0 = r;
          }
          break;
        case 0xA98: {
          // Err VFSFileSize(FileRef fileRef, UInt32 *fileSizeP)
          uint32_t proxyP = r0;
          FileRefProxy *proxy = (FileRefProxy *)(ram + proxyP);
          r = vfsErrFileBadRef;
          if (proxy && proxy->magic == FILEREF_MAGIC) {
            UInt32 *fileSizeP = r1 ? (UInt32 *)(ram + r1) : NULL;
            r = VFSFileSize(proxy->ref, fileSizeP);
          }
          debug(DEBUG_TRACE, "ARM", "arm syscall VFSFileSize(0x%08X, 0x%08X): %d", r0, r1, r);
          r0 = r;
          }
          break;
        case 0xA9C: {
          // Err VFSFileTell(FileRef fileRef, UInt32 *filePosP)
          uint32_t proxyP = r0;
          FileRefProxy *proxy = (FileRefProxy *)(ram + proxyP);
          r = vfsErrFileBadRef;
          if (proxy && proxy->magic == FILEREF_MAGIC) {
            UInt32 *filePosP = r1 ? (UInt32 *)(ram + r1) : NULL;
            r = VFSFileTell(proxy->ref, filePosP);
          }
          debug(DEBUG_TRACE, "ARM", "arm syscall VFSFileTell(0x%08X, 0x%08X): %d", r0, r1, r);
          r0 = r;
          }
          break;
        case 0xAA0: {
          // Err VFSFileWrite(FileRef fileRef, UInt32 numBytes, const void *dataP, UInt32 *numBytesWrittenP)
          uint32_t proxyP = r0;
          FileRefProxy *proxy = (FileRefProxy *)(ram + proxyP);
          r = vfsErrFileBadRef;
          if (proxy && proxy->magic == FILEREF_MAGIC) {
            void *bufP = (void *)(ram + r2);
            UInt32 *numBytesWrittenP = (UInt32 *)(ram + r3);
            r = VFSFileWrite(proxy->ref, r1, bufP, numBytesWrittenP);
          }
          debug(DEBUG_TRACE, "ARM", "arm syscall VFSFileWrite(0x%08X, %u, 0x%08X, 0x%08X): %d", r0, r1, r2, r3, r);
          r0 = r;
          }
          break;
        case 0xACC: {
          // Err VFSVolumeEnumerate(UInt16 *volRefNumP, UInt32 *volIteratorP)
          UInt16 *volRefNumP = r0 ? (UInt16 *)(ram + r0) : NULL;
          UInt32 *volIteratorP = r1 ? (UInt32 *)(ram + r1) : NULL;
          r = VFSVolumeEnumerate(volRefNumP, volIteratorP);
          debug(DEBUG_TRACE, "ARM", "arm syscall VFSVolumeEnumerate(0x%08X, 0x%08X): %d", r0, r1, r);
          r0 = r;
          }
          break;
        case 0xAD4: {
          // Err VFSVolumeGetLabel(UInt16 volRefNum, Char *labelP, UInt16 bufLen)
          char *labelP = r1 ? (char *)(ram + r1) : NULL;
          r = VFSVolumeGetLabel(r0, labelP, r2);
          debug(DEBUG_TRACE, "ARM", "arm syscall VFSVolumeGetLabel(%d, 0x%08X, %u): %d", r0, r1, r2, r);
          r0 = r;
          }
          break;
        case 0xAD8: {
          // Err VFSVolumeInfo(UInt16 volRefNum, VolumeInfoType *volInfoP) (same struct layout on ARM and host)
          err = VFSVolumeInfo(r0, r1 ? (VolumeInfoType *)(ram + r1) : NULL);
          debug(DEBUG_TRACE, "ARM", "arm syscall VFSVolumeInfo(%u, 0x%08X): %d", r0, r1, err);
          r0 = err;
          }
          break;
        case 0xAE4: {
          // Err VFSVolumeSize(UInt16 volRefNum, UInt32 *volumeUsedP, UInt32 *volumeTotalP)
          UInt32 *volumeUsedP = r1 ? (UInt32 *)(ram + r1) : NULL;
          UInt32 *volumeTotalP = r2 ? (UInt32 *)(ram + r2) : NULL;
          r = VFSVolumeSize(r0, volumeUsedP, volumeTotalP);
          debug(DEBUG_TRACE, "ARM", "arm syscall VFSVolumeSize(%d, 0x%08X, 0x%08X): %d", r0, r1, r2, r);
          r0 = r;
          }
          break;
        case 0xAF4: {
          // void WinCopyRectangle(WinHandle srcWin, WinHandle dstWin, const RectangleType *srcRect, Coord dstX, Coord dstY, WinDrawOperation mode)
          WinHandle srcWin = r0 ? (WinHandle)(ram + r0) : NULL;
          WinHandle dstWin = r1 ? (WinHandle)(ram + r1) : NULL;
          RectangleType *srcRect = r1 ? (RectangleType *)(ram + r2) : NULL;
          Coord dstX = r3;
          Coord dstY = *(int16_t *)(ram + sp);
          WinDrawOperation mode = *(int8_t *)(ram + sp + 4);
          WinCopyRectangle(srcWin, dstWin, srcRect, dstX, dstY, mode);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinCopyRectangle(0x%08X, 0x%08X, 0x%08X [%d,%d,%d,%d], %d, %d, %d)",
            r0, r1, r2, srcRect ? srcRect->topLeft.x : 0, srcRect ? srcRect->topLeft.y : 0, srcRect ? srcRect->extent.x : 0, srcRect ? srcRect->extent.y : 0,
            dstX, dstY, mode);
          }
          break;
        case 0xAF8: {
          // WinHandle WinCreateBitmapWindow(BitmapType *bitmapP, UInt16 *error)
          BitmapType *bmp = r0 ? (BitmapType *)(ram + r0) : NULL;
          UInt16 *error = r1 ? (UInt16 *)(ram + r1) : NULL;
          WinHandle wh = WinCreateBitmapWindow(bmp, error);
          r = wh ? (uint8_t *)wh - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall WinCreateBitmapWindow(0x%08X, 0x%08X): 0x%08X", r0, r1, r);
          r0 = r;
          }
          break;
        case 0xAFC: {
          // WinHandle WinCreateOffscreenWindow(Coord width, Coord height, WindowFormatType format, UInt16 *error)
          UInt16 *error = r3 ? (UInt16 *)(ram + r3) : NULL;
          WinHandle wh = WinCreateOffscreenWindow(r0, r1, r2, error);
          r = wh ? (uint8_t *)wh - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall WinCreateOffscreenWindow(%d, %d, %d, 0x%08X): 0x%08X", r0, r1, r2, r3, r);
          r0 = r;
          }
          break;
        case 0xB04: {
          // void WinDeleteWindow(WinHandle winHandle, Boolean eraseIt)
          WinHandle wh = r0 ? (WinHandle)(ram + r0) : NULL;
          WinDeleteWindow(wh, r1);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinDeleteWindow(0x%08X, %d)", r0, r1);
          }
          break;
        case 0xB10: {
          // void WinDrawBitmap(BitmapType *bitmapP, Coord x, Coord y)
          BitmapType *bitmapP = r0 ? (BitmapType *)(ram + r0) : NULL;
          WinDrawBitmap(bitmapP, r1, r2);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinDrawBitmap(0x%08X, %d, %d)", r0, r1, r2);
          }
          break;
        case 0xB14:
          // void WinDrawChar(WChar theChar, Coord x, Coord y)
          debug(DEBUG_TRACE, "ARM", "arm syscall WinDrawChar('%c', %d, %d)", r0 & 0xff, r1, r2);
          WinDrawChar(r0, r1, r2);
          break;
        case 0xB18: {
          // void WinDrawChars(const Char *chars, Int16 len, Coord x, Coord y)
          char *chars = (char *)(ram + r0);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinDrawChars(0x%08X \"%.*s\", %d, %d, %d)", r0, r1, chars, r1, r2, r3);
          WinDrawChars(chars, r1, r2, r3);
          }
          break;
        case 0xB28:
          // void WinDrawLine(Coord x1, Coord y1, Coord x2, Coord y2)
          WinDrawLine(r0, r1, r2, r3);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinDrawLine(%d, %d, %d, %d)", r0, r1, r2, r3);
          break;
        case 0xB58:
          // void WinEraseWindow(void)
          WinEraseWindow();
          debug(DEBUG_TRACE, "ARM", "arm syscall WinEraseWindow()");
          break;
        case 0xB68: {
          // BitmapType *WinGetBitmap(WinHandle winHandle)
          WinHandle wh = r0 ? (WinHandle)(ram + r0) : NULL;
          BitmapType *bmp = WinGetBitmap(wh);
          r = bmp ? (uint8_t *)bmp - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall WinGetBitmap(0x%08X): 0x%08X", r0, r);
          r0 = r;
          }
          break;
        case 0xB70: {
          // void WinGetDisplayExtent(Coord *extentX, Coord *extentY)
          Coord *extentX = r0 ? (Coord *)(ram + r0) : NULL;
          Coord *extentY = r1 ? (Coord *)(ram + r1) : NULL;
          WinGetDisplayExtent(extentX, extentY);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinGetDisplayExtent(0x%08X, 0x%08X)", r0, r1);
          }
          break;
        case 0xB74: {
          // WinHandle WinGetDisplayWindow(void)
          WinHandle wh = WinGetDisplayWindow();
          r0 = wh ? (uint8_t *)wh - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall WinGetDisplayWindow(): 0x%08X", r0);
          }
          break;
        case 0xB78: {
          // WinHandle WinGetDrawWindow(void)
          WinHandle wh = WinGetDrawWindow();
          r0 = wh ? (uint8_t *)wh - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall WinGetDrawWindow(): 0x%08X", r0);
          }
          break;
        case 0xBD0: {
          // void WinPaintChars(const Char *chars, Int16 len, Coord x, Coord y)
          char *chars = r0 ? (char *)(ram + r0) : NULL;
          WinPaintChars(chars, r1, r2, r3);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinPaintChars(0x%08X \"%.*s\" , %d, %d, %d)", r0, r1, chars, r1, r2, r3);
          }
          break;
        case 0xBE4: {
          // void WinPaintRectangle(const RectangleType *rP, UInt16 cornerDiam)
          RectangleType *rP  = r0 ? (RectangleType *)(ram + r0) : NULL;
          WinPaintRectangle(rP, r1);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinPaintRectangle(0x%08X [%d,%d,%d,%d], %u)",
            r0, rP ? rP->topLeft.x : 0, rP ? rP->topLeft.y : 0, rP ? rP->extent.x : 0, rP ? rP->extent.y : 0, r1);
          }
          break;
        case 0xBF0:
          // void WinPopDrawState(void)
          WinPopDrawState();
          debug(DEBUG_TRACE, "ARM", "arm syscall WinPopDrawState()");
          break;
        case 0xBF4:
          // void WinPushDrawState(void)
          WinPushDrawState();
          debug(DEBUG_TRACE, "ARM", "arm syscall WinPushDrawState()");
          break;
        case 0xC14: {
          // Err WinScreenMode(WinScreenModeOperation operation, UInt32 *widthP, UInt32 *heightP, UInt32 *depthP, Boolean *enableColorP)
          UInt32 *widthP  = r1 ? (UInt32 *)(ram + r1) : NULL;
          UInt32 *heightP = r2 ? (UInt32 *)(ram + r2) : NULL;
          UInt32 *depthP  = r3 ? (UInt32 *)(ram + r3) : NULL;
          uint32_t addr = *(uint32_t *)(ram + sp);
          Boolean *enableColorP = addr ? (Boolean *)(ram + addr) : NULL;
          r = WinScreenMode(r0, widthP, heightP, depthP, enableColorP);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinScreenMode(%d, 0x%08X [%u], 0x%08X [%u], 0x%08X [%u], 0x%08X [%d]): %d",
            r0, r1, widthP ? *widthP : 0, r2, heightP ? *heightP : 0, r3, depthP ? *depthP : 0, addr, enableColorP ? *enableColorP : 0, r);
          r0 = r;
          }
          break;
        case 0xC24:
          // IndexedColorType WinSetBackColor(IndexedColorType backColor)
          r = WinSetBackColor(r0);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinSetBackColor(%d): %d", r0, r);
          r0 = r;
          break;
        case 0xC34:
          // WinDrawOperation WinSetDrawMode(WinDrawOperation newMode)
          r = WinSetDrawMode(r0);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinSetDrawMode(%d): %d", r0, r);
          r0 = r;
          break;
        case 0xC38: {
          // WinHandle WinSetDrawWindow(WinHandle winHandle)
          WinHandle wh = r0 ? (WinHandle)(ram + r0) : NULL;
          wh = WinSetDrawWindow(wh);
          r = wh ? (uint8_t *)wh - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall WinSetDrawWindow(0x%08X): 0x%08X", r0, r);
          r0 = r;
          }
          break;
        case 0xC3C:
          // IndexedColorType WinSetForeColor(IndexedColorType backColor)
          r = WinSetForeColor(r0);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinSetForeColor(%d): %d", r0, r);
          r0 = r;
          break;
        case 0xC40: {
          // void WinSetForeColorRGB(const RGBColorType* newRgbP, RGBColorType* prevRgbP)
          RGBColorType *newRgb  = r0 ? (RGBColorType *)(ram + r0) : NULL;
          RGBColorType *prevRgb = r1 ? (RGBColorType *)(ram + r1) : NULL;
          WinSetForeColorRGB(newRgb, prevRgb);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinSetForeColorRGB(0x%08X [%d,%d,%d], 0x%08X [%d,%d,%d])",
            r0, newRgb ? newRgb->r : 0, newRgb ? newRgb->r : 0, newRgb ? newRgb->r : 0,
            r1, prevRgb ? prevRgb->r : 0, prevRgb ? prevRgb->r : 0, prevRgb ? prevRgb->r : 0);
          }
          break;
        case 0xC4C:
          // IndexedColorType WinSetTextColor(IndexedColorType backColor)
          r = WinSetTextColor(r0);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinSetTextColor(%d): %d", r0, r);
          r0 = r;
          break;
        case 0xC50: {
          // void WinSetTextColorRGB(const RGBColorType* newRgbP, RGBColorType* prevRgbP)
          RGBColorType *newRgb  = r0 ? (RGBColorType *)(ram + r0) : NULL;
          RGBColorType *prevRgb = r1 ? (RGBColorType *)(ram + r1) : NULL;
          WinSetTextColorRGB(newRgb, prevRgb);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinSetTextColorRGB(0x%08X [%d,%d,%d], 0x%08X [%d,%d,%d])",
            r0, newRgb ? newRgb->r : 0, newRgb ? newRgb->r : 0, newRgb ? newRgb->r : 0,
            r1, prevRgb ? prevRgb->r : 0, prevRgb ? prevRgb->r : 0, prevRgb ? prevRgb->r : 0);
          }
          break;
        case 0xC68: {
          // BitmapTypeV3 *BmpCreateBitmapV3(const BitmapType *bitmapP, UInt16 density, const void *bitsP, const ColorTableType *colorTableP)
          BitmapType *bmp = r0 ? (BitmapType *)(ram + r0) : NULL;
          void *bitsP = r2 ? ram + r2 : NULL;
          ColorTableType *colorTableP = r3 ? (ColorTableType *)(ram + r3) : NULL;
          BitmapTypeV3 *bmp1 = BmpCreateBitmapV3(bmp, r1, bitsP, colorTableP);
          r = bmp1 ? (uint8_t *)bmp1 - ram : 0;
          debug(DEBUG_TRACE, "ARM", "arm syscall BmpCreateBitmapV3(0x%08X, %u, 0x%08X, 0x%08X): 0x%08X", r0, r1, r2, r3, r);
          r0 = r;
          }
          break;
        case 0xC8C:
          // UInt16 WinGetCoordinateSystem(void)
          r0 = WinGetCoordinateSystem();
          debug(DEBUG_TRACE, "ARM", "arm syscall WinGetCoordinateSystem(): %u", r0);
          break;
        case 0xC90: {
          // Err WinGetSupportedDensity(UInt16 *densityP)
          UInt16 *densityP = r0 ? (UInt16 *)(ram + r0) : NULL;
          r = WinGetSupportedDensity(densityP);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinGetSupportedDensity(0x%08X [%u]): %d", r0, densityP ? *densityP : 0, r);
          r0 = r;
          }
          break;
        case 0xC98:
          // UInt16 WinSetCoordinateSystem(UInt16 coordSys)
          r = WinSetCoordinateSystem(r0);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinSetCoordinateSystem(%u): %u", r0, r);
          r0 = r;
          break;
        case 0xC9C:
          // void WinScalePoint(PointType *pointP, Boolean ceiling)
          if (r0) WinScalePoint((PointType *)(ram + r0), r1 != 0);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinScalePoint(0x%08X, %d)", r0, r1);
          break;
        case 0xCA0:
          // void WinScaleRectangle(RectangleType *rectP)
          if (r0) WinScaleRectangle((RectangleType *)(ram + r0));
          debug(DEBUG_TRACE, "ARM", "arm syscall WinScaleRectangle(0x%08X)", r0);
          break;
        case 0xCA4: {
          // Err WinScreenGetAttribute(WinScreenAttrType selector, UInt32 *attrP)
          Err err = WinScreenGetAttribute(r0, r1 ? (UInt32 *)(ram + r1) : NULL);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinScreenGetAttribute(%d, 0x%08X): %d", r0, r1, err);
          r0 = err;
          }
          break;
        case 0xCA8:
          // void WinUnscalePoint(PointType *pointP, Boolean ceiling)
          if (r0) WinUnscalePoint((PointType *)(ram + r0), r1 != 0);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinUnscalePoint(0x%08X, %d)", r0, r1);
          break;
        case 0xCAC:
          // void WinUnscaleRectangle(RectangleType *rectP)
          if (r0) WinUnscaleRectangle((RectangleType *)(ram + r0));
          debug(DEBUG_TRACE, "ARM", "arm syscall WinUnscaleRectangle(0x%08X)", r0);
          break;
        case 0xCB4:
          // Coord WinScaleCoord(Coord coord, Boolean ceiling)
          r = (int32_t)WinScaleCoord((Coord)r0, r1 != 0);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinScaleCoord(%d, %d): %d", (Coord)r0, r1, (int32_t)r);
          r0 = r;
          break;
        case 0xCB8:
          // Coord WinUnscaleCoord(Coord coord, Boolean ceiling)
          r = (int32_t)WinUnscaleCoord((Coord)r0, r1 != 0);
          debug(DEBUG_TRACE, "ARM", "arm syscall WinUnscaleCoord(%d, %d): %d", (Coord)r0, r1, (int32_t)r);
          r0 = r;
          break;
        case 0xD0C: {
          // Err SndStreamCreate(SndStreamRef *channel, SndStreamMode mode, UInt32 samplerate, SndSampleType type,
          //        SndStreamWidth width, SndStreamBufferCallback func, void *userdata, UInt32 buffsize, Boolean armNative)
          uint32_t addrChannel = r0;
          SndStreamRef *channel = r0 ? (SndStreamRef *)(ram + r0) : NULL;
          SndStreamMode mode = r1;
          UInt32 samplerate = r2;
          SndSampleType type = r3;
          SndStreamWidth width = *(uint32_t *)(ram + sp);
          uint32_t addrFunc = *(uint32_t *)(ram + sp + 4);
          SndStreamBufferCallback func = (SndStreamBufferCallback)(ram + addrFunc);
          uint32_t addrData = *(uint32_t *)(ram + sp + 8);
          void *userdata = (void *)(ram + addrData);
          UInt32 buffsize = *(uint32_t *)(ram + sp + 12);
          Boolean armNative = *(uint16_t *)(ram + sp + 16);
          err = SndStreamCreateEx(channel, mode, sndFormatPCM, samplerate, type, width, func, NULL, userdata, buffsize, armNative, false, true);
          debug(DEBUG_TRACE, "ARM", "arm syscall SndStreamCreate(0x%08X, %u, %u, %u, %u, 0x%08X, 0x%08X, %u, %u): %d",
            addrChannel, mode, samplerate, type, width, addrFunc, addrData, buffsize, armNative, err);
          r0 = err;
          }
          break;
        case 0xD10: {
          // Err SndStreamDelete(SndStreamRef channel)
          err = SndStreamDelete(r0);
          debug(DEBUG_TRACE, "ARM", "arm syscall SndStreamDelete(%u): %d", r0, err);
          r0 = err;
          }
          break;
        case 0xD14: {
          // Err SndStreamStart(SndStreamRef channel)
          err = SndStreamStart(r0);
          debug(DEBUG_TRACE, "ARM", "arm syscall SndStreamStart(%u): %d", r0, err);
          r0 = err;
          }
          break;
        case 0xD1C: {
          // Err SndStreamStop(SndStreamRef channel)
          err = SndStreamStop(r0);
          debug(DEBUG_TRACE, "ARM", "arm syscall SndStreamStop(%u): %d", r0, err);
          r0 = err;
          }
          break;
        case 0xD20: {
          // Err SndStreamSetVolume(SndStreamRef channel, Int32 volume)
          err = SndStreamSetVolume(r0, r1);
          debug(DEBUG_TRACE, "ARM", "arm syscall SndStreamSetVolume(%u, %d): %d", r0, r1, err);
          r0 = err;
          }
          break;
        case 0xD24: {
          // Err SndStreamGetVolume(SndStreamRef channel, Int32 *volume)
          err = SndStreamGetVolume(r0, r1 ? (Int32 *)(ram + r1) : NULL);
          debug(DEBUG_TRACE, "ARM", "arm syscall SndStreamGetVolume(%u, 0x%08X): %d", r0, r1, err);
          r0 = err;
          }
          break;
        case 0xD30: {
          // Err SndPlayResource(SndPtr sndP, Int32 volume, UInt32 flags)
          SndPtr snd = r0 ? (SndPtr)(ram + r0) : NULL;
          err = SndPlayResource(snd, r1, r2);
          debug(DEBUG_TRACE, "ARM", "arm syscall SndPlayResource(0x%08X, %d, 0x%08X): %d", r0, r1, r2, err);
          r0 = err;
          }
          break;
        case 0xD50: {
          // Err SndStreamCreateExtended(SndStreamRef *channel, SndStreamMode mode, SndFormatType format, UInt32 samplerate,
          //        SndSampleType type, SndStreamWidth width, SndStreamVariableBufferCallback func, void *userdata, UInt32 buffsize, Boolean armNative)
          SndStreamRef *channel = r0 ? (SndStreamRef *)(ram + r0) : NULL;
          SndSampleType type = READ32(sp);
          SndStreamWidth width = READ32(sp + 4);
          uint32_t addrFunc = READ32(sp + 8);
          SndStreamVariableBufferCallback func = addrFunc ? (SndStreamVariableBufferCallback)(ram + addrFunc) : NULL;
          uint32_t addrData = READ32(sp + 12);
          UInt32 buffsize = READ32(sp + 16);
          Boolean armNative = READ32(sp + 20) != 0;
          err = SndStreamCreateEx(channel, r1, r2, r3, type, width, NULL, func, (void *)(ram + addrData), buffsize, armNative, false, true);
          debug(DEBUG_TRACE, "ARM", "arm syscall SndStreamCreateExtended(0x%08X, %u, %u, %u, %u, %u, 0x%08X, 0x%08X, %u, %u): %d",
            r0, r1, r2, r3, type, width, addrFunc, addrData, buffsize, armNative, err);
          r0 = err;
          }
          break;
        default:
          sys_snprintf(buf, sizeof(buf)-1, "unmapped arm syscall 0x%04X in BOOT", function);
          emupalmos_panic(buf, EMUPALMOS_INVALID_TRAP);
          break;
      }
      break;
    case 3: // UI
#if 0
        case 0x3EC:
          // Boolean PrgHandleEvent(ProgressPtr prgP, EventType *eventP)
debug(1, "XXX", "PrgHandleEvent(0x%08X, 0x%08X)", r0, r1);
          if (r0 && r1) {
            ProgressType *prg = r0 ? (ProgressType *)(ram + r0) : NULL;
            EventType event;
            MemSet(&event, sizeof(EventType), 0);
            uint8_t *p = (uint8_t  *)(ram + r0);
            uint8_t u8;
            uint32_t u32;
            get4l(&u32, p, 0);
            event.eType = u32; // XXX 32 -> 16 bits
            get1(&event.penDown, p, 4);
            get1(&u8, p, 8);
            event.tapCount = u8;
            get2l((uint16_t *)&event.screenX, p, 12);
            get2l((uint16_t *)&event.screenY, p, 14);
            // XXX decode ProgressType structure
            // XXX decode rest of EventType structure
            r = PrgHandleEvent(prg, &event);
            debug(DEBUG_TRACE, "ARM", "arm syscall PrgHandleEvent(0x%08X, 0x%08X [%d]): %d", r0, r1, event.eType, r);
            r0 = r;
          }
          break;
#endif
      sys_snprintf(buf, sizeof(buf)-1, "unmapped arm syscall 0x%04X in UI", function);
      emupalmos_panic(buf, EMUPALMOS_INVALID_TRAP);
      r0 = 0;
      break;
    default:
      sys_snprintf(buf, sizeof(buf)-1, "invalid group %u", group);
      emupalmos_panic(buf, EMUPALMOS_INVALID_TRAP);
      r0 = 0;
      break;
  }

  return r0;
}
