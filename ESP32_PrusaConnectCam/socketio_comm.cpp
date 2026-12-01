/**
   @file socketio_comm.cpp

   @brief Communication with the Prusa Socket.IO server: authentication, status, features, protobuf version and camera name

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   @bug: no know bug
*/

#include "socketio_comm.h"

#include <WiFi.h>
#include <esp_random.h>

#include "log.h"
#include "connect.h"
#include "wifi_mngt.h"
#include "Certificate.h"
#include "socketio_features.h"
#include "mdns_name.h"

SocketIoComm SystemSocketIo;

/**
 * @brief Callback of the Socket.IO client
 */
static void SocketIoComm_ClientCallback(SioClientEventType i_type, const SioPacket *i_packet, const uint8_t *i_data, size_t i_length) {
  SystemSocketIo.ClientEvent(i_type, i_packet, i_data, i_length);
}

/**
 * @brief Constructor
 */
SocketIoComm::SocketIoComm() {
  EncodeBuffer = NULL;
  Started = false;
  Authenticated = false;
  AuthFailed = false;
  AuthAckId = -1;
  AuthSendTime = 0;
  LastAuthTime = 0;
  LastCheckTime = 0;
  AuthToken = "";
  RequestId[0] = '\0';
  Status = SOCKETIO_STATUS_WAITING;
  StatusAckCode = SOCKETIO_ACK_OK;
  StatusRetryInterval = 0;
  StatusTime = 0;
}

/**
 * @brief Init: buffer for the encoded messages and the client callback
 *
 * @param none
 * @return none
 */
void SocketIoComm::Init() {
  EncodeBuffer = (uint8_t *)ps_malloc(SOCKETIO_ENCODE_BUFFER_SIZE);
  if (NULL == EncodeBuffer) {
    EncodeBuffer = (uint8_t *)malloc(SOCKETIO_ENCODE_BUFFER_SIZE);
  }
  if (NULL == EncodeBuffer) {
    SystemLog.AddEvent(LogLevel_Error, F("Socket.IO: allocation of the message buffer failed"));
  }

  Client.SetCallback(SocketIoComm_ClientCallback);
  SystemLog.AddEvent(LogLevel_Info, "Socket.IO: server " + String(SOCKETIO_SERVER_HOST) + ":" + String(SOCKETIO_SERVER_PORT) + ", TLS: " + String((true == SOCKETIO_SERVER_TLS) ? "yes" : "no") + ", features: " + GetFeaturesJson());
}

/**
 * @brief Loop of the communication, called periodically from the task SocketIo
 *
 * @param none
 * @return none
 */
void SocketIoComm::Loop() {
  /* WiFi and token are checked once per second, not in every loop */
  if ((millis() - LastCheckTime) >= SOCKETIO_CHECK_INTERVAL) {
    LastCheckTime = millis();
    String token = Connect.GetToken();
    bool ready = (WL_CONNECTED == WiFi.status()) && (token.length() > 0) && (Connect.GetFingerprint().length() > 0);

    if (false == ready) {
      if (true == Started) {
        SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: stop, WiFi is not connected or token/fingerprint is missing"));
        Stop();
      }
    } else if (false == Started) {
      Start(token);
    } else if (token != AuthToken) {
      SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: token changed, reconnecting"));
      Stop();
      Start(token);
    }

    /* timeout of the authentication acknowledgment */
    if ((true == Started) && (AuthAckId >= 0) && ((millis() - AuthSendTime) > SOCKETIO_AUTH_ACK_TIMEOUT)) {
      SetAuthFailed(F("acknowledgment timeout"), SOCKETIO_ACK_TIMEOUT);
    }

    /* periodic authentication */
    if ((true == Started) && (true == Authenticated) && (AuthAckId < 0) && ((millis() - LastAuthTime) >= SOCKETIO_REAUTH_INTERVAL)) {
      SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: periodic authentication"));
      SendAuthentication();
    }
  }

  if (true == Started) {
    Client.Loop();
  }
}

/**
 * @brief Start the connection to the server
 *
 * @param const String & - token for the authentication
 * @return none
 */
