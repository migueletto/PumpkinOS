#include <PalmOS.h>
#include <palmOneCameraCommon.h>
#include <palmOneCamera.h>

#include "debug.h"

Err CamLibOpen(UInt16 btLibRefNum) {
  return errNone;
}

Err CamLibClose(UInt16 btLibRefNum) {
  return errNone;
}

Err CamLibSleep(UInt16 btLibRefNum) {
  return errNone;
}

Err CamLibWake(UInt16 btLibRefNum) {
  return errNone;
}

Err CamLibGetVersion(UInt16 refNum, UInt32 sdkVersion, UInt32 *libVersionP) {
  debug(DEBUG_INFO, "CamLib", "CamLibGetVersion expected=%u version=%u", sdkVersion, kCamLibVersion);
  if (libVersionP) *libVersionP = kCamLibVersion;

  return errNone;
}

#if 0
#define	kCamLibCtrlPowerOn					0x01/**< Powers on and initialize the camera module. No parameter. */
#define	kCamLibCtrlPowerOff					0x02/**< Powers off the camera module. No parameter. */
#define kCamLibCtrlHardwareSettingsDlg		0x03/**< Displays the hardware camera settings dialog. No parameter. */
#define kCamLibCtrlPreviewStart				0x04/**< Starts the camera preview mode. No parameter. */
#define kCamLibCtrlPreviewStop				0x05/**< Stops the camera preview mode. No parameter. */
#define kCamLibCtrlCaptureGetBitmapInfo		0x06/**< Used to determine the captured image properties. Parameter is CamLibBitmapInfoType*. */
#define kCamLibCtrlCapture					0x07/**< Captures the current image. Parameter is CamLibCaptureType*. */
#define kCamLibCtrlStatusGet				0x08/**< Used to determine if a certain camera status is currently in effect. Parameter is CamLibStatusType*. */
#define kCamLibCtrlStatusQuery				0x09/**< Used to determine if a certain camera status is available. Parameter is CamLibStatusType*. */
#define kCamLibCtrlCaptureFormatSet			0x10/**< Sets the capture format. Parameter is CamLibCaptureFormatType*. */
#define kCamLibCtrlCaptureFormatGet			0x11/**< Gets the current capture format. Parameter is CamLibCaptureFormatType*. */
#define kCamLibCtrlCaptureFormatQuery		0x12/**< Queries the capture formats available. Parameter is CamLibCaptureFormatType*. */
#define kCamLibCtrlCaptureSizeSet			0x13/**< Sets the capture size. Parameter is CamLibImageSizeType*. */
#define kCamLibCtrlCaptureSizeGet			0x14/**< Gets the current capture size. Parameter is CamLibImageSizeType*. */
#define kCamLibCtrlCaptureSizeQuery			0x15/**< Queries the capture sizes available. Parameter is CamLibImageSizeType*. */
#define kCamLibCtrlCaptureAreaSet			0x16/**< Sets the capture area. Parameter is RectangleType*. Low-res value. */
#define kCamLibCtrlCaptureAreaGet			0x17/**< Gets the capture area. Parameter is RectangleType*. Low-res value. */
#define kCamLibCtrlPreviewSizeSet			0x20/**< Sets the preview size. Parameter is CamLibImageSizeType*. */
#define kCamLibCtrlPreviewSizeGet			0x21/**< Gets the preview size. Parameter is CamLibImageSizeType*. */
#define kCamLibCtrlPreviewSizeQuery			0x22/**< Queries the preview sizes available. Parameter is CamLibImageSizeType*. */
#define kCamLibCtrlPreviewRectSet			0x23/**< Sets the preview rectangle. Parameter is RectangleType*. Low-res value. */
#define kCamLibCtrlPreviewRectGet			0x24/**< Gets the preview rectangle. Parameter is RectangleType*. Low-res value. */
#define kCamLibCtrlPreviewAreaSet			0x26/**< Sets the preview area. Parameter is RectangleType*. Low-res value. */
#define kCamLibCtrlPreviewAreaGet			0x27/**< Gets the preview area. Parameter is RectangleType*. Low-res value. */
#define kCamLibCtrlWhiteBalanceSet			0x30/**< Sets the white balance. Parameter is CamLibWhiteBalanceType*. */
#define kCamLibCtrlWhiteBalanceGet			0x31/**< Gets the current white balance. Parameter is CamLibWhiteBalanceType*. */
#define kCamLibCtrlWhiteBalanceQuery		0x32/**< Queries the white balances available. Parameter is CamLibWhiteBalanceType*. */
#define kCamLibCtrlLightingSet				0x33/**< Sets the lighting setting. Parameter is CamLibLightingType*. */
#define kCamLibCtrlLightingGet				0x34/**< Gets the current lighting setting. Parameter is CamLibLightingType*. */
#define kCamLibCtrlLightingQuery			0x35/**< Queries the lighting settings available. Parameter is CamLibLightingType*. */
#define kCamLibCtrlZoomSet					0x36/**< Sets the zoom value. Parameter is CamLibZoomType*. */
#define kCamLibCtrlZoomGet					0x37/**< Gets the current zoom value. Parameter is CamLibZoomType*. */
#define kCamLibCtrlZoomQuery				0x38/**< Queries the zoom range. Parameter is CamLibZoomType*. */
#define kCamLibCtrlEffectsSet				0x39/**< Sets the camera effect. Parameter is CamLibEffectsType*. */
#define kCamLibCtrlEffectsGet				0x3A/**< Gets the current camera effect. Parameter is CamLibEffectsType*. */
#define kCamLibCtrlEffectsQuery				0x3B/**< Queries the camera effects available. Parameter is CamLibEffectsType*. */
#define kCamLibCtrlSaturationSet			0x3C/**< Sets the saturation level. Parameter is CamLibSaturationType*. */
#define kCamLibCtrlSaturationGet			0x3D/**< Gets the current saturation level. Parameter is CamLibSaturationType*. */
#define kCamLibCtrlSaturationQuery			0x3E/**< Queries the saturation range. Parameter is CamLibSaturationType*. */
#define kCamLibCtrlExposureSet				0x40/**< Sets the exposure. Parameter is CamLibExposureType*. */
#define kCamLibCtrlExposureGet				0x41/**< Gets the exposure. Parameter is CamLibExposureType*. */
#define kCamLibCtrlExposureQuery			0x42/**< Checks the exposure values available. Parameter is CamLibExposureType*. */
#define kCamLibCtrlContrastSet				0x43/**< Sets the contrast. Parameter is CamLibContrastType*. */
#define kCamLibCtrlContrastGet				0x44/**< Gets the current contrast. Parameter is CamLibContrastType*. */
#define kCamLibCtrlContrastQuery			0x45/**< Checks the contrast values available. Parameter is CamLibContrastType*. */
#define kCamLibCtrlSharpnessSet				0x46/**< Sets the sharpness. Parameter is CamLibSharpnessType*. */
#define kCamLibCtrlSharpnessGet				0x47/**< Gets the sharpness. Parameter is CamLibSharpnessType*. */
#define kCamLibCtrlSharpnessQuery			0x48/**< Queries the sharpness range. Parameter is CamLibSharpnessType*. */
#define kCamLibCtrlStreamFormatSet			0x50/**< Sets the video stream format. Parameter is CamLibCaptureFormatType*. */
#define kCamLibCtrlStreamFormatGet			0x51/**< Gets the video stream format. Parameter is CamLibCaptureFormatType*. */
#define kCamLibCtrlStreamFormatQuery		0x52/**< Queries the video stream formats available. Parameter is CamLibCaptureFormatType*. */
#define kCamLibCtrlStreamSizeSet			0x53/**< Sets the video stream size. Parameter is CamLibCaptureSizeType*. */
#define kCamLibCtrlStreamSizeGet			0x54/**< Gets the video stream size. Parameter is CamLibCaptureSizeType*. */
#define kCamLibCtrlStreamSizeQuery			0x55/**< Queries the video stream sizes available. Parameter is CamLibCaptureSizeType*. */
#define kCamLibCtrlStreamStart				0x56/**< Starts the video stream capture. Parameter is CamLibStreamType*. */
#define kCamLibCtrlStreamStop				0x57/**< Stops the video stream capture. Parameter is CamLibStreamType*. */
#define kCamLibCtrlStreamWaitForFrame		0x58/**< Waits and locks a video frame. Parameter is CamLibStreamType*. */
#define kCamLibCtrlStreamUnlockFrame		0x59/**< Unlocks a video frame. Parameter is CamLibStreamType*. */
#define kCamLibCtrlStreamBufNumSet			0x60/**< Sets the number of video frame buffers. Parameter is CamLibBufNumType*. */
#define kCamLibCtrlStreamBufNumGet			0x61/**< Gets the number of video frame buffers. Parameter is CamLibBufNumType*. */
#define kCamLibCtrlStreamBufNumQuery		0x62/**< Queries the number of video frame buffer range. Parameter is CamLibBufNumType*. */
#define kCamLibCtrlStreamPreviewSet			0x63/**< Sets the stream preview on or off. Parameter is CamLibStreamPreviewType*. */
#define kCamLibCtrlStreamPreviewGet			0x64/**< Gets the stream preview status (on or off). Parameter is CamLibStreamPreviewType*. */
#define kCamLibCtrlStreamPreviewQuery		0x65/**< Queries the stream preview available. Parameter is CamLibStreamPreviewType*. */
#endif

