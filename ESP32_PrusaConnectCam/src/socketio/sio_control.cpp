/**
   @file sio_control.cpp

   @brief Check of the light, flash, image rotation, snapshot interval, timelapse, logs, photo quality and resolution
          from the Socket.IO server, log level, uptime, timezone and resolutions for the status. Without Arduino, it is tested on the PC

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   @bug: no know bug
*/

#include "sio_control.h"

#include <stdio.h>

/* frame sizes on the web page [width, height], index = frame size value from the web (Camera::GetFrameSizeWidth(), GetFrameSizeHeight()) */
static const uint16_t SioFrameSizes[SIO_FRAME_SIZE_COUNT][2] = {
  { 320, 240 },    /* FRAMESIZE_QVGA */
  { 352, 288 },    /* FRAMESIZE_CIF */
  { 640, 480 },    /* FRAMESIZE_VGA, SD */
  { 800, 600 },    /* FRAMESIZE_SVGA */
  { 1024, 768 },   /* FRAMESIZE_XGA */
  { 1280, 1024 },  /* FRAMESIZE_SXGA */
  { 1600, 1200 },  /* FRAMESIZE_UXGA */
  { 1280, 720 },   /* FRAMESIZE_HD, HD */
  { 1920, 1080 },  /* FRAMESIZE_FHD, FHD */
};

/**
 * @brief Check the light and flash from the server. Light and flash can not be enabled in one message
 *
 * @param camera_protocol_BooleanState - light, INVALID = not set
 * @param const camera_protocol_CameraFlashSettings * - flash settings, NULL = not in the message
 * @param uint32_t - minimum flash interval [ms]
 * @param uint32_t - maximum flash interval [ms]
 * @return SioControlCheck - result
 */
SioControlCheck SioCheckLightFlash(camera_protocol_BooleanState i_light, const camera_protocol_CameraFlashSettings *i_flash, uint32_t i_interval_min, uint32_t i_interval_max) {
  if (i_light > camera_protocol_BooleanState_DISABLE) {
    return SIO_CONTROL_INVALID_VALUE;
  }

  if (NULL == i_flash) {
    return SIO_CONTROL_OK;
  }

  if (i_flash->enable > camera_protocol_BooleanState_DISABLE) {
    return SIO_CONTROL_INVALID_VALUE;
  }

  /* interval 0 = not set */
  if ((0 != i_flash->interval) && ((i_flash->interval < i_interval_min) || (i_flash->interval > i_interval_max))) {
    return SIO_CONTROL_INVALID_VALUE;
  }

  if ((camera_protocol_BooleanState_ENABLE == i_light) && (camera_protocol_BooleanState_ENABLE == i_flash->enable)) {
    return SIO_CONTROL_CONFLICT;
  }

  return SIO_CONTROL_OK;
}

/**
 * @brief Check the snapshot interval and the timelapse interval from the server. On the ESP32 the timelapse photo
 *        is saved with every photo sent to Prusa Connect, both intervals are one value. Different values in one message are a conflict
 *
 * @param uint32_t - snapshot interval [s], 0 = not set
 * @param uint32_t - timelapse interval [s], 0 = not set
 * @param uint32_t - minimum interval [s]
 * @param uint32_t - maximum interval [s]
 * @return SioControlCheck - result
 */
SioControlCheck SioCheckInterval(uint32_t i_snapshot, uint32_t i_timelapse, uint32_t i_min, uint32_t i_max) {
  if ((0 != i_snapshot) && ((i_snapshot < i_min) || (i_snapshot > i_max))) {
    return SIO_CONTROL_INVALID_VALUE;
  }

  if ((0 != i_timelapse) && ((i_timelapse < i_min) || (i_timelapse > i_max))) {
    return SIO_CONTROL_INVALID_VALUE;
  }

  if ((0 != i_snapshot) && (0 != i_timelapse) && (i_snapshot != i_timelapse)) {
    return SIO_CONTROL_CONFLICT;
  }

  return SIO_CONTROL_OK;
}

/**
 * @brief Timelapse interval from the configuration. Prusa Connect sends it in the top-level timelapse_interval (2),
 *        the interval in the message timelapse (9) has the priority
 *
 * @param const camera_protocol_ServerToCamera * - configuration
 * @return uint32_t - timelapse interval [s], 0 = not in the configuration
 */