void SocketIoComm::Start(const String &i_token) {
  AuthToken = i_token;
  Authenticated = false;
  AuthFailed = false;
  AuthAckId = -1;
  RequestId[0] = '\0';

  SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: connecting to "), String(SOCKETIO_SERVER_HOST) + ":" + String(SOCKETIO_SERVER_PORT));
  /* interval between the failed attempts. The first attempt is immediately, begin resets the time of the last fail */
  Client.setReconnectInterval(GetReconnectInterval());
  Client.Begin(SOCKETIO_SERVER_HOST, SOCKETIO_SERVER_PORT, SOCKETIO_SERVER_URL, SOCKETIO_SERVER_TLS, root_CAs);
  Started = true;
  SetStatus(SOCKETIO_STATUS_CONNECTING, 0);
}

/**
 * @brief Stop the connection to the server
 *
 * @param none
 * @return none
 */
void SocketIoComm::Stop() {
  Started = false;
  Authenticated = false;
  AuthAckId = -1;
  Client.disconnect();
  SetStatus(SOCKETIO_STATUS_WAITING, 0);
}

/**
 * @brief Set the status of the connection for the web page
 *
 * @param SocketIoStatus - status
 * @param uint32_t - interval to the next connection attempt [ms], 0 = without the next attempt
 * @return none
 */
void SocketIoComm::SetStatus(SocketIoStatus i_status, uint32_t i_retry_interval) {
  StatusRetryInterval = i_retry_interval;
  StatusTime = millis();
  Status = i_status;
}

/**
 * @brief Authentication failed: disconnect, next connection after SOCKETIO_AUTH_FAIL_RETRY
 *
 * @param const String & - reason
 * @param int32_t - acknowledgment code for the web page
 * @return none
 */
void SocketIoComm::SetAuthFailed(const String &i_reason, int32_t i_ack_code) {
  SystemLog.AddEvent(LogLevel_Warning, "Socket.IO: authentication failed: " + i_reason + ". Next attempt in " + String(SOCKETIO_AUTH_FAIL_RETRY / 1000) + " s");
  Authenticated = false;
  AuthFailed = true;
  AuthAckId = -1;
  StatusAckCode = i_ack_code;
  SetStatus(SOCKETIO_STATUS_AUTH_FAILED, SOCKETIO_AUTH_FAIL_RETRY);
  Client.RequestDisconnect();
}

/**
 * @brief Random interval for the next connection, the cameras do not connect at the same time after the server restart
 *
 * @param none
 * @return uint32_t - interval [ms]
 */
uint32_t SocketIoComm::GetReconnectInterval() {
  return SOCKETIO_RECONNECT_MIN + (esp_random() % (SOCKETIO_RECONNECT_MAX - SOCKETIO_RECONNECT_MIN + 1));
}

/**
 * @brief JSON array with the names of the supported features
 *
 * @param none
 * @return String - JSON array, for example ["SocketCom","WiFi"]
 */
String SocketIoComm::GetFeaturesJson() {
  String json = "[";
  for (size_t i = 0; i < SOCKETIO_FEATURES_COUNT; i++) {
    if (i > 0) {
      json += ",";
    }
    json += "\"" + String(SocketIoFeaturesList[i]) + "\"";
  }
  json += "]";

  return json;
}

/**
 * @brief Text of the acknowledgment code for the log
 *
 * @param int32_t - code
 * @return String - text
 */
String SocketIoComm::GetAckText(int32_t i_code) {
  switch (i_code) {
    case SOCKETIO_ACK_OK:
      return F("OK");
    case SOCKETIO_ACK_ERROR_NOT_AUTHORIZED:
      return F("not authorized");
    case SOCKETIO_ACK_ERROR_JOIN_SESSION:
      return F("error joining session");
    case SOCKETIO_ACK_ERROR_MISSING_TOKEN:
      return F("missing token");
    case SOCKETIO_ACK_ERROR_DECODE_MESSAGE:
      return F("error decoding message");
    case SOCKETIO_ACK_ERROR_NOT_CAMERA:
      return F("not camera");
    case SOCKETIO_ACK_UNKNOWN:
      return F("unknown error");
    case SOCKETIO_ACK_TIMEOUT:
      return F("timeout");
    default:
      return "code " + String(i_code);
  }
}

/**
 * @brief Send the authentication message: token and fingerprint
 *
 * @param none
 * @return none
 */
