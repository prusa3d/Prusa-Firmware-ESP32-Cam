/**
   @file socketio_comm.h

   @brief Communication with the Prusa Socket.IO server: authentication, status, features, protobuf version and camera name.
          Messages are binary protobuf (nanopb, src/protobuf/prusa_cam.proto), the protocol is the same as in Prusa-Cam

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   @bug: no know bug
*/

#pragma once

#include <Arduino.h>

#include "mcu_cfg.h"
#include "socketio_client.h"
#include "sio_packet.h"
#include "sio_pb.h"
#include "src/protobuf/prusa_cam.pb.h"

#define PROTOBUF_SCHEMA_VERSION           "4.6"                    ///< protobuf schema version, src/protobuf/prusa_cam.proto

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

  void Start(const String &);
  void Stop();
  void SetAuthFailed(const String &);
  uint32_t GetReconnectInterval();
  String GetFeaturesJson();
  String GetAckText(int32_t);

  void SendAuthentication();
  int32_t SendMessage(const char *, const pb_msgdesc_t *, const void *);
  bool SendStatus();
  bool SendFeatures();
  bool SendProtocolInfo();
  void SendAck(const SioPacket *, int32_t);

  void HandleAck(const SioPacket *);
  void HandleEvent(const SioPacket *, const uint8_t *, size_t);
  void HandleTrigger(const SioPacket *, const uint8_t *, size_t);
  void HandleConfiguration(const SioPacket *, const uint8_t *, size_t);
  int32_t SetCameraName(const char *);

public:
  SocketIoComm();
  ~SocketIoComm(){};

  void Init();
  void Loop();
  void ClientEvent(SioClientEventType, const SioPacket *, const uint8_t *, size_t);
};

extern SocketIoComm SystemSocketIo;  ///< Socket.IO communication object

/* EOF */