uint32_t SioTimelapseInterval(const camera_protocol_ServerToCamera *i_msg) {
  if ((true == i_msg->has_timelapse) && (0 != i_msg->timelapse.interval)) {
    return i_msg->timelapse.interval;
  }

  return i_msg->timelapse_interval;
}

/**
 * @brief Check the timelapse enable/disable from the server. The timelapse can be enabled only with the micro SD card
 *
 * @param camera_protocol_BooleanState - timelapse enable, INVALID = not set
 * @param bool - timelapse is supported on this board (micro SD card slot)
 * @param bool - micro SD card is detected
 * @return SioControlCheck - result
 */
SioControlCheck SioCheckTimelapseEnable(camera_protocol_BooleanState i_enable, bool i_supported, bool i_card_detected) {
  if (false == i_supported) {
    return SIO_CONTROL_UNSUPPORTED;
  }

  if (i_enable > camera_protocol_BooleanState_DISABLE) {
    return SIO_CONTROL_INVALID_VALUE;
  }

  if ((camera_protocol_BooleanState_ENABLE == i_enable) && (false == i_card_detected)) {
    return SIO_CONTROL_NO_CARD;
  }

  return SIO_CONTROL_OK;
}

/**
 * @brief Check the logs settings from the server. The logs can not be disabled on the ESP32
 *
 * @param camera_protocol_BooleanState - logs enable, INVALID = not set
 * @param camera_protocol_LogLevel - log level, LOG_LEVEL_INVALID = not set
 * @return SioControlCheck - result
 */
SioControlCheck SioCheckLogs(camera_protocol_BooleanState i_enable, camera_protocol_LogLevel i_level) {
  if ((i_enable > camera_protocol_BooleanState_DISABLE) || (i_level > camera_protocol_LogLevel_LOG_TRACE)) {
    return SIO_CONTROL_INVALID_VALUE;
  }

  if (camera_protocol_BooleanState_DISABLE == i_enable) {
    return SIO_CONTROL_UNSUPPORTED;
  }

  return SIO_CONTROL_OK;
}

/**
 * @brief Image rotation from the protobuf to the EXIF orientation, the same values as on the web page
 *
 * @param camera_protocol_ImageRotation - rotation
 * @return uint8_t - EXIF orientation (1, 6, 3, 8), 0 = invalid rotation
 */
uint8_t SioRotationToExif(camera_protocol_ImageRotation i_rotation) {
  switch (i_rotation) {
    case camera_protocol_ImageRotation_ROTATE_0:
      return 1;
    case camera_protocol_ImageRotation_ROTATE_90:
      return 6;
    case camera_protocol_ImageRotation_ROTATE_180:
      return 3;
    case camera_protocol_ImageRotation_ROTATE_270:
      return 8;
    default:
      return 0;
  }
}

/**
 * @brief EXIF orientation to the image rotation for the protobuf
 *
 * @param uint8_t - EXIF orientation
 * @return camera_protocol_ImageRotation - rotation, IMAGE_ROTATION_INVALID = unknown orientation
 */
camera_protocol_ImageRotation SioExifToRotation(uint8_t i_exif) {
  switch (i_exif) {
    case 1:
      return camera_protocol_ImageRotation_ROTATE_0;
    case 6:
      return camera_protocol_ImageRotation_ROTATE_90;
    case 3:
      return camera_protocol_ImageRotation_ROTATE_180;
    case 8:
      return camera_protocol_ImageRotation_ROTATE_270;
    default:
      return camera_protocol_ImageRotation_IMAGE_ROTATION_INVALID;
  }
}

/**
 * @brief Log level from the protobuf to the ESP32 log level. The ESP32 does not have DEBUG and TRACE,
 *        they are Verbose, the most detailed level
 *
 * @param camera_protocol_LogLevel - log level from the server
 * @param LogLevel_enum * - ESP32 log level, changed only when the return value is true
 * @return bool - true = valid log level, false = not set or unknown value
 */
