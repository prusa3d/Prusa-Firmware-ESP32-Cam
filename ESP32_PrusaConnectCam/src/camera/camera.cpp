/**
   @file camera.cpp

   @brief Library for working with a camera

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   https://github.com/espressif/esp32-camera


   @bug: no know bug
*/
#include "camera.h"

/* SCCB_Write16() from the esp32-camera driver (private sccb.h). The driver of the MEGA_CCM sensor has no set_reg() */
extern "C" int SCCB_Write16(uint8_t slv_addr, uint16_t reg, uint8_t data);

Camera SystemCamera(&SystemConfig, &SystemLog, FLASH_GPIO_NUM);

/**
   @brief Init camera constructor
   @param Configuration* - pointer to Configuration class
   @param Logs* - pointer to Logs class
   @param uint8_t - flash pin
   @return none
*/
Camera::Camera(Configuration* i_conf, Logs* i_log, int8_t i_FlashPin) {
  config = i_conf;
  log = i_log;

  CameraFlashPin = i_FlashPin;
  StreamOnOff = false;
  FrameBufferHeld = false;
  MegaCcmSensor = false;
  FrameSizeSupported = 0x1FF;  /* all frame sizes from the web, until the sensor is detected */
  frameBufferSemaphore = xSemaphoreCreateMutex();

  StreamFrameSize = STREAM_FRAME_SIZE_PHOTO;
  SensorStreamSize = false;
  PhotoSettle = false;
  StreamSkipFrames = 0;
  StreamStopRequest = false;
  StreamAverageFps = 0.0;
  StreamAverageSize = 0;
  memset(&PhotoFb, 0, sizeof(PhotoFb));
  PhotoFbSize = 0;
  PhotoExifBuf = NULL;
  PhotoExifBufSize = 0;
  PhotoId = 0;
  PhotoMillis = 0;

  PhotoExifData.header = NULL;
  PhotoExifData.len = 0;
  PhotoExifData.offset = 0;
  PhotoSending = false;
  ReinitRequest = false;
  CaptureRequest = false;
  CameraCaptureFailedCounter = 0;
}

/**
   @brief Init the camera module and set the camera configuration
   @param none
   @return none
*/
void Camera::Init() {
  log->AddEvent(LogLevel_Info, F("Init camera lib"));

#if (true == ENABLE_CAMERA_FLASH)
  log->AddEvent(LogLevel_Info, F("Init GPIO"));
#if (true == CAMERA_FLASH_PWM_CTRL)
  ledcAttach(FLASH_GPIO_NUM, FLASH_PWM_FREQ, FLASH_PWM_RESOLUTION);

#elif (true == CAMERA_FLASH_DIGITAL_CTRL)
  pinMode(FLASH_GPIO_NUM, OUTPUT);
  digitalWrite(FLASH_GPIO_NUM, LOW);
#endif
  SetFlashStatus(false);
#endif

  InitCameraModule();
  ApplyCameraCfg();
  GetCameraModel();
}

/**
   @brief Init the camera module
   @param none
   @return none
*/
void Camera::InitCameraModule() {
  log->AddEvent(LogLevel_Info, F("Init camera module"));
  /* Turn-off the 'brownout detector' */
#if (true == ENABLE_BROWN_OUT_DETECTION)
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);
#endif
  esp_err_t err;

  CameraConfig.ledc_channel = LEDC_CHANNEL_0;
  CameraConfig.ledc_timer = LEDC_TIMER_0;
  CameraConfig.pin_d0 = Y2_GPIO_NUM;
  CameraConfig.pin_d1 = Y3_GPIO_NUM;
  CameraConfig.pin_d2 = Y4_GPIO_NUM;
  CameraConfig.pin_d3 = Y5_GPIO_NUM;
  CameraConfig.pin_d4 = Y6_GPIO_NUM;
  CameraConfig.pin_d5 = Y7_GPIO_NUM;
  CameraConfig.pin_d6 = Y8_GPIO_NUM;
  CameraConfig.pin_d7 = Y9_GPIO_NUM;
  CameraConfig.pin_xclk = XCLK_GPIO_NUM;
  CameraConfig.pin_pclk = PCLK_GPIO_NUM;
  CameraConfig.pin_vsync = VSYNC_GPIO_NUM;
  CameraConfig.pin_href = HREF_GPIO_NUM;
  CameraConfig.pin_sccb_sda = SIOD_GPIO_NUM;
  CameraConfig.pin_sccb_scl = SIOC_GPIO_NUM;
  CameraConfig.pin_pwdn = PWDN_GPIO_NUM;
  CameraConfig.pin_reset = RESET_GPIO_NUM;
  CameraConfig.xclk_freq_hz = 15000000;       // or 3000000; 16500000; 20000000
  CameraConfig.pixel_format = PIXFORMAT_JPEG; /* YUV422,GRAYSCALE,RGB565,JPEG */

  /* OV2640
    FRAMESIZE_QVGA (320 x 240)
    FRAMESIZE_CIF (352 x 288)
    FRAMESIZE_VGA (640 x 480)
    FRAMESIZE_SVGA (800 x 600)
    FRAMESIZE_XGA (1024 x 768)
    FRAMESIZE_SXGA (1280 x 1024)
    FRAMESIZE_UXGA (1600 x 1200)

    CAMERA_GRAB_WHEN_EMPTY - Fills buffers when they are empty. Less resources but first 'fb_count' frames might be old
    CAMERA_GRAB_LATEST     - Except when 1 frame buffer is used, queue will always contain the last 'fb_count' frames
  */

  CameraConfig.frame_size = TFrameSize;             /* FRAMESIZE_ + QVGA|CIF|VGA|SVGA|XGA|HD|SXGA|UXGA|FHD */
  CameraConfig.jpeg_quality = PhotoQuality;         /* 10-63 lower number means higher quality */
  CameraConfig.fb_count = 1;                        /* picture frame buffer alocation */
  CameraConfig.grab_mode = CAMERA_GRAB_LATEST;      /* CAMERA_GRAB_WHEN_EMPTY or CAMERA_GRAB_LATEST */
#if (true == ENABLE_PSRAM)
  CameraConfig.fb_location = CAMERA_FB_IN_PSRAM;    /* CAMERA_FB_IN_PSRAM or CAMERA_FB_IN_DRAM  */
#else
  CameraConfig.fb_location = CAMERA_FB_IN_DRAM;     /* CAMERA_FB_IN_PSRAM or CAMERA_FB_IN_DRAM  */
