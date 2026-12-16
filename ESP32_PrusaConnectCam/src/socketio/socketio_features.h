/**
   @file socketio_features.h

   @brief Features supported by the camera. The list is sent to the Socket.IO server (event "features")
          and to Prusa Connect (/c/info, "features"). Macro names and feature names are the same as in Prusa-Cam

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   @bug: no know bug
*/

#pragma once

#include "../../mcu_cfg.h"

#define SOCKETIO_FEATURES_SOCKETIO_COMMUNICATION    true   ///< communication have support for socketio communication
#define SOCKETIO_FEATURES_SET_IMG_RESOLUTION        true   ///< communication have support for setting image resolution. The resolutions supported by the sensor, the same as on the web page
#define SOCKETIO_FEATURES_SET_IMG_QUALITY           true   ///< communication have support for setting image quality
#define SOCKETIO_FEATURES_SET_IMG_ROT_EXIF          true   ///< communication have support for setting image rotation
#define SOCKETIO_FEATURES_SET_IMG_UPLOAD_INTERVAL   true   ///< communication have support for setting image upload interval
#define SOCKETIO_FEATURES_SET_TIMELAPSE             ENABLE_SD_CARD  ///< communication have support for setting timelapse. Only the board with the micro SD card slot (module_XXX.h)
#define SOCKETIO_FEATURES_SET_TIMELAPSE_INTERVAL    ENABLE_SD_CARD  ///< communication have support for setting timelapse interval. It is the image upload interval, the timelapse photo is saved with every uploaded photo
#define SOCKETIO_FEATURES_SET_TIMELAPSE_TRIGGER     false  ///< communication have support for setting timelapse trigger
#define SOCKETIO_FEATURES_SET_TIMELAPSE_VIDEO_MAKE  false  ///< communication have support for making timelapse video
#define SOCKETIO_FEATURES_GET_TIMELAPSE_FILE_LIST   false  ///< communication have support for getting timelapse file list
#define SOCKETIO_FEATURES_GET_VIDEO_STREAMING       false  ///< communication have support for video streaming
#define SOCKETIO_FEATURES_GET_RTSP_STREAM           true   ///< communication have support for getting RTSP stream. The URL of the MJPEG stream of the web server, it runs always
#define SOCKETIO_FEATURES_GET_SNAPSHOT              true   ///< communication have support for getting snapshot
#define SOCKETIO_FEATURES_SET_CAM_ROTATION_X        false  ///< communication have support for setting camera rotation
#define SOCKETIO_FEATURES_SET_CAM_ROTATION_Z        false  ///< communication have support for setting camera rotation
#define SOCKETIO_FEATURES_SET_LIGHTS                ENABLE_CAMERA_FLASH  ///< communication have support for setting lights. Light and flash use the flash LED of the board (module_XXX.h)
#define SOCKETIO_FEATURES_SET_FLASH                 ENABLE_CAMERA_FLASH  ///< communication have support for setting flash
#define SOCKETIO_FEATURES_SET_IR_MODE               false  ///< communication have support for setting IR mode
#define SOCKETIO_FEATURES_SET_SPEAKER_VOLUME        false  ///< communication have support for setting speaker volume
#define SOCKETIO_FEATURES_INFO_WIFI_INTERFACE       true   ///< communication have support for getting wifi interface information
#define SOCKETIO_FEATURES_INFO_ETHERNET_INTERFACE   false  ///< communication have support for getting ethernet interface information
#define SOCKETIO_FEATURES_INFO_SW_VERSION           true   ///< communication have support for sending SW version
#define SOCKETIO_FEATURES_INFO_HW_VERSION           true   ///< communication have support for sending HW version
#define SOCKETIO_FEATURES_SET_CAMERA_NAME           true   ///< communication have support for setting camera name
#define SOCKETIO_FEATURES_GET_MICRO_SD_INFO         ENABLE_SD_CARD  ///< communication have support for getting microSD information. Only the board with the micro SD card slot (module_XXX.h)
#define SOCKETIO_FEATURES_SET_FW_UPDATE             false  ///< communication have support for setting FW update
#define SOCKETIO_FEATURES_SET_CAMERA_REBOOT         true   ///< communication have support for setting camera reboot
#define SOCKETIO_FEATURES_SET_LOG_LEVEL             true   ///< communication have support for setting log level
#define SOCKETIO_FEATURES_GET_MICROPHONE            false  ///< communication have support for getting audio from microphone
#define SOCKETIO_FEATURES_GET_MCU_TEMPERATURE       true   ///< communication have support for getting MCU temperature
#define SOCKETIO_FEATURES_GET_EXT_TEMPERATURE       false  ///< communication have support for getting external temperature
#define SOCKETIO_FEATURES_GET_EXT_HUMIDITY          false  ///< communication have support for getting external humidity
#define SOCKETIO_FEATURES_SET_VIDEO_QUALITY         true   ///< communication have support for setting video quality. SD/HD/FHD = resolution 640x480/1280x720/1920x1080 of the photo and the MJPEG stream. Not supported by the sensor = the highest supported resolution (OV2640: FHD = 1600x1200)
#define SOCKETIO_FEATURES_WEB_RTC_COMMUNICATION     false  ///< communication have support for WebRTC communication
#define SOCKETIO_FEATURES_TURN_VIDEO_QUALITY_CHANGE false  ///< communication have support for turning video quality change on/off
#define SOCKETIO_FEATURES_TRIGGER_SCHEME            false  ///< communication have support for trigger scheme [original connect feature]
#define SOCKETIO_FEATURES_IMAGING                   false  ///< communication have support for imaging control features [original connect feature]
#define SOCKETIO_FEATURES_RESOLUTION                false  ///< communication have support for image resolution control features [original connect feature]
#define SOCKETIO_FEATURES_FOCUS                     false  ///< communication have support for focus control features [original connect feature]
#define SOCKETIO_FEATURES_SELF_SIGNED_CERT          false  ///< communication have support for self-signed certificate authentication [original connect feature]