void SocketIoComm::SendAuthentication() {
  String fingerprint = Connect.GetFingerprint();

  camera_protocol_CameraAuthentication msg = camera_protocol_CameraAuthentication_init_zero;
  SioPbSetEncodeString(&msg.camera_token, AuthToken.c_str());
  SioPbSetEncodeString(&msg.fingerprint, fingerprint.c_str());

  int32_t ack_id = SendMessage(SOCKETIO_EVENT_AUTHENTICATE, camera_protocol_CameraAuthentication_fields, &msg);
  if (ack_id < 0) {
    SetAuthFailed(F("message not sent"), SOCKETIO_ACK_UNKNOWN);
    return;
  }

  AuthAckId = ack_id;
  AuthSendTime = millis();
  SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: authentication sent. Token: "), SystemLog.MaskSensitiveData(AuthToken));
}

/**
 * @brief Encode the protobuf message and send it as the binary event with the acknowledgment
 *
 * @param const char * - event name
 * @param const pb_msgdesc_t * - message fields
 * @param const void * - message
 * @return int32_t - acknowledgment id, -1 = error
 */
int32_t SocketIoComm::SendMessage(const char *i_event, const pb_msgdesc_t *i_fields, const void *i_msg) {
  if (NULL == EncodeBuffer) {
    SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: no buffer for the message "), String(i_event));
    return -1;
  }

  pb_ostream_t stream = pb_ostream_from_buffer(EncodeBuffer, SOCKETIO_ENCODE_BUFFER_SIZE);
  if (false == pb_encode(&stream, i_fields, i_msg)) {
    SystemLog.AddEvent(LogLevel_Warning, "Socket.IO: encoding of " + String(i_event) + " failed: " + String(PB_GET_ERROR(&stream)));
    return -1;
  }

  int32_t ack_id = Client.SendBinaryEvent(i_event, EncodeBuffer, stream.bytes_written);
  if (ack_id < 0) {
    SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: sending failed: "), String(i_event));
  } else {
    SystemLog.AddEvent(LogLevel_Verbose, "Socket.IO: sent " + String(i_event) + ", id: " + String(ack_id) + ", size: " + String(stream.bytes_written) + " B");
  }

  return ack_id;
}

/**
 * @brief Send the camera status: WiFi, camera name (mDNS) and micro SD card
 *
 * @param none
 * @return bool - true = sent
 */
bool SocketIoComm::SendStatus() {
  String ssid = SystemWifiMngt.GetStaSsid();
  String mac = SystemWifiMngt.GetWifiMac();
  String ip = SystemWifiMngt.GetStaIp();
  String camera_name = SystemWifiMngt.GetMdns();
  bool card_detected = SystemLog.GetCardDetectedStatus();

  camera_protocol_CameraToServer msg = camera_protocol_CameraToServer_init_zero;
  SioPbSetEncodeString(&msg.camera_token, AuthToken.c_str());
  SioPbSetEncodeString(&msg.request_id, RequestId);

  msg.has_network = true;
  msg.network.has_wifi = true;
  SioPbSetEncodeString(&msg.network.wifi.ssid, ssid.c_str());
  SioPbSetEncodeString(&msg.network.wifi.mac, mac.c_str());
  SioPbSetEncodeString(&msg.network.wifi.ipv4, ip.c_str());

  msg.has_system = true;
  SioPbSetEncodeString(&msg.system.camera_name, camera_name.c_str());
  msg.system.has_sd_card = true;
  if (true == card_detected) {
    msg.system.sd_card.detected = camera_protocol_BooleanState_ENABLE;
    msg.system.sd_card.size = SystemLog.GetCardTotalMB();
    msg.system.sd_card.free = SystemLog.GetCardFreeMB();
    msg.system.sd_card.used = SystemLog.GetCardUsedMB();
    SioPbSetEncodeString(&msg.system.sd_card.status, "RW");
  } else {
    msg.system.sd_card.detected = camera_protocol_BooleanState_DISABLE;
    SioPbSetEncodeString(&msg.system.sd_card.status, "UNKNOWN");
  }

  return (SendMessage(SOCKETIO_EVENT_STATUS, camera_protocol_CameraToServer_fields, &msg) >= 0);
}

/**
 * @brief Send the supported features, FW and HW version and protobuf schema version
 *
 * @param none
 * @return bool - true = sent
 */