#endif
  
  if (CameraConfig.fb_location == CAMERA_FB_IN_DRAM) {
    log->AddEvent(LogLevel_Verbose, F("Camera frame buffer location: DRAM"));
  } else if (CameraConfig.fb_location == CAMERA_FB_IN_PSRAM) {
    log->AddEvent(LogLevel_Verbose, F("Camera frame buffer location: PSRAM"));
  } else {
    log->AddEvent(LogLevel_Verbose, F("Camera frame buffer location: Unknown"));
  }

  /* MEGA_CCM sends bigger JPEG frames than the driver buffer for the frame size (width * height / 5) and the photo is lost (cam_hal: FB-OVF).
     JPEG buffer 1 B per pixel, the JPEG from the sensor has up to ~0.7 B per pixel. The M5Stack demo uses buffer 2592 * 1944 for 5MP */
  if (true == MegaCcmSensor) {
    CameraConfig.jpeg_buffer_size = resolution[TFrameSize].width * resolution[TFrameSize].height;
  }

  /* Camera init */
  err = esp_camera_init(&CameraConfig);

  /* OV2640 sometimes does not acknowledge the register write after the register 0x39 (SCCB_Write Failed, ret 259 or 264): in set_framesize() of the driver
     (ESP_ERR_CAMERA_FAILED_TO_SET_FRAME_SIZE) or in the software reset of the sensor in the probe (Camera probe failed, ESP_FAIL).
     The next init with the same frame size usually works, esp_camera_init() calls esp_camera_deinit() after the error */
  for (uint8_t i = 1; ((err == ESP_ERR_CAMERA_FAILED_TO_SET_FRAME_SIZE) || (err == ESP_FAIL)) && (i < CAMERA_INIT_ATTEMPTS); i++) {
    log->AddEvent(LogLevel_Warning, "Camera init failed. Error: " + String(err, HEX) + ", init again. Attempt: " + String(i + 1));
    delay(CAMERA_INIT_RETRY_DELAY);
    err = esp_camera_init(&CameraConfig);
  }

  /* the sensor does not support the frame size from the configuration (MEGA_CCM supports only some of them). Use the factory frame size, otherwise the MCU restarts after every start */
  if ((err == ESP_ERR_CAMERA_FAILED_TO_SET_FRAME_SIZE) && (FrameSize != FACTORY_CFG_FRAME_SIZE)) {
    log->AddEvent(LogLevel_Warning, F("Camera does not support frame size: "), String(FrameSize));
    FrameSize = FACTORY_CFG_FRAME_SIZE;
    TFrameSize = TransformFrameSizeDataType(FrameSize);
    config->SaveFrameSize(FrameSize);
    CameraConfig.frame_size = TFrameSize;
    err = esp_camera_init(&CameraConfig);
  }

  /* first init with the MEGA_CCM sensor: init again with the bigger JPEG buffer */
  if ((err == ESP_OK) && (false == MegaCcmSensor) && (MEGA_CCM_PID == esp_camera_sensor_get()->id.PID)) {
    MegaCcmSensor = true;
    esp_camera_deinit();
    CameraConfig.jpeg_buffer_size = resolution[TFrameSize].width * resolution[TFrameSize].height;
    log->AddEvent(LogLevel_Info, F("Camera MEGA_CCM: init with JPEG buffer: "), String(CameraConfig.jpeg_buffer_size));
    err = esp_camera_init(&CameraConfig);
  }

  if (err != ESP_OK) {
    log->AddEvent(LogLevel_Warning, F("Camera init failed. Error: "), String(err, HEX));
    log->AddEvent(LogLevel_Warning, F("Reset ESP32-cam!"));
    log->LoggerFlush(LOGS_RESTART_FLUSH_TIMEOUT);
    ESP.restart();
  } 

  if (true == MegaCcmSensor) {
    MegaCcmSetup();
  }
}

/**
   @brief Setup of the MEGA_CCM sensor (PY260, M5Stack Unit CamS3 5MP) after the driver init, same as the M5Stack demo for the sensor.
          Software reset with the delay, without the delay the old hardware version of the sensor does not send frames.
          The reset sets the default resolution 320x240, the resolution from the configuration is set in the sensor again.
          The sensor supports only 320x240, 640x480, 1280x720, 1600x1200 and 1920x1080 from the web.
   @param none
   @return none
*/
void Camera::MegaCcmSetup() {
  uint8_t slv_addr = esp_camera_sensor_get()->slv_addr;
  uint8_t resolution_reg = 0x01;  /* RESOLUTION_REG: 0x01 - 320x240, 0x02 - 640x480, 0x03 - 1280x720, 0x04 - 1600x1200, 0x05 - 1920x1080 */

  if (FRAMESIZE_VGA == TFrameSize) {
    resolution_reg = 0x02;
  } else if (FRAMESIZE_HD == TFrameSize) {
    resolution_reg = 0x03;
  } else if (FRAMESIZE_UXGA == TFrameSize) {
    resolution_reg = 0x04;
  } else if (FRAMESIZE_FHD == TFrameSize) {
    resolution_reg = 0x05;
  } else if (FRAMESIZE_QVGA != TFrameSize) {
    /* factory frame size is 320x240 */
    log->AddEvent(LogLevel_Warning, F("Camera does not support frame size: "), String(FrameSize));
    FrameSize = FACTORY_CFG_FRAME_SIZE;
    TFrameSize = TransformFrameSizeDataType(FrameSize);
    config->SaveFrameSize(FrameSize);
  }

  /* CAMERA_RST_REG 0x0102: 0, 100 ms, 1, 1 s for the sensor init. The reset sets the default values */
  int ret = SCCB_Write16(slv_addr, 0x0102, 0x00);
  delay(100);
  ret += SCCB_Write16(slv_addr, 0x0102, 0x01);
  delay(1000);
  ret += SCCB_Write16(slv_addr, 0x0120, 0x01);            /* PIXEL_FMT_REG: JPEG */
  ret += SCCB_Write16(slv_addr, 0x0121, resolution_reg);  /* RESOLUTION_REG */
  log->AddEvent(LogLevel_Info, F("Camera MEGA_CCM setup. Ret: "), String(ret));
}

/**
   @brief Load camera CFG from EEPROM
   @param none
   @return none
*/
void Camera::LoadCameraCfgFromEeprom() {
  log->AddEvent(LogLevel_Info, F("Load camera CFG from EEPROM"));
  PhotoQuality = config->LoadPhotoQuality();
  FrameSize = config->LoadFrameSize();
  TFrameSize = TransformFrameSizeDataType(config->LoadFrameSize());
  brightness = config->LoadBrightness();
  contrast = config->LoadContrast();
  saturation = config->LoadSaturation();
  awb = config->LoadAwb();
  awb_gain = config->LoadAwbGain();
  wb_mode = config->LoadAwbMode();
  aec2 = config->LoadAec2();
  ae_level = config->LoadAeLevel();
  aec_value = config->LoadAecValue();
  gain_ctrl = config->LoadGainCtrl();
  agc_gain = config->LoadAgcGain();
  bpc = config->LoadBpc();
  wpc = config->LoadWpc();
  raw_gama = config->LoadRawGama();
  hmirror = config->LoadHmirror();
  vflip = config->LoadVflip();
  lensc = config->LoadLensCorrect();
  exposure_ctrl = config->LoadExposureCtrl();
  CameraFlashEnable = config->LoadCameraFlashEnable();
  CameraFlashTime = config->LoadCameraFlashTime();
  imageExifRotation = config->LoadCameraImageExifRotation();
  StreamFrameSize = config->LoadStreamFrameSize();
}

/**
   @brief transform uint8_t from web interface to framesize_t
   @param uint8_t - int value from web
   @return framesize_t
*/
framesize_t Camera::TransformFrameSizeDataType(uint8_t i_data) {
  framesize_t ret = FRAMESIZE_QVGA;
  switch (i_data) {
    case 0:
      ret = FRAMESIZE_QVGA;
      break;
    case 1:
      ret = FRAMESIZE_CIF;
      break;
    case 2:
      ret = FRAMESIZE_VGA;
      break;
    case 3:
      ret = FRAMESIZE_SVGA;
      break;
    case 4:
      ret = FRAMESIZE_XGA;
      break;
    case 5:
      ret = FRAMESIZE_SXGA;
      break;
    case 6:
      ret = FRAMESIZE_UXGA;
      break;
    case 7:
      ret = FRAMESIZE_HD;
      break;
    case 8:
      ret = FRAMESIZE_FHD;
      break;
    default:
      ret = FRAMESIZE_QVGA;
      log->AddEvent(LogLevel_Warning, F("Bad frame size. Set default value. "), String(i_data));
      break;
  }

  return ret;
}

/**
   @brief Function set photo sending status
   @param bool i_data - true = on, false = off
   @return none
*/
void Camera::SetPhotoSending(bool i_data) {
  PhotoSending = i_data;
}

