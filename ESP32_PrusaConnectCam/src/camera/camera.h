/**
   @file camera.h

   @brief Library for working with a camera

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   @bug: no know bug
*/

#pragma once

#include "esp_camera.h"
#include "esp_timer.h"
#include "img_converters.h"
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"

#include "../microsd/micro_sd.h"
#include "../logging/log.h"
#include "../system/cfg.h"
#include "exif.h"
#include "../boards/module_templates.h"
#include "../../mcu_cfg.h"
#include "../system/var.h"

class Configuration;

struct PhotoExifData_t {
  const uint8_t *header;
  size_t len;
  size_t offset;
};

class Camera {
private:
  uint8_t PhotoQuality;      ///< photo quality
  uint8_t FrameSize;         ///< framesize
  int8_t brightness;         ///< brightness
  int8_t contrast;           ///< contrast
  int8_t saturation;         ///< saturation
  bool awb;                  ///< automatic white balancing
  bool awb_gain;             ///< automatic white balancing gain
  uint8_t wb_mode;           ///< white balancing mode
  bool aec2;                 ///< automatic exposition controll
  int8_t ae_level;           ///< automatic exposition level
  uint16_t aec_value;        ///< automatic exposition time
  bool gain_ctrl;            ///< automatic gain
  uint8_t agc_gain;          ///< automatic gain level
  bool bpc;                  ///< bad pixel correction
  bool wpc;                  ///< white pixel correction
  bool raw_gama;             ///< raw gama correction
  bool hmirror;              ///< horizontal mirror
  bool vflip;                ///< vertical flip
  bool lensc;                ///< lens corection
  bool exposure_ctrl;        ///< exposure control
  bool CameraFlashEnable;    ///< enable/disable camera flash function
  uint16_t CameraFlashTime;  ///< camera fash duration time
  int8_t CameraFlashPin;     ///< GPIO pin for LED
  framesize_t TFrameSize;    ///< framesize_t type for camera module
  uint8_t imageExifRotation; ///< image rotation. 0 degree: value 1, 90 degree: value 6, 180 degree: value 3, 270 degree: value 8

  bool CameraCaptureSuccess; ///< camera capture success
  bool PhotoSending;         ///< photo sending
  bool ReinitRequest;        ///< reinit of the camera module requested (frame size, photo quality), done by the photo task
  bool CaptureRequest;       ///< photo requested from the web (Refresh Snapshot), captured by the photo task

  /* OV2640 camera module pinout and cfg*/
  camera_config_t CameraConfig;             ///< camera configuration
  camera_fb_t *FrameBuffer;                 ///< frame buffer
  bool FrameBufferHeld;                     ///< FrameBuffer is taken from the camera driver (esp_camera_fb_get) and not returned yet
  bool MegaCcmSensor;                       ///< sensor MEGA_CCM (PY260, M5Stack Unit CamS3 5MP), detected at the first init of the camera
  uint16_t FrameSizeSupported;              ///< frame sizes supported by the sensor, bit = frame size value from the web (0 - 320x240, ..., 8 - 1920x1080)
  camera_fb_t PhotoFb;                      ///< copy of the last photo in PSRAM, the stream does not change it
  size_t PhotoFbSize;                       ///< allocated size of PhotoFb.buf
  uint8_t *PhotoExifBuf;                    ///< copy of the EXIF header of the last photo
  size_t PhotoExifBufSize;                  ///< allocated size of PhotoExifBuf
  uint32_t PhotoId;                         ///< ID of the last photo, changes with every captured photo. 0 = no photo
  uint32_t PhotoMillis;                     ///< time of the last photo [ms]
  sensor_t* sensor;                         ///< sensor
  String Photo;                             ///< photo in string format
  bool StreamOnOff;                         ///< stream on/off
  volatile bool StreamStopRequest;          ///< end of the stream requested from the web page
  uint8_t StreamFrameSize;                  ///< frame size of the stream, value from the web. STREAM_FRAME_SIZE_PHOTO = same as the photo
  bool SensorStreamSize;                    ///< the sensor is set to the frame size of the stream
  bool PhotoSettle;                         ///< the frame size was changed after the stream, the exposure has to settle before the photo
  uint8_t StreamSkipFrames;                 ///< frames to skip after the change of the frame size
  SemaphoreHandle_t frameBufferSemaphore;   ///< semaphore for frame buffer
  float StreamAverageFps;                   ///< stream average fps
  uint16_t StreamAverageSize;               ///< stream average size
  PhotoExifData_t PhotoExifData;            ///< photo exif data
  uint8_t CameraCaptureFailedCounter;       ///< camera capture failed counter
  camera_pid_t CameraType;                  ///< camera type
  String CameraName;                        ///< camera name

