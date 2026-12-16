/**
   @file stream.h

   @brief stream library

   Inspiration is from git repository https://gist.github.com/me-no-dev/d34fba51a8f059ac559bf62002e61aa3

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   @bug: no know bug
*/

#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>

#include "WebServer.h"
#include "../../mcu_cfg.h"
#include "../system/var.h"
#include "../logging/log.h"
#include "../camera/camera.h"

class Camera;

class AsyncBufferResponse : public AsyncAbstractResponse {
private:
  uint8_t *_buf;    ///< pointer to frame buffer
  size_t _len;      ///< length of frame buffer
  size_t _index;    ///< index of frame 

public:
  AsyncBufferResponse(uint8_t *, size_t, const char *);
  ~AsyncBufferResponse();
  bool _sourceValid() const;
  virtual size_t _fillBuffer(uint8_t *, size_t) override;
  size_t _content(uint8_t *, size_t, size_t);
};

class AsyncFrameResponse : public AsyncAbstractResponse {
private:
  camera_fb_t *fb;    ///< pointer to frame buffer
  size_t _index;      ///< index of frame 

public:
  AsyncFrameResponse(camera_fb_t *, const char *);
  ~AsyncFrameResponse();
  bool _sourceValid() const;
  virtual size_t _fillBuffer(uint8_t *, size_t) override;
  size_t _content(uint8_t *, size_t, size_t);
};

class AsyncJpegStreamResponse : public AsyncAbstractResponse {
private:
  uint8_t *_jpeg;             ///< copy of the camera frame in PSRAM
  size_t _jpegSize;           ///< size of the allocated memory
  size_t _jpegLen;            ///< length of the frame, 0 = no frame
  size_t _jpegIndex;          ///< sent data of the frame
  bool _started;              ///< stream of the camera is started
  size_t _index;              ///< index of frame
  uint64_t lastAsyncRequest;  ///< last async request
  Camera *camera;             ///< pointer to camera
  Logs *log;                  ///< pointer to logs

public:
  AsyncJpegStreamResponse(Camera *, Logs *);
  ~AsyncJpegStreamResponse();
  bool _sourceValid() const;
  virtual size_t _fillBuffer(uint8_t *, size_t ) override;
  size_t _content(uint8_t *, size_t , size_t );
};

/* EOF */