/**
   @brief Function set flash status
   @param bool i_data - true = on, false = off
   @return none
*/
void Camera::SetFlashStatus(bool i_data) {
#if (true == ENABLE_CAMERA_FLASH)
/* PWM control of the FLASH */
#if (true == CAMERA_FLASH_PWM_CTRL)
  if (true == i_data) {
    ledcWrite(FLASH_GPIO_NUM, FLASH_ON_STATUS);
  } else if (false == i_data) {
    ledcWrite(FLASH_GPIO_NUM, FLASH_OFF_STATUS);
  }

/* Digital control of the FLASH */
#elif (true == CAMERA_FLASH_DIGITAL_CTRL)
  if (true == i_data) {
    digitalWrite(FLASH_GPIO_NUM, HIGH);
  } else if (false == i_data) {
    digitalWrite(FLASH_GPIO_NUM, LOW);
  }
#endif

/* rgbLedWrite control of the FLASH */
#if (true == CAMERA_FLASH_NEOPIXEL)
  if (true == i_data) {
    rgbLedWrite(FLASH_NEOPIXEL_LED_PIN, RGB_BRIGHTNESS, RGB_BRIGHTNESS, RGB_BRIGHTNESS);
  } else if (false == i_data) {
    rgbLedWrite(FLASH_NEOPIXEL_LED_PIN, 0, 0, 0);
  }
#endif
#endif
}

/**
   @brief Function get flash status
   @param none
   @return bool - true = on, false = off
*/
bool Camera::GetFlashStatus() {
#if (true == ENABLE_CAMERA_FLASH)
#if (true == CAMERA_FLASH_PWM_CTRL)
  if (ledcRead(FLASH_GPIO_NUM) == FLASH_OFF_STATUS) {
    return false;
  } else if (ledcRead(FLASH_GPIO_NUM) == FLASH_ON_STATUS) {
    return true;
  }

#elif (true == CAMERA_FLASH_DIGITAL_CTRL)
  if (digitalRead(FLASH_GPIO_NUM) == LOW) {
    return false;
  } else if (digitalRead(FLASH_GPIO_NUM) == HIGH) {
    return true;
  }
#endif
#endif
  return false;
}

/**
   @brief Function set camer acfg
   @param none
   @return none
*/
void Camera::ApplyCameraCfg() {
  log->AddEvent(LogLevel_Info, F("Set camera CFG"));

  /* sensor configuration */
  sensor = esp_camera_sensor_get();

  /* NULL without the initialized camera driver, e.g. a setting from the web during ReinitCameraModule() in the photo task */
  if (NULL == sensor) {
    log->AddEvent(LogLevel_Error, F("Camera sensor is NULL. Skip camera CFG"));
    return;
  }

  /* MEGA_CCM: levels are 0-based with the neutral value in the middle (brightness 4, contrast 3, saturation 3), JPEG quality only 0 - high, 1 - default, 2 - low.
     Exposure and gain are automatic in the sensor, the manual settings of the driver (aec_value, agc_gain) are not used. Other settings are not supported by the sensor */
  if (true == MegaCcmSensor) {
    sensor->set_brightness(sensor, brightness + 4);
    sensor->set_contrast(sensor, contrast + 3);
    sensor->set_saturation(sensor, saturation + 3);
    sensor->set_special_effect(sensor, 0);
    sensor->set_wb_mode(sensor, wb_mode);
    sensor->set_hmirror(sensor, hmirror);
    sensor->set_vflip(sensor, vflip);
    sensor->set_quality(sensor, (PhotoQuality <= 20) ? 0 : ((PhotoQuality <= 40) ? 1 : 2));
    return;
  }

  sensor->set_brightness(sensor, brightness);         // -2 to 2
  sensor->set_contrast(sensor, contrast);             // -2 to 2
  sensor->set_saturation(sensor, saturation);         // -2 to 2
  sensor->set_special_effect(sensor, 0);              // 0 to 6 (0 - No Effect, 1 - Negative, 2 - Grayscale, 3 - Red Tint, 4 - Green Tint, 5 - Blue Tint, 6 - Sepia)
  sensor->set_whitebal(sensor, awb);                  // automatic white balancing 0 = disable , 1 = enable
  sensor->set_awb_gain(sensor, awb_gain);             // automatic white balancing gain 0 = disable , 1 = enable
  sensor->set_wb_mode(sensor, wb_mode);               // white balancing mode 0 to 4 - if awb_gain enabled (0 - Auto, 1 - Sunny, 2 - Cloudy, 3 - Office, 4 - Home)
  sensor->set_exposure_ctrl(sensor, exposure_ctrl);   // exposition controll 0 = disable , 1 = enable
  sensor->set_aec2(sensor, aec2);                     // enable exposition controll 0 = disable , 1 = enable
  sensor->set_ae_level(sensor, ae_level);             // automatic exposition level -2 to 2
  sensor->set_aec_value(sensor, aec_value);           // expozition time - 0 to 1200
  sensor->set_gain_ctrl(sensor, gain_ctrl);           // automatic gain controll 0 = disable , 1 = enable
  sensor->set_agc_gain(sensor, agc_gain);             // automatic gain controll level 0 to 30
  sensor->set_gainceiling(sensor, (gainceiling_t)0);  // maximum gain 0 to 6
  sensor->set_bpc(sensor, bpc);                       // bad pixel correction 0 = disable , 1 = enable
  sensor->set_wpc(sensor, wpc);                       // white pixel correction 0 = disable , 1 = enable
  sensor->set_raw_gma(sensor, raw_gama);              // raw gama correction 0 = disable , 1 = enable
  sensor->set_lenc(sensor, lensc);                    // lens correction 0 = disable , 1 = enable
  sensor->set_hmirror(sensor, hmirror);               // horizontal mirror 0 = disable , 1 = enable
  sensor->set_vflip(sensor, vflip);                   // vertical flip 0 = disable , 1 = enable
  sensor->set_dcw(sensor, 1);                         // 0 = disable , 1 = enable
  sensor->set_colorbar(sensor, 0);                    // external collor lines, 0 = disable , 1 = enable
}

/**
   @brief Function for reinit camera module. Under frameBufferSemaphore: deinit frees the queues and frame buffers of the driver,
          esp_camera_fb_get() in another task (photo, stream, web) would use them (assert in xQueueReceive).
          The caller must not hold frameBufferSemaphore, it is not recursive.
   @param none
   @return none
*/
void Camera::ReinitCameraModule() {
  xSemaphoreTake(frameBufferSemaphore, portMAX_DELAY);
  esp_err_t err = esp_camera_deinit();
  if (err != ESP_OK) {
    log->AddEvent(LogLevel_Warning, F("Camera error deinit camera module. Error: "), String(err, HEX));
  }
  /* deinit released the frame buffers of the driver */
  FrameBufferHeld = false;
  delay(100);
  InitCameraModule();
  ApplyCameraCfg();
  /* the init sets the frame size of the photo, the stream can run in the meantime */
  if ((GetSensorFrameSize() != TFrameSize) && (NULL != sensor)) {
    sensor->set_framesize(sensor, GetSensorFrameSize());
  }
  StreamSkipFrames = 2;
  xSemaphoreGive(frameBufferSemaphore);
}

/**
   @brief Reinit the camera module after the change of the frame size or the photo quality (web, serial console). Called by the photo task
          before sending the photo. The photo task sends the photo to Prusa Connect and saves it to the SD card from the frame buffer
          of the driver without frameBufferSemaphore, the reinit from the web (async_tcp) released the frame buffer during it (crash in SavePhotoToSdCard()).
   @param none
   @return none
*/
void Camera::ProcessReinitRequest() {
  if (true == ReinitRequest) {
    ReinitRequest = false;
    log->AddEvent(LogLevel_Info, F("Reinit camera module, new frame size or photo quality"));
    ReinitCameraModule();
  }
}

