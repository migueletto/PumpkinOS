#include <PalmOS.h>
#include <palmOnePhotoCommon.h>
#include <palmOnePhoto.h>

#include "debug.h"

Err PalmPhotoLibOpen(UInt16 btLibRefNum) {
  return errNone;
}

Err PalmPhotoLibClose(UInt16 btLibRefNum) {
  return errNone;
}

Err PalmPhotoLibSleep(UInt16 btLibRefNum) {
  return errNone;
}

Err PalmPhotoLibWake(UInt16 btLibRefNum) {
  return errNone;
}

Err PalmPhotoLibGetVersion(UInt16 refNum, UInt32 sdkVersion, UInt32 *libVersionP) {
  debug(DEBUG_INFO, "PhotoLib", "PalmPhotoLibGetVersion expected=%u version=%u", sdkVersion, kPalmPhotoLibVersion);
  if (libVersionP) *libVersionP = kPalmPhotoLibVersion;

  return errNone;
}