bool SocketIoComm::SendFeatures() {
  String fingerprint = Connect.GetFingerprint();
  String hw_version = String(BOARD_NAME);
  String features = GetFeaturesJson();

  camera_protocol_CameraFeatures msg = camera_protocol_CameraFeatures_init_zero;
  SioPbSetEncodeString(&msg.camera_token, AuthToken.c_str());
  SioPbSetEncodeString(&msg.fingerprint, fingerprint.c_str());
  SioPbSetEncodeString(&msg.fw_version, SW_VERSION);
  SioPbSetEncodeString(&msg.hw_version, hw_version.c_str());
  SioPbSetEncodeString(&msg.protobuf_schema_version, PROTOBUF_SCHEMA_VERSION);
  SioPbSetEncodeString(&msg.features, features.c_str());

  return (SendMessage(SOCKETIO_EVENT_FEATURES, camera_protocol_CameraFeatures_fields, &msg) >= 0);
}

/**
 * @brief Send the protobuf schema version
 *
 * @param none
 * @return bool - true = sent
 */
bool SocketIoComm::SendProtocolInfo() {
  String fingerprint = Connect.GetFingerprint();

  camera_protocol_ProtocolInfo msg = camera_protocol_ProtocolInfo_init_zero;
  SioPbSetEncodeString(&msg.protobuf_schema_version, PROTOBUF_SCHEMA_VERSION);
  SioPbSetEncodeString(&msg.camera_token, AuthToken.c_str());
  SioPbSetEncodeString(&msg.request_id, RequestId);
  SioPbSetEncodeString(&msg.fingerprint, fingerprint.c_str());

  return (SendMessage(SOCKETIO_EVENT_PROTOBUF_VERSION, camera_protocol_ProtocolInfo_fields, &msg) >= 0);
}

/**
 * @brief Send the acknowledgment to the server, when the received packet has the acknowledgment id
 *
 * @param const SioPacket * - received packet
 * @param int32_t - code
 * @return none
 */
void SocketIoComm::SendAck(const SioPacket *i_packet, int32_t i_code) {
  if (i_packet->AckId < 0) {
    return;
  }

  if (false == Client.SendAck(i_packet->AckId, i_code)) {
    SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: acknowledgment not sent, id: "), String(i_packet->AckId));
  } else {
    SystemLog.AddEvent(LogLevel_Verbose, "Socket.IO: acknowledgment sent, id: " + String(i_packet->AckId) + ", code: " + String(i_code));
  }
}

/**
 * @brief Event from the Socket.IO client
 *
 * @param SioClientEventType - event type
 * @param const SioPacket * - packet
 * @param const uint8_t * - binary data
 * @param size_t - data length
 * @return none
 */
void SocketIoComm::ClientEvent(SioClientEventType i_type, const SioPacket *i_packet, const uint8_t *i_data, size_t i_length) {
  switch (i_type) {
    case SioClientEvent_Connected:
      SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: connected"));
      SetStatus(SOCKETIO_STATUS_AUTHENTICATING, 0);
      SendAuthentication();
      break;

    case SioClientEvent_Disconnected: {
      Authenticated = false;
      AuthAckId = -1;
      /* reason from the library is a null-terminated text */
      String reason = "";
      if ((NULL != i_data) && (i_length > 0)) {
        reason = ", reason: " + String((const char *)i_data);
      }
      if (true == Started) {
        uint32_t interval = (true == AuthFailed) ? SOCKETIO_AUTH_FAIL_RETRY : GetReconnectInterval();
        /* after the failed authentication the web page shows its reason */
        SetStatus((true == AuthFailed) ? SOCKETIO_STATUS_AUTH_FAILED : SOCKETIO_STATUS_DISCONNECTED, interval);
        AuthFailed = false;
        Client.setReconnectInterval(interval);
        SystemLog.AddEvent(LogLevel_Info, "Socket.IO: disconnected" + reason + ". Next connection in " + String(interval / 1000) + " s");
      } else {
        SystemLog.AddEvent(LogLevel_Info, "Socket.IO: disconnected" + reason);
      }
      break;
    }

    case SioClientEvent_ConnectFailed: {
      uint32_t interval = GetReconnectInterval();
      Client.setReconnectInterval(interval);
      SetStatus(SOCKETIO_STATUS_CONNECT_FAILED, interval);
      SystemLog.AddEvent(LogLevel_Warning, "Socket.IO: connection to the server failed. Next attempt in " + String(interval / 1000) + " s");
      break;
    }

    case SioClientEvent_Ack:
      HandleAck(i_packet);
      break;

    case SioClientEvent_Event:
      HandleEvent(i_packet, i_data, i_length);
      break;

    default:
      break;
  }
}

/**
 * @brief Acknowledgment from the server
 *
 * @param const SioPacket * - packet
 * @return none
 */