Err CamLibControl(UInt16 refNum, CamLibControlType cmdId, void *parameterP) {
  Err err = kCamLibErrBadParam;
  debug(DEBUG_INFO, "CamLib", "CamLibControl cmdId=%u", cmdId);

  switch (cmdId) {
    case kCamLibCtrlPowerOn:
      debug(DEBUG_INFO, "CamLib", "CamLibControl kCamLibCtrlPowerOn");
      err = errNone;
      break;
    case kCamLibCtrlStreamSizeSet:
      // Sets the video stream size. Parameter is *CamLibCaptureSizeType
      debug(DEBUG_INFO, "CamLib", "CamLibControl kCamLibCtrlStreamSizeSet");
      err = errNone;
      break;
    case kCamLibCtrlStreamPreviewSet:
      // Sets the stream preview on or off. Parameter is *CamLibStreamPreviewType
      debug(DEBUG_INFO, "CamLib", "CamLibControl kCamLibCtrlStreamPreviewSet");
      err = errNone;
      break;
    case kCamLibCtrlStreamFormatSet:
      // Sets the video stream format. Parameter is *CamLibCaptureFormatType
      debug(DEBUG_INFO, "CamLib", "CamLibControl kCamLibCtrlStreamFormatSet");
      err = errNone;
      err = errNone;
      break;
    case kCamLibCtrlStreamStart:
      // Starts the video stream capture. Parameter is *CamLibStreamType
      err = errNone;
      break;
    default:
      debug(DEBUG_ERROR, "CamLib", "CamLibControl unknown cmdId %u", cmdId);
      break;
  }

  return err;
}