bool SioLogLevelFromPb(camera_protocol_LogLevel i_level, LogLevel_enum *o_level) {
  switch (i_level) {
    case camera_protocol_LogLevel_LOG_VERBOSE:
    case camera_protocol_LogLevel_LOG_DEBUG:
    case camera_protocol_LogLevel_LOG_TRACE:
      *o_level = LogLevel_Verbose;
      return true;
    case camera_protocol_LogLevel_LOG_INFO:
      *o_level = LogLevel_Info;
      return true;
    case camera_protocol_LogLevel_LOG_WARN:
      *o_level = LogLevel_Warning;
      return true;
    case camera_protocol_LogLevel_LOG_ERROR:
      *o_level = LogLevel_Error;
      return true;
    default:
      return false;
  }
}

/**
 * @brief ESP32 log level to the log level for the protobuf
 *
 * @param LogLevel_enum - ESP32 log level
 * @return camera_protocol_LogLevel - log level, LOG_LEVEL_INVALID = unknown level
 */
camera_protocol_LogLevel SioLogLevelToPb(LogLevel_enum i_level) {
  switch (i_level) {
    case LogLevel_Error:
      return camera_protocol_LogLevel_LOG_ERROR;
    case LogLevel_Warning:
      return camera_protocol_LogLevel_LOG_WARN;
    case LogLevel_Info:
      return camera_protocol_LogLevel_LOG_INFO;
    case LogLevel_Verbose:
      return camera_protocol_LogLevel_LOG_VERBOSE;
    default:
      return camera_protocol_LogLevel_LOG_LEVEL_INVALID;
  }
}

/**
 * @brief Uptime as text, the same format as on the web page: "D days, HH:MM:SS"
 *
 * @param uint64_t - uptime [s]
 * @param char * - output buffer, the text is cut to the buffer size
 * @param size_t - buffer size
 * @return none
 */
void SioUptimeText(uint64_t i_seconds, char *o_text, size_t i_size) {
  if ((NULL == o_text) || (0 == i_size)) {
    return;
  }

  unsigned long days = (unsigned long)(i_seconds / 86400ULL);
  unsigned int hours = (unsigned int)((i_seconds / 3600ULL) % 24ULL);
  unsigned int minutes = (unsigned int)((i_seconds / 60ULL) % 60ULL);
  unsigned int seconds = (unsigned int)(i_seconds % 60ULL);
  snprintf(o_text, i_size, "%lu days, %02u:%02u:%02u", days, hours, minutes, seconds);
}

/**
 * @brief Timezone as text for the status, the same format as in Prusa-Cam: "UTC+2", "UTC-5", "UTC+5:30"
 *
 * @param int32_t - offset from UTC [s]
 * @param char * - output buffer, the text is cut to the buffer size
 * @param size_t - buffer size
 * @return none
 */
void SioTimezoneText(int32_t i_offset_sec, char *o_text, size_t i_size) {
  if ((NULL == o_text) || (0 == i_size)) {
    return;
  }

  char sign = (i_offset_sec < 0) ? '-' : '+';
  unsigned long offset = (i_offset_sec < 0) ? (unsigned long)(-(int64_t)i_offset_sec) : (unsigned long)i_offset_sec;
  unsigned int hours = (unsigned int)(offset / 3600UL);
  unsigned int minutes = (unsigned int)((offset % 3600UL) / 60UL);

  if (0 == minutes) {
    snprintf(o_text, i_size, "UTC%c%u", sign, hours);
  } else {
    snprintf(o_text, i_size, "UTC%c%u:%02u", sign, hours, minutes);
  }
}

/**
 * @brief Photo quality from the server [%] to the JPEG quality of the camera. 100 % = the best quality (the lowest JPEG value)
 *
 * @param uint32_t - quality 1-100 [%], 0 = not set
 * @param uint8_t - JPEG quality for 100 % (the best, the lowest value)
 * @param uint8_t - JPEG quality for 1 % (the worst, the highest value)
 * @param uint8_t * - JPEG quality, changed only when the return value is true
 * @return bool - true = valid quality, false = not set or over 100 %
 */