/* list of the enabled features, the same order as in Prusa-Cam */
static const char *const SocketIoFeaturesList[] = {
#if (true == SOCKETIO_FEATURES_SOCKETIO_COMMUNICATION)
  "SocketCom",
#endif
#if (true == SOCKETIO_FEATURES_SET_IMG_RESOLUTION)
  "PhotoResolution",
#endif
#if (true == SOCKETIO_FEATURES_SET_IMG_QUALITY)
  "PhotoQuality",
#endif
#if (true == SOCKETIO_FEATURES_SET_IMG_ROT_EXIF)
  "RotationExif",
#endif
#if (true == SOCKETIO_FEATURES_SET_IMG_UPLOAD_INTERVAL)
  "UploadInterval",
#endif
#if (true == SOCKETIO_FEATURES_SET_TIMELAPSE)
  "TimelapseEn",
#endif
#if (true == SOCKETIO_FEATURES_SET_TIMELAPSE_INTERVAL)
  "TimelapseInterval",
#endif
#if (true == SOCKETIO_FEATURES_SET_TIMELAPSE_TRIGGER)
  "TimelapseTrigger",
#endif
#if (true == SOCKETIO_FEATURES_SET_TIMELAPSE_VIDEO_MAKE)
  "TimelapseVideoMake",
#endif
#if (true == SOCKETIO_FEATURES_GET_TIMELAPSE_FILE_LIST)
  "TimelapseFileList",
#endif
#if (true == SOCKETIO_FEATURES_GET_VIDEO_STREAMING)
  "VideoStream",
#endif
#if (true == SOCKETIO_FEATURES_GET_RTSP_STREAM)
  "RtspStream",
#endif
#if (true == SOCKETIO_FEATURES_GET_SNAPSHOT)
  "GetSnapshot",
#endif
#if (true == SOCKETIO_FEATURES_SET_CAM_ROTATION_X)
  "RotationX",
#endif
#if (true == SOCKETIO_FEATURES_SET_CAM_ROTATION_Z)
  "RotationZ",
#endif
#if (true == SOCKETIO_FEATURES_SET_LIGHTS)
  "LightEn",
#endif
#if (true == SOCKETIO_FEATURES_SET_FLASH)
  "FlashEn",
#endif
#if (true == SOCKETIO_FEATURES_SET_IR_MODE)
  "IrMode",
#endif
#if (true == SOCKETIO_FEATURES_SET_SPEAKER_VOLUME)
  "SpeakerVolume",
#endif
#if (true == SOCKETIO_FEATURES_INFO_WIFI_INTERFACE)
  "WiFi",
#endif
#if (true == SOCKETIO_FEATURES_INFO_ETHERNET_INTERFACE)
  "Ethernet",
#endif
#if (true == SOCKETIO_FEATURES_INFO_SW_VERSION)
  "FwVer",
#endif
#if (true == SOCKETIO_FEATURES_INFO_HW_VERSION)
  "HwVer",
#endif
#if (true == SOCKETIO_FEATURES_SET_CAMERA_NAME)
  "CameraName",
#endif
#if (true == SOCKETIO_FEATURES_GET_MICRO_SD_INFO)
  "MicroSd",
#endif
#if (true == SOCKETIO_FEATURES_SET_FW_UPDATE)
  "FwUpdate",
#endif
#if (true == SOCKETIO_FEATURES_SET_CAMERA_REBOOT)
  "CameraReboot",
#endif
#if (true == SOCKETIO_FEATURES_SET_LOG_LEVEL)
  "LogLevel",
#endif
#if (true == SOCKETIO_FEATURES_GET_MICROPHONE)
  "Microphone",
#endif
#if (true == SOCKETIO_FEATURES_GET_MCU_TEMPERATURE)
  "McuTemp",
#endif
#if (true == SOCKETIO_FEATURES_GET_EXT_TEMPERATURE)
  "ExternalTemp",
#endif
#if (true == SOCKETIO_FEATURES_GET_EXT_HUMIDITY)
  "ExternalHum",
#endif
#if (true == SOCKETIO_FEATURES_SET_VIDEO_QUALITY)
  "VideoQuality",
#endif
#if (true == SOCKETIO_FEATURES_WEB_RTC_COMMUNICATION)
  "WebRtc",
#endif
#if (true == SOCKETIO_FEATURES_TURN_VIDEO_QUALITY_CHANGE)
  "TurnVideoQualityChange",
#endif
#if (true == SOCKETIO_FEATURES_TRIGGER_SCHEME)
  "trigger_scheme",
#endif
#if (true == SOCKETIO_FEATURES_IMAGING)
  "imaging",
#endif
#if (true == SOCKETIO_FEATURES_RESOLUTION)
  "resolution",
#endif
#if (true == SOCKETIO_FEATURES_FOCUS)
  "focus",
#endif
#if (true == SOCKETIO_FEATURES_SELF_SIGNED_CERT)
  "SelfSignedCert",
#endif
};

#define SOCKETIO_FEATURES_COUNT (sizeof(SocketIoFeaturesList) / sizeof(SocketIoFeaturesList[0]))  ///< count of the enabled features

/* EOF */