void SocketIoComm::HandleAck(const SioPacket *i_packet) {
  if ((AuthAckId >= 0) && (i_packet->AckId == AuthAckId)) {
    AuthAckId = -1;
    if (SOCKETIO_ACK_OK == i_packet->AckCode) {
      Authenticated = true;
      LastAuthTime = millis();
      SetStatus(SOCKETIO_STATUS_CONNECTED, 0);
      SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: authenticated"));
    } else {
      SetAuthFailed(GetAckText(i_packet->AckCode), i_packet->AckCode);
    }

  } else if (SOCKETIO_ACK_OK != i_packet->AckCode) {
    SystemLog.AddEvent(LogLevel_Warning, "Socket.IO: acknowledgment id: " + String(i_packet->AckId) + ", " + GetAckText(i_packet->AckCode));

  } else {
    SystemLog.AddEvent(LogLevel_Verbose, "Socket.IO: acknowledgment id: " + String(i_packet->AckId) + ", OK");
  }
}

/**
 * @brief Event from the server
 *
 * @param const SioPacket * - packet
 * @param const uint8_t * - binary data, NULL = event without binary data
 * @param size_t - data length
 * @return none
 */
void SocketIoComm::HandleEvent(const SioPacket *i_packet, const uint8_t *i_data, size_t i_length) {
  SystemLog.AddEvent(LogLevel_Verbose, "Socket.IO: received " + String(i_packet->Event) + ", id: " + String(i_packet->AckId) + ", size: " + String(i_length) + " B");

  if (0 == strcmp(i_packet->Event, SOCKETIO_EVENT_TRIGGER)) {
    HandleTrigger(i_packet, i_data, i_length);
  } else if (0 == strcmp(i_packet->Event, SOCKETIO_EVENT_CONFIGURATION)) {
    HandleConfiguration(i_packet, i_data, i_length);
  } else {
    SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: unsupported event: "), String(i_packet->Event));
    SendAck(i_packet, SOCKETIO_ACK_ERROR_CAMERA_UNSUPPORTED_FEATURE);
  }
}

/**
 * @brief Trigger from the server: get status, features or protocol information
 *
 * @param const SioPacket * - packet
 * @param const uint8_t * - protobuf CameraTrigger
 * @param size_t - data length
 * @return none
 */
void SocketIoComm::HandleTrigger(const SioPacket *i_packet, const uint8_t *i_data, size_t i_length) {
  if (NULL == i_data) {
    SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: trigger without binary data"));
    SendAck(i_packet, SOCKETIO_ACK_ERROR_DECODE_MESSAGE);
    return;
  }

  camera_protocol_CameraTrigger msg = camera_protocol_CameraTrigger_init_zero;
  SioPbStringBuffer request_id = { RequestId, sizeof(RequestId) };
  SioPbSetDecodeString(&msg.request_id, &request_id);

  pb_istream_t stream = pb_istream_from_buffer(i_data, i_length);
  if (false == pb_decode(&stream, camera_protocol_CameraTrigger_fields, &msg)) {
    SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: decoding of trigger failed: "), String(PB_GET_ERROR(&stream)));
    RequestId[0] = '\0';
    SendAck(i_packet, SOCKETIO_ACK_ERROR_DECODE_MESSAGE);
    return;
  }

  bool handled = false;
  bool failed = false;

  if (camera_protocol_BooleanState_ENABLE == msg.get_status) {
    SystemLog.AddEvent(LogLevel_Verbose, F("Socket.IO: trigger get_status"));
    handled = true;
    failed |= !SendStatus();
  }

  if (camera_protocol_BooleanState_ENABLE == msg.get_features) {
    SystemLog.AddEvent(LogLevel_Verbose, F("Socket.IO: trigger get_features"));
    handled = true;
    failed |= !SendFeatures();
  }

  if (camera_protocol_BooleanState_ENABLE == msg.get_protocol_information) {
    SystemLog.AddEvent(LogLevel_Verbose, F("Socket.IO: trigger get_protocol_information"));
    handled = true;
    failed |= !SendProtocolInfo();
  }

  if (false == handled) {
    SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: unsupported trigger"));
    SendAck(i_packet, SOCKETIO_ACK_ERROR_CAMERA_UNSUPPORTED_FEATURE);
  } else if (true == failed) {
    SendAck(i_packet, SOCKETIO_ACK_UNKNOWN);
  } else {
    SendAck(i_packet, SOCKETIO_ACK_OK);
  }

  RequestId[0] = '\0';
}