bool SioQualityFromPercent(uint32_t i_percent, uint8_t i_best, uint8_t i_worst, uint8_t *o_quality) {
  if ((0 == i_percent) || (i_percent > 100)) {
    return false;
  }

  if (i_worst <= i_best) {
    *o_quality = i_best;
    return true;
  }

  uint32_t range = i_worst - i_best;
  *o_quality = (uint8_t)(i_worst - (((i_percent - 1) * range + 49) / 99));
  return true;
}

/**
 * @brief JPEG quality of the camera to the photo quality for the server [%]
 *
 * @param uint8_t - JPEG quality, out of the range is limited
 * @param uint8_t - JPEG quality for 100 % (the best, the lowest value)
 * @param uint8_t - JPEG quality for 1 % (the worst, the highest value)
 * @return uint32_t - quality 1-100 [%]
 */
uint32_t SioQualityToPercent(uint8_t i_quality, uint8_t i_best, uint8_t i_worst) {
  if ((i_worst <= i_best) || (i_quality <= i_best)) {
    return 100;
  }

  if (i_quality >= i_worst) {
    return 1;
  }

  uint32_t range = i_worst - i_best;
  return 1 + (((uint32_t)(i_worst - i_quality) * 99 + (range / 2)) / range);
}

/**
 * @brief Resolution of the frame size from the web page
 *
 * @param uint8_t - frame size value from the web
 * @param uint32_t * - width [px]
 * @param uint32_t * - height [px]
 * @return bool - true = valid frame size
 */
bool SioFrameSizeToResolution(uint8_t i_frame_size, uint32_t *o_width, uint32_t *o_height) {
  if (i_frame_size >= SIO_FRAME_SIZE_COUNT) {
    return false;
  }

  *o_width = SioFrameSizes[i_frame_size][0];
  *o_height = SioFrameSizes[i_frame_size][1];
  return true;
}

/**
 * @brief Frame size from the web page for the resolution
 *
 * @param uint32_t - width [px]
 * @param uint32_t - height [px]
 * @return int8_t - frame size value from the web, -1 = no frame size with this resolution
 */
int8_t SioFrameSizeFromResolution(uint32_t i_width, uint32_t i_height) {
  for (uint8_t i = 0; i < SIO_FRAME_SIZE_COUNT; i++) {
    if ((i_width == SioFrameSizes[i][0]) && (i_height == SioFrameSizes[i][1])) {
      return (int8_t)i;
    }
  }

  return -1;
}

/**
 * @brief Video quality from the server to the frame size from the web page: SD = 640x480, HD = 1280x720, FHD = 1920x1080
 *
 * @param camera_protocol_VideoQuality - video quality
 * @return int8_t - frame size value from the web, -1 = not set or unknown value
 */
int8_t SioVideoQualityToFrameSize(camera_protocol_VideoQuality i_quality) {
  switch (i_quality) {
    case camera_protocol_VideoQuality_VIDEO_QUALITY_SD:
      return 2;
    case camera_protocol_VideoQuality_VIDEO_QUALITY_HD:
      return 7;
    case camera_protocol_VideoQuality_VIDEO_QUALITY_FHD:
      return 8;
    default:
      return -1;
  }
}

/**
 * @brief The highest resolution (the most pixels) supported by the sensor. It is set for the video quality not supported
 *        by the sensor, e.g. FHD on OV2640 = 1600x1200
 *
 * @param uint16_t - frame sizes supported by the sensor, bit = frame size value from the web (Camera::GetFrameSizeSupported())
 * @return int8_t - frame size value from the web, -1 = no supported frame size
 */
int8_t SioHighestFrameSize(uint16_t i_supported) {
  int8_t highest = -1;
  uint32_t highest_pixels = 0;

  for (uint8_t i = 0; i < SIO_FRAME_SIZE_COUNT; i++) {
    uint32_t pixels = SioFrameSizes[i][0] * SioFrameSizes[i][1];
    if ((0 != (i_supported & (1 << i))) && (pixels > highest_pixels)) {
      highest = (int8_t)i;
      highest_pixels = pixels;
    }
  }

  return highest;
}

/**
 * @brief Frame size from the web page to the video quality for the server. The highest resolution of the sensor without FHD
 *        is FHD, the same as SioCheckResolution sets for FHD
 *
 * @param uint8_t - frame size value from the web
 * @param uint16_t - frame sizes supported by the sensor, bit = frame size value from the web (Camera::GetFrameSizeSupported())
 * @return camera_protocol_VideoQuality - video quality, VIDEO_QUALITY_INVALID = other resolution than SD, HD, FHD
 */