  Configuration *config;                    ///< pointer to Configuration object
  Logs *log;                                ///< pointer to Logs object

  void InitCameraModule();
  void ReturnFrameBufferToDriver();
  void MegaCcmSetup();
  bool KeepPhoto();
  framesize_t GetSensorFrameSize();
  bool SetSensorStreamSize(bool);

public:
  Camera(Configuration*, Logs*, int8_t);
  ~Camera(){};
  void Init();
  void ApplyCameraCfg();
  void LoadCameraCfgFromEeprom();
  void ReinitCameraModule();
  void ProcessReinitRequest();
  void SetCaptureRequest();
  void ProcessCaptureRequest();
  void GetCameraModel();
  void CapturePhoto();
  bool CaptureStream(uint8_t **, size_t *, size_t *);
  void CaptureReturnFrameBuffer();
  bool StartStream();
  void StopStream();
  void SetStreamStopRequest();
  bool GetStreamStopRequest();
  void SetStreamFrameSize(uint8_t);
  uint8_t GetStreamFrameSize();
  uint16_t GetStreamFrameSizeSupported();
  uint32_t GetPhotoId();
  uint32_t GetPhotoAge();
  bool GetStreamStatus();
  bool GetCameraCaptureSuccess();

  void StreamSetFrameSize(uint16_t);
  void StreamSetFrameFps(float);
  uint16_t StreamGetFrameAverageSize();
  float StreamGetFrameAverageFps();
  void StreamClearFrameData();
  
  void CopyPhoto(camera_fb_t *);
  void CopyPhoto(String*);
  void CopyPhoto(String*, int, int);
  void CopyPhoto(char*, int, int);
  bool CopyPhoto(uint8_t **, size_t *, uint32_t);
  int GetPhotoSize();
  String GetPhoto();
  camera_fb_t *GetPhotoFb();
  PhotoExifData_t * GetPhotoExifData();
  framesize_t TransformFrameSizeDataType(uint8_t);
  void SetPhotoSending(bool);
  
  void SetFlashStatus(bool);
  bool GetFlashStatus();

  void SetPhotoQuality(uint8_t);
  void SetFrameSize(uint8_t);
  void SetBrightness(int8_t);
  void SetContrast(int8_t);
  void SetSaturation(int8_t);
  void SetAwb(bool);
  void SetAwbGain(bool);
  void SetAwbMode(uint8_t);
  void SetAec2(bool);
  void SetAeLevel(int8_t);
  void SetAecValue(uint16_t);
  void SetGainCtrl(bool);
  void SetAgcGain(uint8_t);
  void SetBpc(bool);
  void SetWpc(bool);
  void SetRawGama(bool);
  void SetHMirror(bool);
  void SetVFlip(bool);
  void SetLensC(bool);
  void SetExposureCtrl(bool);
  void SetCameraFlashEnable(bool);
  void SetCameraFlashTime(uint16_t);
  void SetCameraImageRotation(uint8_t);

  uint8_t GetPhotoQuality();
  uint8_t GetFrameSize();
  uint16_t GetFrameSizeSupported();
  bool GetFullCfgSupported();
  uint16_t GetFrameSizeWidth();
  uint16_t GetFrameSizeHeight();
  int8_t GetBrightness();
  int8_t GetContrast();
  int8_t GetSaturation();
  bool GetAwb();
  bool GetAwbGain();
  uint8_t GetAwbMode();
  bool GetAec2();
  int8_t GetAeLevel();
  uint16_t GetAecValue();
  bool GetGainCtrl();
  uint8_t GetAgcGaint();
  bool GetBpc();
  bool GetWpc();
  bool GetRawGama();
  bool GetHMirror();
  bool GetVFlip();
  bool GetLensC();
  bool GetExposureCtrl();
  bool GetCameraFlashEnable();
  uint16_t GetCameraFlashTime();
  uint8_t GetCameraImageRotation();
};

extern Camera SystemCamera; ///< Camera object

/* EOF */