/**
   @brief Request the photo from the web (Refresh Snapshot), the photo task captures it (ProcessCaptureRequest()).
          The capture in the web server (async_tcp) during sending the photo of the photo task cleared CameraCaptureSuccess (the photo was not sent),
          and the reinit after the failed captures released the frame buffer used by the photo task
   @param none
   @return none
*/
void Camera::SetCaptureRequest() {
  CaptureRequest = true;
}

/**
   @brief Capture the photo requested from the web. Called by the photo task, not during sending and saving the photo
   @param none
   @return none
*/
void Camera::ProcessCaptureRequest() {
  if (true == CaptureRequest) {
    CaptureRequest = false;
    log->AddEvent(LogLevel_Verbose, F("Capture photo requested from the web"));
    CapturePhoto();
  }
}

/**
   @brief Function for get camera model and type
   @param void
   @return none
*/
void Camera::GetCameraModel() {
  log->AddEvent(LogLevel_Info, F("Get camera model and type"));
  if (sensor == NULL) {
    log->AddEvent(LogLevel_Error, F("Camera sensor is NULL"));
    return;
  } 
  
  camera_sensor_info_t *info = esp_camera_sensor_get_info(&sensor->id);
  if (info == NULL) {
    log->AddEvent(LogLevel_Error, F("Camera sensor info is NULL"));
    return;
  }

  CameraType = (camera_pid_t) sensor->id.PID;
  CameraName = info->name;

  /* frame sizes from the web supported by the sensor, the same rule as in the driver: frame size <= max_size of the sensor.
     MEGA_CCM supports only 320x240, 640x480, 1280x720, 1600x1200 and 1920x1080 (MegaCcmSetup()) */
  if (true == MegaCcmSensor) {
    FrameSizeSupported = (1 << 0) | (1 << 2) | (1 << 6) | (1 << 7) | (1 << 8);
  } else {
    FrameSizeSupported = 0;
    for (uint8_t i = 0; i <= FRAME_SIZE_VALUE_MAX; i++) {
      if (TransformFrameSizeDataType(i) <= info->max_size) {
        FrameSizeSupported |= (1 << i);
      }
    }
  }

  /* EXIF make and model from the detected sensor. Make is known only for OmniVision (OV) and GalaxyCore (GC) sensors */
  const char *make = "";
  if (0 == strncmp(info->name, "OV", 2)) {
    make = "OmniVision";
  } else if (0 == strncmp(info->name, "GC", 2)) {
    make = "GalaxyCore";
  }
  update_exif_camera(make, info->name);

  log->AddEvent(LogLevel_Info, F("Camera type: "), String(CameraType));
  log->AddEvent(LogLevel_Info, F("Camera name: "), String(CameraName));
  log->AddEvent(LogLevel_Info, F("Camera model: "), String(info->model));
  log->AddEvent(LogLevel_Info, F("Camera PID: "), String(info->pid));
  log->AddEvent(LogLevel_Info, F("Camera MAX framesize: "), String(info->max_size));
  log->AddEvent(LogLevel_Info, F("Camera supported framesizes: "), String(FrameSizeSupported, BIN));
  log->AddEvent(LogLevel_Info, F("Camera support jpeg: "), String(info->support_jpeg));
}

/**
   @brief Capture Photo and Save it to string array
   @param none
   @return none
*/
void Camera::CapturePhoto() {

  /* Check if photo is already sending */
  if (true == PhotoSending) {
    log->AddEvent(LogLevel_Info, F("Sending photo"));
    return;
  }

  if (!xSemaphoreTake(frameBufferSemaphore, portMAX_DELAY)) {
    log->AddEvent(LogLevel_Error, F("Failed to take frame buffer semaphore"));
    return;
  }

  /* the stream waits for the semaphore. With another resolution of the stream, the sensor is set to the resolution of the photo for a moment */
  const bool streaming = StreamOnOff;
  bool captured = false;
  ReturnFrameBufferToDriver();
  if ((true == SetSensorStreamSize(false)) || (true == PhotoSettle)) {
    PhotoSettle = false;
    /* frames with the old size, and then the exposure settles */
    const uint32_t start = millis();
    for (int i = 0; (i < 12) && ((i < 3) || ((millis() - start) < STREAM_PHOTO_SETTLE_TIME)); i++) {
      camera_fb_t *frame = esp_camera_fb_get();
      if (NULL == frame) {
        break;
      }
      esp_camera_fb_return(frame);
    }
  }

  CameraCaptureSuccess = false;
  /* check flash, and enable FLASH LED */
  if (true == CameraFlashEnable) {
    SetFlashStatus(true);
    delay(CameraFlashTime);
  }

  /* return the photo from the previous cycle, only when it is still held */
  ReturnFrameBufferToDriver();

  /* Capturing a training photo. Without this sequence, the camera will not obtain the current photo but photo from the previous cycle. */
  FrameBuffer = esp_camera_fb_get();
  FrameBufferHeld = (NULL != FrameBuffer);
  if (FrameBuffer) {
    ReturnFrameBufferToDriver();
    log->AddEvent(LogLevel_Verbose, F("Camera capture training photo"));
  } else {
    esp_camera_fb_return(FrameBuffer);
    log->AddEvent(LogLevel_Error, F("Camera capture failed training photo"));
    //ReinitCameraModule();
  }

  int attempts = 0;
  const int maxAttempts = 5;
  PhotoExifData.header = NULL;
  do {
    /* return invalid frame buffer from the previous attempt to the camera driver. Camera has only one frame buffer */
    if ((attempts > 0) && (FrameBuffer != NULL)) {
      ReturnFrameBufferToDriver();
      FrameBuffer = NULL;
    }

    log->AddEvent(LogLevel_Info, F("Taking photo..."));

    FrameBuffer = esp_camera_fb_get();
    FrameBufferHeld = (NULL != FrameBuffer);
    if (!FrameBuffer) {
      CameraCaptureFailedCounter++;
      log->AddEvent(LogLevel_Error, F("Camera capture failed! photo. Attempt: "), String(CameraCaptureFailedCounter));
      /* without return: below is disabled flash, released semaphore and checked counter for reinit camera module */
      break;
    }

    char buf[150] = { '\0' };
    uint8_t ControlFlag = (uint8_t)FrameBuffer->buf[15];
    sprintf(buf, "The picture has been saved. Size: %d bytes, Photo resolution: %zu x %zu", FrameBuffer->len, FrameBuffer->width, FrameBuffer->height);
    log->AddEvent(LogLevel_Info, buf);

    if (ControlFlag != 0x00) {
      log->AddEvent(LogLevel_Error, "Camera capture failed! flag: " + String(ControlFlag, HEX));
      FrameBuffer->len = 0;

    } else {
      log->AddEvent(LogLevel_Info, F("Photo OK! "), String(ControlFlag, HEX));
      CameraCaptureFailedCounter = 0;

      /* generate exif header */
      update_exif_from_cfg(imageExifRotation);
      get_exif_header(FrameBuffer, &PhotoExifData.header, &PhotoExifData.len);
      PhotoExifData.offset = get_jpeg_data_offset(FrameBuffer);
      captured = true;
      
      if (PhotoExifData.header != NULL) {
        log->AddEvent(LogLevel_Info, F("Exif header OK! Len: "), String(PhotoExifData.len));
      } else {
        log->AddEvent(LogLevel_Error, F("Exif header failed! "), String(PhotoExifData.len));
      }
    }

    attempts++;
    if (attempts >= maxAttempts) {
      log->AddEvent(LogLevel_Error, F("Failed to capture a valid photo after max attempts"));
      break;
    }
  } while (!(FrameBuffer->len > 100));

  /* Disable flash */
  if (true == CameraFlashEnable) {
    SetFlashStatus(false);
  }

  /* sending and saving uses the copy, the stream can overwrite the frame buffer */
  if ((true == captured) && (true == KeepPhoto())) {
    /* random start, so that an open web page also notices the first photo after a restart */
    PhotoId = (0 == PhotoId) ? (esp_random() >> 8) + 1 : PhotoId + 1;
    PhotoMillis = millis();
    CameraCaptureSuccess = true;
  }

  if (true == streaming) {
    ReturnFrameBufferToDriver();
    if (true == SetSensorStreamSize(true)) {
      StreamSkipFrames = 2;
    }
  }
  xSemaphoreGive(frameBufferSemaphore);

  /* Reinit camera module if photo capture failed */
  if (CameraCaptureFailedCounter > CAMERA_MAX_FAIL_CAPTURE) { 
    log->AddEvent(LogLevel_Error, F("Camera capture failed! photo max attempts"));
    CameraCaptureFailedCounter = 0;
    ReinitCameraModule();
  }
}