camera_protocol_VideoQuality SioFrameSizeToVideoQuality(uint8_t i_frame_size, uint16_t i_supported) {
  switch (i_frame_size) {
    case 2:
      return camera_protocol_VideoQuality_VIDEO_QUALITY_SD;
    case 7:
      return camera_protocol_VideoQuality_VIDEO_QUALITY_HD;
    case 8:
      return camera_protocol_VideoQuality_VIDEO_QUALITY_FHD;
    default:
      if ((int8_t)i_frame_size == SioHighestFrameSize(i_supported)) {
        return camera_protocol_VideoQuality_VIDEO_QUALITY_FHD;
      }
      return camera_protocol_VideoQuality_VIDEO_QUALITY_INVALID;
  }
}

/**
 * @brief Check the resolution from the server: video quality (SD, HD, FHD) and image width and height. Both set the frame size
 *        of the camera, in one message they must be the same. Video quality not supported by the sensor = the highest
 *        supported resolution (FHD on OV2640 = 1600x1200). The sensor must support the image resolution
 *
 * @param camera_protocol_VideoQuality - video quality, INVALID = not set
 * @param uint32_t - image width [px], 0 together with the height = not set
 * @param uint32_t - image height [px]
 * @param uint16_t - frame sizes supported by the sensor, bit = frame size value from the web (Camera::GetFrameSizeSupported())
 * @param uint8_t * - frame size value from the web, SIO_FRAME_SIZE_NONE = resolution not in the message
 * @return SioControlCheck - result
 */
SioControlCheck SioCheckResolution(camera_protocol_VideoQuality i_quality, uint32_t i_width, uint32_t i_height, uint16_t i_supported, uint8_t *o_frame_size) {
  int8_t video = -1;
  int8_t image = -1;

  if (camera_protocol_VideoQuality_VIDEO_QUALITY_INVALID != i_quality) {
    video = SioVideoQualityToFrameSize(i_quality);
    if (video < 0) {
      return SIO_CONTROL_INVALID_VALUE;
    }

    /* the camera without FHD (SD, HD) sets the highest supported resolution, e.g. OV2640: FHD = 1600x1200 */
    if (0 == (i_supported & (1 << video))) {
      video = SioHighestFrameSize(i_supported);
      if (video < 0) {
        return SIO_CONTROL_INVALID_VALUE;
      }
    }
  }

  if ((0 != i_width) || (0 != i_height)) {
    image = SioFrameSizeFromResolution(i_width, i_height);
    if ((image < 0) || (0 == (i_supported & (1 << image)))) {
      return SIO_CONTROL_INVALID_VALUE;
    }
  }

  if ((video >= 0) && (image >= 0) && (video != image)) {
    return SIO_CONTROL_CONFLICT;
  }

  if (video >= 0) {
    *o_frame_size = (uint8_t)video;
  } else if (image >= 0) {
    *o_frame_size = (uint8_t)image;
  } else {
    *o_frame_size = SIO_FRAME_SIZE_NONE;
  }

  return SIO_CONTROL_OK;
}

/**
 * @brief List of the resolutions supported by the sensor, the same order as on the web page
 *
 * @param uint16_t - frame sizes supported by the sensor, bit = frame size value from the web (Camera::GetFrameSizeSupported())
 * @param camera_protocol_Resolution * - output list
 * @param size_t - list size, SIO_FRAME_SIZE_COUNT for all
 * @return size_t - count of the resolutions in the list
 */
size_t SioSupportedResolutions(uint16_t i_supported, camera_protocol_Resolution *o_list, size_t i_size) {
  size_t count = 0;

  for (uint8_t i = 0; (i < SIO_FRAME_SIZE_COUNT) && (count < i_size); i++) {
    if (0 != (i_supported & (1 << i))) {
      o_list[count].width = SioFrameSizes[i][0];
      o_list[count].height = SioFrameSizes[i][1];
      count++;
    }
  }

  return count;
}

/* EOF */
