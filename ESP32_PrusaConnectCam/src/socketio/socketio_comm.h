/**
   @file socketio_comm.h

   @brief Communication with the Prusa Socket.IO server: authentication, status, features, protobuf version, camera name,
          light, flash, image rotation, snapshot interval, timelapse, log level, photo quality, resolution, snapshot and reboot.
          Messages are binary protobuf (nanopb, src/protobuf/prusa_cam.proto), the protocol is the same as in Prusa-Cam

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   @bug: no know bug
*/

#pragma once

#include <Arduino.h>

#include "../../mcu_cfg.h"
#include "socketio_client.h"
#include "sio_packet.h"
#include "sio_pb.h"
#include "../protobuf/prusa_cam.pb.h"

#define PROTOBUF_SCHEMA_VERSION           "4.6"                    ///< protobuf schema version, src/protobuf/prusa_cam.proto
#define SOCKETIO_UPTIME_TEXT_LEN          32                       ///< buffer for the uptime text in the status, "D days, HH:MM:SS" incl. NUL [B]
#define SOCKETIO_TIMEZONE_TEXT_LEN        16                       ///< buffer for the timezone text in the status, "UTC+5:30" incl. NUL [B]
#define SOCKETIO_MJPEG_STREAM_PATH        "/stream.mjpg"           ///< MJPEG stream of the web server (WebServer.cpp), sent as the RTSP stream URL

/* socket.io events, the same as in Prusa-Cam */
#define SOCKETIO_EVENT_AUTHENTICATE       "camera_authentication"  ///< socket.io event for camera authentication
#define SOCKETIO_EVENT_CONFIGURATION      "configuration"          ///< socket.io event for configuration
#define SOCKETIO_EVENT_STATUS             "status"                 ///< socket.io event for status
#define SOCKETIO_EVENT_FEATURES           "features"               ///< socket.io event for features
#define SOCKETIO_EVENT_TRIGGER            "trigger"                ///< socket.io event for trigger
#define SOCKETIO_EVENT_PROTOBUF_VERSION   "protobuf_version"       ///< socket.io event for protobuf version

/**
 * @brief acknowledgment codes, the same as in Prusa-Cam
 */
enum SocketIoAck {
  SOCKETIO_ACK_OK = 0,                               ///< successful
  SOCKETIO_ACK_ERROR_NOT_AUTHORIZED = 1,             ///< not authorized
  SOCKETIO_ACK_ERROR_JOIN_SESSION = 2,               ///< error joining session
  SOCKETIO_ACK_ERROR_MISSING_TOKEN = 3,              ///< missing token
  SOCKETIO_ACK_ERROR_DECODE_MESSAGE = 4,             ///< error decoding message
  SOCKETIO_ACK_ERROR_NOT_CAMERA = 5,                 ///< not camera
  SOCKETIO_ACK_ERROR_CAMERA_FAILED_TO_SAVE_CONFIG = 100,  ///< camera failed to save configuration
  SOCKETIO_ACK_ERROR_CAMERA_INVALID_COMMAND = 101,   ///< camera invalid command
  SOCKETIO_ACK_ERROR_CAMERA_UNSUPPORTED_FEATURE = 102,  ///< camera unsupported feature
  SOCKETIO_ACK_ERROR_CAMERA_BUSY = 103,              ///< camera busy
  SOCKETIO_ACK_ERROR_CAMERA_TIMEOUT = 104,           ///< camera timeout
  SOCKETIO_ACK_UNKNOWN = 1000,                       ///< unknown error
  SOCKETIO_ACK_TIMEOUT = 1001,                       ///< timeout
};

/**
 * @brief status of the connection for the web page
 */
enum SocketIoStatus {
  SOCKETIO_STATUS_WAITING = 0,                       ///< waiting for WiFi, token and fingerprint
  SOCKETIO_STATUS_CONNECTING = 1,                    ///< connecting to the server
  SOCKETIO_STATUS_AUTHENTICATING = 2,                ///< connected, waiting for the acknowledgment of the authentication
  SOCKETIO_STATUS_CONNECTED = 3,                     ///< connected and authenticated
  SOCKETIO_STATUS_AUTH_FAILED = 4,                   ///< authentication failed, waiting for the next attempt
  SOCKETIO_STATUS_CONNECT_FAILED = 5,                ///< connection to the server failed (TCP or TLS), waiting for the next attempt
  SOCKETIO_STATUS_DISCONNECTED = 6,                  ///< disconnected, waiting for the next attempt
};

class SocketIoComm {
private:
  SioClient Client;                              ///< Socket.IO client
  uint8_t *EncodeBuffer;                         ///< buffer for the encoded message, PSRAM
  bool Started;                                  ///< connection to the server is started
  bool Authenticated;                            ///< camera is authenticated
  bool AuthFailed;                               ///< authentication failed, next connection after SOCKETIO_AUTH_FAIL_RETRY
  int32_t AuthAckId;                             ///< acknowledgment id of the sent authentication, -1 = not waiting
  unsigned long AuthSendTime;                    ///< time of the sent authentication [ms]
  unsigned long LastAuthTime;                    ///< time of the successful authentication [ms]
  unsigned long LastCheckTime;                   ///< time of the last check of WiFi and token [ms]
  String AuthToken;                              ///< token used for the connection
  char RequestId[SOCKETIO_REQUEST_ID_MAX_LEN];   ///< request ID from the trigger, sent back in the response

  /* status for the web page. Written only by the task SocketIo, read by the web server, therefore only 32-bit values */
  volatile SocketIoStatus Status;                ///< status of the connection
  volatile int32_t StatusAckCode;                ///< acknowledgment code of the failed authentication
  volatile uint32_t StatusRetryInterval;         ///< interval to the next connection attempt [ms]
  volatile unsigned long StatusTime;             ///< time of the last status change [ms]

  void Start(const String &);
  void Stop();
  void SetStatus(SocketIoStatus, uint32_t);
  void SetAuthFailed(const String &, int32_t);
  uint32_t GetReconnectInterval();
  String GetFeaturesJson();
  String GetAckText(int32_t);
  String GetDataText(const uint8_t *, size_t);

  void SendAuthentication();
  int32_t SendMessage(const char *, const pb_msgdesc_t *, const void *);
  bool SendStatus();
  bool SendFeatures();
  bool SendProtocolInfo();
  void SendAck(const SioPacket *, const uint8_t *, size_t, int32_t);

  void HandleAck(const SioPacket *);
  void HandleEvent(const SioPacket *, const uint8_t *, size_t);
  void HandleTrigger(const SioPacket *, const uint8_t *, size_t);
  void HandleConfiguration(const SioPacket *, const uint8_t *, size_t);
  int32_t CheckConfiguration(const camera_protocol_ServerToCamera *, const char *, const char *);
  void SetCameraName(const char *);
  void SetLightFlash(const camera_protocol_CameraControl *);
  void SetImageRotation(camera_protocol_ImageRotation);
  void SetSnapshotInterval(uint32_t);
  int32_t SetTimelapse(camera_protocol_BooleanState);
  void SetLogLevel(camera_protocol_LogLevel);
  void SetPhotoQuality(uint32_t);
  void SetResolution(uint8_t);

public:
  SocketIoComm();
  ~SocketIoComm(){};

  void Init();
  void Loop();
  void ClientEvent(SioClientEventType, const SioPacket *, const uint8_t *, size_t);
  String GetStatusText();
};

extern SocketIoComm SystemSocketIo;  ///< Socket.IO communication object

/* EOF */