/**
   @brief Capture one frame of the stream and copy it to the buffer of the stream. The frame buffer is returned to the camera driver
          right away: the stream does not read it during sending, so the camera can be initialized again (new resolution) while the stream runs
   @param uint8_t ** - buffer of the stream in PSRAM, allocated or enlarged here. The caller releases it with heap_caps_free()
   @param size_t * - size of the buffer
   @param size_t * - length of the frame
   @return bool - true = frame captured, false = capture failed
*/
bool Camera::CaptureStream(uint8_t **io_buf, size_t *io_size, size_t *o_len) {
  xSemaphoreTake(frameBufferSemaphore, portMAX_DELAY);
  ReturnFrameBufferToDriver();

  const int maxAttempts = 5;
  for (int attempts = 0; attempts < maxAttempts; ) {
    FrameBuffer = esp_camera_fb_get();
    FrameBufferHeld = (NULL != FrameBuffer);
    if (NULL == FrameBuffer) {
      log->AddEvent(LogLevel_Error, F("Camera capture failed! stream"));
      break;
    }

    /* frames captured before the change of the frame size */
    if (StreamSkipFrames > 0) {
      StreamSkipFrames--;
      ReturnFrameBufferToDriver();
      continue;
    }

    /* check if photo is correctly saved */
    if (FrameBuffer->len > 100) {
      break;
    }
    ReturnFrameBufferToDriver();
    attempts++;
  }

  if (false == FrameBufferHeld) {
    log->AddEvent(LogLevel_Error, F("Failed to capture a valid stream frame"));
    xSemaphoreGive(frameBufferSemaphore);
    return false;
  }

  /* EXIF header for the rotated image, it replaces the beginning of the JPEG data (up to offset). Not PhotoExifData, it belongs to the photo */
  PhotoExifData_t exif = { NULL, 0, 0 };
#if (true == CAMERA_EXIF_ROTATION_STREAM)
  if (1 != imageExifRotation) { /* 1 = image rotation 0 degree */
    update_exif_from_cfg(imageExifRotation);
    get_exif_header(FrameBuffer, &exif.header, &exif.len);
    exif.offset = get_jpeg_data_offset(FrameBuffer);
    if ((NULL == exif.header) || (exif.offset > FrameBuffer->len)) {
      exif = { NULL, 0, 0 };
    }
  }
#endif

  /* copy for the stream. 25 % reserve, the size of the JPEG changes with the scene */
  const size_t len = exif.len + FrameBuffer->len - exif.offset;
  if (*io_size < len) {
    heap_caps_free(*io_buf);
    *io_size = len + (len / 4);
    *io_buf = (uint8_t *)heap_caps_malloc(*io_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  }
  bool ret = (NULL != *io_buf);
  if (true == ret) {
    if (NULL != exif.header) {
      memcpy(*io_buf, exif.header, exif.len);
    }
    memcpy(*io_buf + exif.len, FrameBuffer->buf + exif.offset, FrameBuffer->len - exif.offset);
    *o_len = len;
  } else {
    *io_size = 0;
    log->AddEvent(LogLevel_Error, F("Failed to allocate memory for the stream"));
  }

  ReturnFrameBufferToDriver();
  xSemaphoreGive(frameBufferSemaphore);
  return ret;
}

/**
   @brief Capture Return Frame Buffer
   @param none
   @return none
*/
void Camera::CaptureReturnFrameBuffer() {
  xSemaphoreTake(frameBufferSemaphore, portMAX_DELAY);
  ReturnFrameBufferToDriver();
  xSemaphoreGive(frameBufferSemaphore);
}

/**
   @brief Return the frame buffer to the camera driver, only when it is held (taken by esp_camera_fb_get() and not returned yet).
          The driver marks a returned buffer as free and writes the next frame into it. When a buffer, which is not held, is returned
          again, the driver overwrites the frame waiting in its queue, and the next esp_camera_fb_get() gets a corrupted frame
          (camera has only one frame buffer). Call with frameBufferSemaphore taken.
   @param none
   @return none
*/
void Camera::ReturnFrameBufferToDriver() {
  if ((true == FrameBufferHeld) && (NULL != FrameBuffer)) {
    esp_camera_fb_return(FrameBuffer);
  }
  FrameBufferHeld = false;
}

/**
   @brief Start the stream. Not possible when another stream runs, the camera has one frame buffer
   @param none
   @return bool - true = stream started
*/
bool Camera::StartStream() {
  xSemaphoreTake(frameBufferSemaphore, portMAX_DELAY);
  bool ret = (false == StreamOnOff);
  if (true == ret) {
    StreamStopRequest = false;
    StreamOnOff = true;
    ReturnFrameBufferToDriver();
    StreamSkipFrames = (true == SetSensorStreamSize(true)) ? 2 : 0;
  }
  xSemaphoreGive(frameBufferSemaphore);
  if (true == ret) {
    log->AddEvent(LogLevel_Info, F("Camera video stream: on"));
  }
  return ret;
}

/**
   @brief Stop the stream and request a new photo
   @param none
   @return none
*/
void Camera::StopStream() {
  xSemaphoreTake(frameBufferSemaphore, portMAX_DELAY);
  StreamOnOff = false;
  ReturnFrameBufferToDriver();
  PhotoSettle = SetSensorStreamSize(false);
  CaptureRequest = true;
  xSemaphoreGive(frameBufferSemaphore);
  log->AddEvent(LogLevel_Info, F("Camera video stream: off"));
}

/**
   @brief End the stream on request of the web page. Safari does not close the connection when the page shows another image
   @param none
   @return none
*/
void Camera::SetStreamStopRequest() {
  StreamStopRequest = true;
}

/**
   @brief Get request for the end of the stream
   @param none
   @return bool - true = end the stream
*/
bool Camera::GetStreamStopRequest() {
  return StreamStopRequest;
}

/**
   @brief Frame size for the sensor. The frame buffer is allocated for the photo, the stream can use only the same or a smaller size
   @param none
   @return framesize_t - frame size
*/
framesize_t Camera::GetSensorFrameSize() {
  if ((true == SensorStreamSize) && (StreamFrameSize <= FRAME_SIZE_VALUE_MAX) && (0 != (GetStreamFrameSizeSupported() & (1 << StreamFrameSize)))) {
    return TransformFrameSizeDataType(StreamFrameSize);
  }
  return TFrameSize;
}

/**
   @brief Set the sensor to the frame size of the stream or of the photo. Call with frameBufferSemaphore taken and the frame buffer returned
   @param bool - true = stream, false = photo
   @return bool - true = frame size changed, next frames can still have the old size
*/
bool Camera::SetSensorStreamSize(bool i_stream) {
  framesize_t old_size = GetSensorFrameSize();
  SensorStreamSize = i_stream;
  framesize_t new_size = GetSensorFrameSize();
  if ((old_size == new_size) || (NULL == sensor)) {
    return false;
  }
  sensor->set_framesize(sensor, new_size);
  return true;
}

/**
   @brief Frame sizes for the stream: supported by the sensor, and not bigger than the photo
   @param none
   @return uint16_t - bit = frame size value from the web
*/
uint16_t Camera::GetStreamFrameSizeSupported() {
  /* MEGA_CCM is set up only during the init */
  if (true == MegaCcmSensor) {
    return 0;
  }
  uint16_t ret = 0;
  for (uint8_t i = 0; i <= FRAME_SIZE_VALUE_MAX; i++) {
    framesize_t size = TransformFrameSizeDataType(i);
    if ((0 != (FrameSizeSupported & (1 << i))) && (resolution[size].width <= resolution[TFrameSize].width) && (resolution[size].height <= resolution[TFrameSize].height)) {
      ret |= (1 << i);
    }
  }
  return ret;
}

/**
   @brief Set and save the frame size of the stream, also while it runs
   @param uint8_t - value from the web, STREAM_FRAME_SIZE_PHOTO = same as the photo
   @return none
*/
void Camera::SetStreamFrameSize(uint8_t i_data) {
  if ((STREAM_FRAME_SIZE_PHOTO != i_data) && ((i_data > FRAME_SIZE_VALUE_MAX) || (0 == (GetStreamFrameSizeSupported() & (1 << i_data))))) {
    log->AddEvent(LogLevel_Warning, F("Resolution not supported for the stream: "), String(i_data));
    return;
  }

  xSemaphoreTake(frameBufferSemaphore, portMAX_DELAY);
  ReturnFrameBufferToDriver();
  SetSensorStreamSize(false);
  StreamFrameSize = i_data;
  if (true == StreamOnOff) {
    SetSensorStreamSize(true);
    StreamSkipFrames = 2;
  }
  xSemaphoreGive(frameBufferSemaphore);

  config->SaveStreamFrameSize(i_data);
}

/**
   @brief Get the frame size of the stream
   @param none
   @return uint8_t - value from the web, STREAM_FRAME_SIZE_PHOTO = same as the photo, also when the saved size is bigger than the photo
*/
uint8_t Camera::GetStreamFrameSize() {
  if ((StreamFrameSize <= FRAME_SIZE_VALUE_MAX) && (0 != (GetStreamFrameSizeSupported() & (1 << StreamFrameSize)))) {
    return StreamFrameSize;
  }
  return STREAM_FRAME_SIZE_PHOTO;
}

/**
   @brief Copy the captured photo and its EXIF header to PSRAM (GetPhotoFb(), GetPhotoExifData()). Sending takes several seconds,
          and the stream uses the only frame buffer of the camera in the meantime. Call with frameBufferSemaphore taken
   @param none
   @return bool - true = copy created, false = not enough memory
*/
bool Camera::KeepPhoto() {
  if ((false == FrameBufferHeld) || (0 == FrameBuffer->len)) {
    return false;
  }

  /* 25 % reserve, the size of the JPEG changes with the scene */
  uint8_t *buf = PhotoFb.buf;
  if (PhotoFbSize < FrameBuffer->len) {
    heap_caps_free(buf);
    PhotoFbSize = FrameBuffer->len + (FrameBuffer->len / 4);
    buf = (uint8_t *)heap_caps_malloc(PhotoFbSize, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  }
  PhotoFb = *FrameBuffer;
  PhotoFb.buf = buf;
  if (NULL == buf) {
    PhotoFbSize = 0;
    PhotoFb.len = 0;
    log->AddEvent(LogLevel_Error, F("Failed to allocate memory for the photo"));
    return false;
  }
  memcpy(buf, FrameBuffer->buf, FrameBuffer->len);

  /* the header from get_exif_header() is static, the stream changes it. Without the copy the photo is sent without EXIF */
  if (NULL != PhotoExifData.header) {
    if (PhotoExifBufSize < PhotoExifData.len) {
      heap_caps_free(PhotoExifBuf);
      PhotoExifBufSize = PhotoExifData.len;
      PhotoExifBuf = (uint8_t *)heap_caps_malloc(PhotoExifBufSize, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }
    if (NULL != PhotoExifBuf) {
      memcpy(PhotoExifBuf, PhotoExifData.header, PhotoExifData.len);
    } else {
      PhotoExifBufSize = 0;
    }
    PhotoExifData.header = PhotoExifBuf;
  }
  return true;
}

/**
   @brief Get ID of the last photo, changes with every captured photo
   @param none
   @return uint32_t - ID, 0 = no photo
*/
uint32_t Camera::GetPhotoId() {
  return PhotoId;
}

/**
   @brief Get age of the last photo. Does not need the NTP time
   @param none
   @return uint32_t - age [ms]
*/
uint32_t Camera::GetPhotoAge() {
  return millis() - PhotoMillis;
}

/**
   @brief Get Stream Status
   @param none
   @return bool - true = on, false = off
*/
bool Camera::GetStreamStatus() {
  return StreamOnOff;
}

bool Camera::GetCameraCaptureSuccess() {
  return CameraCaptureSuccess;
}

/**
   @brief Set Frame Size
   @param uint16_t - frame size
   @return none
*/
void Camera::StreamSetFrameSize(uint16_t i_data) {
  StreamAverageSize = (StreamAverageSize + i_data) / 2;
}

/**
   @brief Set average Frame Fps
   @param float - frame fps
   @return none
*/
void Camera::StreamSetFrameFps(float i_data) {
  StreamAverageFps = (StreamAverageFps > 0.0) ? ((StreamAverageFps + i_data) / 2.0) : i_data;
}

/**
   @brief Get average stream Frame Size
   @param none
   @return uint16_t - frame size
*/
uint16_t Camera::StreamGetFrameAverageSize() {
  return StreamAverageSize;
}

/**
   @brief Get average stream Frame Fps
   @param none
   @return float - frame fps
*/
float Camera::StreamGetFrameAverageFps() {
  return StreamAverageFps;
}

/**
   @brief Clear Frame Data
   @param none
   @return none
*/
void Camera::StreamClearFrameData() {
  StreamAverageFps = 0.0;
  StreamAverageSize = 0;
}

/**
   @brief Get Photo
   @param none
   @return String - photo
*/
String Camera::GetPhoto() {
  Photo = "";
  for (size_t i = 0; i < FrameBuffer->len; i++) {
    Photo += (char)FrameBuffer->buf[i];
  }
  return Photo;
}

/**
   @brief Get the copy of the photo created by KeepPhoto()
   @param none
   @return camera_fb_t* - photo frame buffer
*/
camera_fb_t* Camera::GetPhotoFb() {
  return &PhotoFb;
}

/**
   @brief Get Photo Exif Data
   @param none
   @return PhotoExifData_t* - photo exif data
*/
PhotoExifData_t* Camera::GetPhotoExifData() {
  return &PhotoExifData;
}

/**
   @brief Copy Photo
   @param camera_fb_t* - pointer to camera_fb_t
   @return none
*/
void Camera::CopyPhoto(camera_fb_t* i_data) {
  *i_data = *FrameBuffer;
}

/**
   @brief Copy the last photo (EXIF header + JPEG data) to PSRAM under the frame buffer semaphore.
          The copy is sent by the web server, the photo task can capture a new photo during sending
   @param uint8_t ** - pointer to the copy of the photo. The caller releases it with heap_caps_free()
   @param size_t * - length of the copy
   @param uint32_t - maximum waiting for the frame buffer semaphore [ms]
   @return bool - true = copy created
*/
bool Camera::CopyPhoto(uint8_t **o_buf, size_t *o_len, uint32_t i_timeout) {
  *o_buf = NULL;
  *o_len = 0;

  if (pdTRUE != xSemaphoreTake(frameBufferSemaphore, pdMS_TO_TICKS(i_timeout))) {
    return false;
  }

  if ((true == CameraCaptureSuccess) && (NULL != PhotoFb.buf) && (PhotoFb.len > 0)) {
    /* EXIF header replaces the beginning of the JPEG data (up to offset) */
    bool exif = ((NULL != PhotoExifData.header) && (PhotoExifData.offset <= PhotoFb.len));
    size_t exif_len = (true == exif) ? PhotoExifData.len : 0;
    size_t jpeg_offset = (true == exif) ? PhotoExifData.offset : 0;
    size_t len = exif_len + PhotoFb.len - jpeg_offset;

    uint8_t *buf = (uint8_t *)heap_caps_malloc(len, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (NULL != buf) {
      if (true == exif) {
        memcpy(buf, PhotoExifData.header, exif_len);
      }
      memcpy(buf + exif_len, PhotoFb.buf + jpeg_offset, PhotoFb.len - jpeg_offset);
      *o_buf = buf;
      *o_len = len;
    }
  }

  xSemaphoreGive(frameBufferSemaphore);
  return (NULL != *o_buf);
}

/**
   @brief Copy Photo
   @param String* - pointer to string
   @return none
*/
void Camera::CopyPhoto(String* i_data) {
  Photo = "";
  for (size_t i = 0; i < FrameBuffer->len; i++) {
    Photo += (char)FrameBuffer->buf[i];
  }
  *i_data = Photo;
}

/**
 * @brief Copy photo from frame buffer to string array with range
 * 
 * @param i_data - pointer to string 
 * @param i_from - start index
 * @param i_to - end index
 */
void Camera::CopyPhoto(String* i_data, int i_from, int i_to) {
  *i_data = "";

  for (int i = i_from; i < i_to; i++) {
    *i_data += (char)FrameBuffer->buf[i];
  }
}

/**
 * @brief Copy photo from frame buffer to char array with range
 * 
 * @param i_data - pointer to char array
 * @param i_from - start index
 * @param i_to - end index
 */
void Camera::CopyPhoto(char* i_data, int i_from, int i_to) {
  int length = i_to - i_from;
  memcpy(i_data, FrameBuffer->buf + i_from, length);
  i_data[length + 1] = '\0';
}

/**
 * @brief Get Photo Size
 * 
 * @return int - photo size
 */
int Camera::GetPhotoSize() {
  log->AddEvent(LogLevel_Verbose, F("Photo size: "), String(FrameBuffer->len));
  return (int)FrameBuffer->len;
}

/**
   @brief Set Photo Quality. The camera module is reinitialized by the photo task (ProcessReinitRequest())
   @param uint8_t - photo quality
   @return none
*/
void Camera::SetPhotoQuality(uint8_t i_data) {
  config->SavePhotoQuality(i_data);
  PhotoQuality = i_data;
  ReinitRequest = true;
}

/**
   @brief Set Frame Size. The camera module is reinitialized by the photo task (ProcessReinitRequest())
   @param uint8_t - frame size
   @return none
*/
void Camera::SetFrameSize(uint8_t i_data) {
  config->SaveFrameSize(i_data);
  FrameSize = i_data;
  TFrameSize = TransformFrameSizeDataType(i_data);
  ReinitRequest = true;
}

/**
   @brief Set Brightness
   @param int8_t - brightness
   @return none
*/
void Camera::SetBrightness(int8_t i_data) {
  config->SaveBrightness(i_data);
  brightness = i_data;
  ApplyCameraCfg();
}

/**
   @brief Set Contrast
   @param int8_t - contrast
   @return none
*/
void Camera::SetContrast(int8_t i_data) {
  config->SaveContrast(i_data);
  contrast = i_data;
  ApplyCameraCfg();
}

/**
   @brief Set Saturation
   @param int8_t - saturation
   @return none
*/
void Camera::SetSaturation(int8_t i_data) {
  config->SaveSaturation(i_data);
  saturation = i_data;
  ApplyCameraCfg();
}

/**
   @brief Set automatic white balance
   @param bool - automatic white balance
   @return none
*/
void Camera::SetAwb(bool i_data) {
  config->SaveAwb(i_data);
  awb = i_data;
  ApplyCameraCfg();
}

/**
   @brief Set automatic white balance gain
   @param bool - automatic white balance gain
   @return none
*/
void Camera::SetAwbGain(bool i_data) {
  config->SaveAwbGain(i_data);
  awb_gain = i_data;
  ApplyCameraCfg();
}

/**
   @brief Set automatic white balance mode
   @param uint8_t - automatic white balance mode
   @return none
*/
void Camera::SetAwbMode(uint8_t i_data) {
  config->SaveAwbMode(i_data);
  wb_mode = i_data;
  ApplyCameraCfg();
}

/**
   @brief Set automatic exposure control 2
   @param bool - automatic exposure control 2
   @return none
*/
void Camera::SetAec2(bool i_data) {
  config->SaveAec2(i_data);
  aec2 = i_data;
  ApplyCameraCfg();
}

/**
   @brief Set automatic exposure level
   @param int8_t - automatic exposure level
   @return none
*/
void Camera::SetAeLevel(int8_t i_data) {
  config->SaveAeLevel(i_data);
  ae_level = i_data;
  ApplyCameraCfg();
}

/**
   @brief Set automatic exposition control value
   @param uint16_t - automatic exposure control value
   @return none
*/
void Camera::SetAecValue(uint16_t i_data) {
  config->SaveAecValue(i_data);
  aec_value = i_data;
  ApplyCameraCfg();
}

/**
   @brief Set Gain Ctrl
   @param bool - gain ctrl
   @return none
*/
void Camera::SetGainCtrl(bool i_data) {
  config->SaveGainCtrl(i_data);
  gain_ctrl = i_data;
  ApplyCameraCfg();
}

/**
   @brief Set automatic gain control gain
   @param uint8_t - automatic gain control gain
   @return none
*/
void Camera::SetAgcGain(uint8_t i_data) {
  config->SaveAgcGain(i_data);
  agc_gain = i_data;
  ApplyCameraCfg();
}

/**
   @brief Set bad pixel correction
   @param bool - bad pixel correction
   @return none
*/
void Camera::SetBpc(bool i_data) {
  config->SaveBpc(i_data);
  bpc = i_data;
  ApplyCameraCfg();
}

/**
   @brief Set white pixel correction
   @param bool - white pixel correction
   @return none
*/
void Camera::SetWpc(bool i_data) {
  config->SaveWpc(i_data);
  wpc = i_data;
  ApplyCameraCfg();
}

/**
   @brief Set Raw Gama
   @param bool - raw gama
   @return none
*/
void Camera::SetRawGama(bool i_data) {
  config->SaveRawGama(i_data);
  raw_gama = i_data;
  ApplyCameraCfg();
}

/**
   @brief Set horizontal Mirror
   @param bool - horizontal mirror
   @return none
*/
void Camera::SetHMirror(bool i_data) {
  config->SaveHmirror(i_data);
  hmirror = i_data;
  ApplyCameraCfg();
}

/**
   @brief Set V Flip
   @param bool - vflip
   @return none
*/
void Camera::SetVFlip(bool i_data) {
  config->SaveVflip(i_data);
  vflip = i_data;
  ApplyCameraCfg();
}

/**
   @brief Set Lens correction
   @param bool - lens correction
   @return none
*/
void Camera::SetLensC(bool i_data) {
  config->SaveLensCorrect(i_data);
  lensc = i_data;
  ApplyCameraCfg();
}

/**
   @brief Set Exposure Ctrl
   @param bool - exposure ctrl
   @return none
*/
void Camera::SetExposureCtrl(bool i_data) {
  config->SaveExposureCtrl(i_data);
  exposure_ctrl = i_data;
  ApplyCameraCfg();
}

/**
   @brief Set Camera Flash Enable
   @param bool - flash enable/disable
   @return none
*/
void Camera::SetCameraFlashEnable(bool i_data) {
  config->SaveCameraFlashEnable(i_data);
  CameraFlashEnable = i_data;
}

/**
   @brief Set Camera Flash Time
   @param uint16_t - flash time
   @return none
*/
void Camera::SetCameraFlashTime(uint16_t i_data) {
  config->SaveCameraFlashTime(i_data);
  CameraFlashTime = i_data;
}

void Camera::SetCameraImageRotation(uint8_t i_data) {
  config->SaveCameraImageExifRotation(i_data);
  imageExifRotation = i_data;
}

/**
   @brief Get Photo Quality
   @param none
   @return uint8_t - photo quality
*/
uint8_t Camera::GetPhotoQuality() {
  return PhotoQuality;
}

/**
   @brief Get Frame Size
   @param none
   @return uint8_t - frame size
*/
uint8_t Camera::GetFrameSize() {
  return FrameSize;
}

/**
   @brief Get frame sizes supported by the sensor
   @param none
   @return uint16_t - bit mask, bit = frame size value from the web (0 - 320x240, ..., 8 - 1920x1080)
*/
uint16_t Camera::GetFrameSizeSupported() {
  return FrameSizeSupported;
}

/**
   @brief Get support of all camera settings by the sensor. MEGA_CCM supports only some of them (ApplyCameraCfg())
   @param none
   @return bool - true = all settings supported
*/
bool Camera::GetFullCfgSupported() {
  return !MegaCcmSensor;
}

/**
 * @brief transform framesize_t to uint16_t width
 * 
    FRAMESIZE_QVGA (320 x 240)
    FRAMESIZE_CIF (352 x 288)
    FRAMESIZE_VGA (640 x 480)
    FRAMESIZE_SVGA (800 x 600)
    FRAMESIZE_XGA (1024 x 768)
    FRAMESIZE_SXGA (1280 x 1024)
    FRAMESIZE_UXGA (1600 x 1200)
    FRAMESIZE_HD (1280 x 720)
    FRAMESIZE_FHD (1920 x 1080)
 * 
 * @return uint16_t 
 */
uint16_t Camera::GetFrameSizeWidth() {
  uint16_t ret = 0;

  switch (FrameSize) {
    case 0:
      ret = 320;
      break;
    case 1:
      ret = 352;
      break;
    case 2:
      ret = 640;
      break;
    case 3:
      ret = 800;
      break;
    case 4:
      ret = 1024;
      break;
    case 5:
      ret = 1280;
      break;
    case 6:
      ret = 1600;
      break;
    case 7:
      ret = 1280;
      break;
    case 8:
      ret = 1920;
      break;
    default:
      ret = 320;
      break;
  }

  return ret;
}

/**
 * @brief transform framesize_t to uint16_t height
 * 
    FRAMESIZE_QVGA (320 x 240)
    FRAMESIZE_CIF (352 x 288)
    FRAMESIZE_VGA (640 x 480)
    FRAMESIZE_SVGA (800 x 600)
    FRAMESIZE_XGA (1024 x 768)
    FRAMESIZE_SXGA (1280 x 1024)
    FRAMESIZE_UXGA (1600 x 1200)
    FRAMESIZE_HD (1280 x 720)
    FRAMESIZE_FHD (1920 x 1080)
 * 
 * @return uint16_t 
 */
uint16_t Camera::GetFrameSizeHeight() {
  uint16_t ret = 0;
  switch (FrameSize) {
    case 0:
      ret = 240;
      break;
    case 1:
      ret = 288;
      break;
    case 2:
      ret = 480;
      break;
    case 3:
      ret = 600;
      break;
    case 4:
      ret = 768;
      break;
    case 5:
      ret = 1024;
      break;
    case 6:
      ret = 1200;
      break;
    case 7:
      ret = 720;
      break;
    case 8:
      ret = 1080;
      break;
    default:
      ret = 240;
      break;
  }

  return ret;
}

/**
   @brief Get Brightness
   @param none
   @return int8_t - brightness
*/
int8_t Camera::GetBrightness() {
  return brightness;
}

/**
   @brief Get Contrast
   @param none
   @return int8_t - contrast
*/
int8_t Camera::GetContrast() {
  return contrast;
}

/**
   @brief Get Saturation
   @param none
   @return int8_t - saturation
*/
int8_t Camera::GetSaturation() {
  return saturation;
}

/**
   @brief Get Auto white balance status
   @param none
   @return bool - Auto white balance status
*/
bool Camera::GetAwb() {
  return awb;
}

/**
   @brief Get Auto white balance gain status
   @param none
   @return bool -  Auto white balance gain status
*/
bool Camera::GetAwbGain() {
  return awb_gain;
}

/**
   @brief Get Auto white balance mode
   @param none
   @return uint8_t - Auto white balance mode
*/
uint8_t Camera::GetAwbMode() {
  return wb_mode;
}

/**
   @brief Get automatic exposure control 2 status
   @param none
   @return bool - Automatic exposure control 2 status
*/
bool Camera::GetAec2() {
  return aec2;
}

/**
   @brief Get automatic exposure level
   @param none
   @return int8_t - Automatic exposure level
*/
int8_t Camera::GetAeLevel() {
  return ae_level;
}

/**
   @brief Get automatic exposure control value
   @param none
   @return uint16_t - Automatic exposure control value
*/
uint16_t Camera::GetAecValue() {
  return aec_value;
}

/**
   @brief Get Gain Ctrl status
   @param none
   @return bool - Gain control status
*/
bool Camera::GetGainCtrl() {
  return gain_ctrl;
}

/**
   @brief Get Agc Gaint
   @param none
   @return uint8_t - agc gain
*/
uint8_t Camera::GetAgcGaint() {
  return agc_gain;
}

/**
   @brief Get Bpc
   @param none
   @return bool - bpc status
*/
bool Camera::GetBpc() {
  return bpc;
}

/**
   @brief Get Wpc
   @param none
   @return bool - wpc status
*/
bool Camera::GetWpc() {
  return wpc;
}

/**
   @brief Get Raw Gama value
   @param none
   @return bool - raw gamma value
*/
bool Camera::GetRawGama() {
  return raw_gama;
}

/**
   @brief Get horizontal Mirror status
   @param none
   @return bool - horizontal mirror status
*/
bool Camera::GetHMirror() {
  return hmirror;
}

/**
   @brief Get vertical Flip status
   @param none
   @return bool - vertical flip status
*/
bool Camera::GetVFlip() {
  return vflip;
}

/**
   @brief Get Lens correction status
   @param none
   @return bool - lens correction status
*/
bool Camera::GetLensC() {
  return lensc;
}

/**
   @brief Get exposure control status
   @param none
   @return bool - exposure control status
*/
bool Camera::GetExposureCtrl() {
  return exposure_ctrl;
}

/**
   @brief Get Camera Flash Enable status
   @param none
   @return bool - camera flash enable status
*/
bool Camera::GetCameraFlashEnable() {
  return CameraFlashEnable;
}

/**
 * @brief Get camera flash time
 * @param none
 * @return uint16_t - camera flash time
 */
uint16_t Camera::GetCameraFlashTime() {
  return CameraFlashTime;
}

uint8_t Camera::GetCameraImageRotation() {
  return imageExifRotation;
}

/* EOF */