/**
 * @brief Configuration from the server. Only the camera name (mDNS record) is supported
 *
 * @param const SioPacket * - packet
 * @param const uint8_t * - protobuf ServerToCamera
 * @param size_t - data length
 * @return none
 */
void SocketIoComm::HandleConfiguration(const SioPacket *i_packet, const uint8_t *i_data, size_t i_length) {
  if (NULL == i_data) {
    SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: configuration without binary data"));
    SendAck(i_packet, SOCKETIO_ACK_ERROR_DECODE_MESSAGE);
    return;
  }

  char camera_name[SOCKETIO_CONFIG_STRING_MAX_LEN];
  SioPbStringBuffer camera_name_buffer = { camera_name, sizeof(camera_name) };
  camera_protocol_ServerToCamera msg = camera_protocol_ServerToCamera_init_zero;
  SioPbSetDecodeString(&msg.system.camera_name, &camera_name_buffer);

  pb_istream_t stream = pb_istream_from_buffer(i_data, i_length);
  if (false == pb_decode(&stream, camera_protocol_ServerToCamera_fields, &msg)) {
    SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: decoding of configuration failed: "), String(PB_GET_ERROR(&stream)));
    SendAck(i_packet, SOCKETIO_ACK_ERROR_DECODE_MESSAGE);
    return;
  }

  if ((false == msg.has_system) || ('\0' == camera_name[0])) {
    SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: unsupported configuration"));
    SendAck(i_packet, SOCKETIO_ACK_ERROR_CAMERA_UNSUPPORTED_FEATURE);
    return;
  }

  SendAck(i_packet, SetCameraName(camera_name));
}

/**
 * @brief Set the camera name (mDNS record) from the server. It is saved to EEPROM and used immediately.
 *        Invalid host name is rejected
 *
 * @param const char * - camera name
 * @return int32_t - acknowledgment code
 */
int32_t SocketIoComm::SetCameraName(const char *i_name) {
  if (false == MdnsIsValidName(i_name, EEPROM_ADDR_MDNS_RECORD_LENGTH - 1)) {
    SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: invalid camera name, allowed a-z, A-Z, 0-9, '-': "), String(i_name));
    return SOCKETIO_ACK_ERROR_CAMERA_FAILED_TO_SAVE_CONFIG;
  }

  if (SystemWifiMngt.GetMdns() == i_name) {
    SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: camera name unchanged: "), String(i_name));
    return SOCKETIO_ACK_OK;
  }

  SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: set camera name: "), String(i_name));
  SystemWifiMngt.SetMdns(String(i_name));
  SystemWifiMngt.ApplyMdns();
  Connect.UpdateDeviceInformation();
  return SOCKETIO_ACK_OK;
}

/**
 * @brief Status of the connection for the web page. Called from the web server task
 *
 * @param none
 * @return String - status text
 */
String SocketIoComm::GetStatusText() {
  SocketIoStatus status = Status;
  int32_t ack_code = StatusAckCode;
  uint32_t interval = StatusRetryInterval;
  unsigned long elapsed = millis() - StatusTime;
  String retry = "";

  /* the library does not report the start of the next attempt, after the interval it is connecting */
  if ((SOCKETIO_STATUS_AUTH_FAILED == status) || (SOCKETIO_STATUS_CONNECT_FAILED == status) || (SOCKETIO_STATUS_DISCONNECTED == status)) {
    if (elapsed >= interval) {
      status = SOCKETIO_STATUS_CONNECTING;
    } else {
      retry = ". Next attempt in " + String((interval - elapsed + 999) / 1000) + " s";
    }
  }

  switch (status) {
    case SOCKETIO_STATUS_WAITING:
      return F("Waiting for Wi-Fi and token");
    case SOCKETIO_STATUS_CONNECTING:
      return F("Connecting...");
    case SOCKETIO_STATUS_AUTHENTICATING:
      return F("Authenticating...");
    case SOCKETIO_STATUS_CONNECTED:
      return F("Connected");
    case SOCKETIO_STATUS_AUTH_FAILED:
      return "Authentication failed: " + GetAckText(ack_code) + retry;
    case SOCKETIO_STATUS_CONNECT_FAILED:
      return "Connection failed" + retry;
    case SOCKETIO_STATUS_DISCONNECTED:
      return "Disconnected" + retry;
    default:
      return F("Unknown");
  }
}

/* EOF */
