/**
   @file sio_control.h

   @brief Check of the light, flash, image rotation, snapshot interval, timelapse, logs, photo quality and resolution
          from the Socket.IO server, log level, uptime, timezone and resolutions for the status. Without Arduino, it is tested on the PC

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   @bug: no know bug
*/

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "../logging/log_level.h"
#include "../protobuf/prusa_cam.pb.h"

#define SIO_FRAME_SIZE_COUNT  9     ///< count of the frame sizes on the web page, the same order as Camera::GetFrameSizeWidth()
#define SIO_FRAME_SIZE_NONE   0xFF  ///< resolution is not in the message

/**
 * @brief result of the check of the configuration or trigger from the server
 */
enum SioControlCheck {
  SIO_CONTROL_OK = 0,             ///< valid
  SIO_CONTROL_CONFLICT = 1,       ///< light and flash enabled in one message, different snapshot and timelapse interval
  SIO_CONTROL_INVALID_VALUE = 2,  ///< unknown value or value out of the range
  SIO_CONTROL_UNSUPPORTED = 3,    ///< not supported on this board or on the ESP32
  SIO_CONTROL_NO_CARD = 4,        ///< micro SD card is not detected
};

SioControlCheck SioCheckLightFlash(camera_protocol_BooleanState, const camera_protocol_CameraFlashSettings *, uint32_t, uint32_t);
SioControlCheck SioCheckInterval(uint32_t, uint32_t, uint32_t, uint32_t);
uint32_t SioTimelapseInterval(const camera_protocol_ServerToCamera *);
SioControlCheck SioCheckTimelapseEnable(camera_protocol_BooleanState, bool, bool);
SioControlCheck SioCheckLogs(camera_protocol_BooleanState, camera_protocol_LogLevel);
uint8_t SioRotationToExif(camera_protocol_ImageRotation);
camera_protocol_ImageRotation SioExifToRotation(uint8_t);
bool SioLogLevelFromPb(camera_protocol_LogLevel, LogLevel_enum *);
camera_protocol_LogLevel SioLogLevelToPb(LogLevel_enum);
void SioUptimeText(uint64_t, char *, size_t);
void SioTimezoneText(int32_t, char *, size_t);
bool SioQualityFromPercent(uint32_t, uint8_t, uint8_t, uint8_t *);
uint32_t SioQualityToPercent(uint8_t, uint8_t, uint8_t);
bool SioFrameSizeToResolution(uint8_t, uint32_t *, uint32_t *);
int8_t SioFrameSizeFromResolution(uint32_t, uint32_t);
int8_t SioVideoQualityToFrameSize(camera_protocol_VideoQuality);
int8_t SioHighestFrameSize(uint16_t);
camera_protocol_VideoQuality SioFrameSizeToVideoQuality(uint8_t, uint16_t);
SioControlCheck SioCheckResolution(camera_protocol_VideoQuality, uint32_t, uint32_t, uint16_t, uint8_t *);
size_t SioSupportedResolutions(uint16_t, camera_protocol_Resolution *, size_t);

/* EOF */
