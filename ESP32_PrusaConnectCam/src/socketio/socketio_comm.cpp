/**
   @file socketio_comm.cpp

   @brief Communication with the Prusa Socket.IO server: authentication, status, features, protobuf version, camera name,
          light, flash, image rotation, snapshot interval, timelapse, log level, photo quality, resolution, snapshot and reboot

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   @bug: no know bug
*/

#include "socketio_comm.h"

#include <WiFi.h>
#include <esp_random.h>
#include <esp_timer.h>

#include "../logging/log.h"
#include "../system/cfg.h"
#include "../system/var.h"
#include "../connect/connect.h"
#include "../web/WebServer.h"
#include "../camera/camera.h"
#include "../wifi/wifi_mngt.h"
#include "../certificate/Certificate.h"
#include "socketio_features.h"
#include "../wifi/mdns_name.h"
#include "sio_control.h"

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
  /* the first attempt immediately. Begin sets the time of the last fail to 0 and the library waits until millis() is greater than
     the reconnect interval, the random interval delayed the first connection after the MCU start by 30-90 s.
     The random interval for the next attempt is set in ClientEvent() after the failed connection or the disconnection */
  Client.setReconnectInterval(0);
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
 * @brief Binary data of the received message as the hex text for the log, max. SOCKETIO_LOG_DATA_MAX_LEN B.
 *        The token is masked. The text buffer is in PSRAM, the stack of the task is small
 *
 * @param const uint8_t * - binary data, NULL = without binary data
 * @param size_t - data length
 * @return String - hex text
 */
String SocketIoComm::GetDataText(const uint8_t *i_data, size_t i_length) {
  if ((NULL == i_data) || (0 == i_length)) {
    return F("none");
  }

  size_t size = (SOCKETIO_LOG_DATA_MAX_LEN * 3) + 5;
  char *text = (char *)heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (NULL == text) {
    return F("no memory");
  }

  SioHexText(i_data, i_length, AuthToken.c_str(), text, size);
  String ret = String(text);
  heap_caps_free(text);
  return ret;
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
    /* the connection was lost during the sending, the disconnection event sets the next connection */
    if (false == Client.isConnected()) {
      return;
    }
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
 * @brief Send the camera status: WiFi, FW and HW version, camera name (mDNS), micro SD card, system time, log level,
 *        snapshot interval, light, flash, image rotation, timelapse, MCU temperature, uptime, WiFi signal, servers,
 *        MJPEG stream (as the RTSP stream), photo quality and resolution
 *
 * @param none
 * @return bool - true = sent
 */
bool SocketIoComm::SendStatus() {
  String ssid = SystemWifiMngt.GetStaSsid();
  String mac = SystemWifiMngt.GetWifiMac();
  String ip = SystemWifiMngt.GetStaIp();
  String camera_name = SystemWifiMngt.GetMdns();
  String hw_version = String(BOARD_NAME);
  String connect_host = Connect.GetPrusaConnectHostname();
  bool card_detected = SystemLog.GetCardDetectedStatus();

  String stream_url = "http://" + ip;
  if (80 != WEB_SERVER_PORT) {
    stream_url += ":" + String(WEB_SERVER_PORT);
  }
  stream_url += SOCKETIO_MJPEG_STREAM_PATH;

  camera_protocol_Resolution resolutions[SIO_FRAME_SIZE_COUNT];
  SioPbResolutionList resolution_list = { resolutions, SioSupportedResolutions(SystemCamera.GetFrameSizeSupported(), resolutions, SIO_FRAME_SIZE_COUNT) };

  /* uptime from esp_timer, millis() overflows after 49.7 days */
  uint64_t uptime = (uint64_t)(esp_timer_get_time() / 1000000LL);
  char uptime_text[SOCKETIO_UPTIME_TEXT_LEN];
  SioUptimeText(uptime, uptime_text, sizeof(uptime_text));
  char time_zone[SOCKETIO_TIMEZONE_TEXT_LEN];
  SioTimezoneText(NTP_GTM_OFFSET_SEC, time_zone, sizeof(time_zone));

  camera_protocol_CameraToServer msg = camera_protocol_CameraToServer_init_zero;
  SioPbSetEncodeString(&msg.camera_token, AuthToken.c_str());
  SioPbSetEncodeString(&msg.request_id, RequestId);

  msg.has_network = true;
  msg.network.has_wifi = true;
  SioPbSetEncodeString(&msg.network.wifi.ssid, ssid.c_str());
  SioPbSetEncodeString(&msg.network.wifi.mac, mac.c_str());
  SioPbSetEncodeString(&msg.network.wifi.ipv4, ip.c_str());
  msg.network.wifi.signal_quality = SystemWifiMngt.Rssi2Percent(WiFi.RSSI());

  msg.has_system = true;
  SioPbSetEncodeString(&msg.system.fw_version, SW_VERSION);
  SioPbSetEncodeString(&msg.system.hw_version, hw_version.c_str());
  SioPbSetEncodeString(&msg.system.camera_name, camera_name.c_str());

  /* only the board with the micro SD card slot */
  if (true == SOCKETIO_FEATURES_GET_MICRO_SD_INFO) {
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
  }

  /* servers as in Prusa-Cam: Prusa Connect, Socket.IO and OTA (GitHub) */
  msg.system.has_connections = true;
  SioPbSetEncodeString(&msg.system.connections.img_srv, connect_host.c_str());
  SioPbSetEncodeString(&msg.system.connections.socket_srv, SOCKETIO_SERVER_HOST);
  SioPbSetEncodeString(&msg.system.connections.ota_srv, OTA_UPDATE_API_SERVER);

  /* the MJPEG stream of the web server is sent as the RTSP stream. It runs always, without the authentication */
  if (true == SOCKETIO_FEATURES_GET_RTSP_STREAM) {
    msg.system.has_rtsp_server = true;
    msg.system.rtsp_server.mode = camera_protocol_RtspServerMode_RTSP_SERVER_ON;
    msg.system.rtsp_server.status = camera_protocol_BooleanState_ENABLE;
    SioPbSetEncodeString(&msg.system.rtsp_server.url, stream_url.c_str());
    msg.system.rtsp_server.auth_enabled = camera_protocol_BooleanState_DISABLE;
  }

  /* the time from NTP with NTP_GTM_OFFSET_SEC (UTC), the timezone is not set from the server */
  msg.system.has_system_time = true;
  SioPbSetEncodeString(&msg.system.system_time.timezone, time_zone);
  msg.system.system_time.timesync = (true == SystemLog.GetNtpTimeSynced()) ? camera_protocol_BooleanState_ENABLE : camera_protocol_BooleanState_DISABLE;

  /* the logs can not be disabled on the ESP32 */
  msg.system.has_logs = true;
  msg.system.logs.enable = camera_protocol_BooleanState_ENABLE;
  msg.system.logs.level = SioLogLevelToPb(SystemLog.GetLogLevel());

  /* sending the photo to Prusa Connect in the interval, disabled from the server (trigger set_snapshot_enable) */
  msg.has_control = true;
  msg.control.snapshot_interval = Connect.GetRefreshInterval();
  msg.control.snapshot_enable = (true == Connect.GetSnapshotUploadEnable()) ? camera_protocol_BooleanState_ENABLE : camera_protocol_BooleanState_DISABLE;

  /* light and flash use the same LED. During the photo with the flash the LED is on, it is not the light */
  if ((true == SOCKETIO_FEATURES_SET_LIGHTS) || (true == SOCKETIO_FEATURES_SET_FLASH)) {
    bool flash_enable = SystemCamera.GetCameraFlashEnable();
    bool light = (false == flash_enable) && (true == SystemCamera.GetFlashStatus());
    msg.control.camera_light = (true == light) ? camera_protocol_BooleanState_ENABLE : camera_protocol_BooleanState_DISABLE;
    msg.control.has_camera_flash = true;
    msg.control.camera_flash.enable = (true == flash_enable) ? camera_protocol_BooleanState_ENABLE : camera_protocol_BooleanState_DISABLE;
    msg.control.camera_flash.interval = SystemCamera.GetCameraFlashTime();
  }

  if (true == SOCKETIO_FEATURES_SET_IMG_ROT_EXIF) {
    msg.has_image = true;
    msg.image.rotation = SioExifToRotation(SystemCamera.GetCameraImageRotation());
  }

  if (true == SOCKETIO_FEATURES_SET_IMG_QUALITY) {
    msg.has_image = true;
    msg.image.quality = SioQualityToPercent(SystemCamera.GetPhotoQuality(), SOCKETIO_PHOTO_QUALITY_BEST, SOCKETIO_PHOTO_QUALITY_WORST);
  }

  /* the photo and the MJPEG stream have the same resolution */
  if (true == SOCKETIO_FEATURES_SET_IMG_RESOLUTION) {
    msg.has_image = true;
    msg.image.has_current_resolution = true;
    msg.image.current_resolution.width = SystemCamera.GetFrameSizeWidth();
    msg.image.current_resolution.height = SystemCamera.GetFrameSizeHeight();
    msg.image.has_supported_resolutions = true;
    SioPbSetEncodeResolutions(&msg.image.supported_resolutions.resolutions, &resolution_list);
  }

  /* SD, HD, FHD (sensor without FHD: the highest resolution), other resolution = VIDEO_QUALITY_INVALID */
  if (true == SOCKETIO_FEATURES_SET_VIDEO_QUALITY) {
    msg.has_video = true;
    msg.video.quality = SioFrameSizeToVideoQuality(SystemCamera.GetFrameSize(), SystemCamera.GetFrameSizeSupported());
  }

  /* the timelapse photo is saved with every photo sent to Prusa Connect, the interval is the same */
  if (true == SOCKETIO_FEATURES_SET_TIMELAPSE) {
    msg.has_timelapse = true;
    msg.timelapse.enable = (true == Connect.GetTimeLapsPhotoSaveStatus()) ? camera_protocol_BooleanState_ENABLE : camera_protocol_BooleanState_DISABLE;
    msg.timelapse.interval = Connect.GetRefreshInterval();
  }

  /* the MCU temperature is read in the task WiFiManagement */
  msg.has_camera_status = true;
  if (true == SOCKETIO_FEATURES_GET_MCU_TEMPERATURE) {
    msg.camera_status.mcu_temperature = McuTemperature.TemperatureCelsius;
  }
  msg.camera_status.uptime_raw = uptime;
  SioPbSetEncodeString(&msg.camera_status.uptime, uptime_text);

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
 * @brief Send the acknowledgment to the server, when the received packet has the acknowledgment id. The refused message
 *        is logged with its data at every log level, for the analysis
 *
 * @param const SioPacket * - received packet
 * @param const uint8_t * - binary data of the received packet, NULL = without binary data
 * @param size_t - data length
 * @param int32_t - code
 * @return none
 */
void SocketIoComm::SendAck(const SioPacket *i_packet, const uint8_t *i_data, size_t i_length, int32_t i_code) {
  if (SOCKETIO_ACK_OK != i_code) {
    SystemLog.AddEvent(LogLevel_Warning, "Socket.IO: refused " + String(i_packet->Event) + ", id: " + String(i_packet->AckId) + ", ack: " + String(i_code) + ", size: " + String(i_length) + " B, data: " + GetDataText(i_data, i_length));
  }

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
      /* the failed authentication of the previous connection does not change the next reconnection interval */
      AuthFailed = false;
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
  /* the data only for the log level verbose, the hex text is in the internal RAM of the log message */
  if (SystemLog.GetLogLevel() >= LogLevel_Verbose) {
    SystemLog.AddEvent(LogLevel_Verbose, "Socket.IO: received " + String(i_packet->Event) + ", id: " + String(i_packet->AckId) + ", size: " + String(i_length) + " B, data: " + GetDataText(i_data, i_length));
  }

  if (0 == strcmp(i_packet->Event, SOCKETIO_EVENT_TRIGGER)) {
    HandleTrigger(i_packet, i_data, i_length);
  } else if (0 == strcmp(i_packet->Event, SOCKETIO_EVENT_CONFIGURATION)) {
    HandleConfiguration(i_packet, i_data, i_length);
  } else {
    SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: unsupported event: "), String(i_packet->Event));
    SendAck(i_packet, i_data, i_length, SOCKETIO_ACK_ERROR_CAMERA_UNSUPPORTED_FEATURE);
  }
}

/**
 * @brief Trigger from the server: timelapse enable/disable, get status, features or protocol information, snapshot,
 *        start of the RTSP stream (the MJPEG stream runs always) and reboot
 *
 * @param const SioPacket * - packet
 * @param const uint8_t * - protobuf CameraTrigger
 * @param size_t - data length
 * @return none
 */
void SocketIoComm::HandleTrigger(const SioPacket *i_packet, const uint8_t *i_data, size_t i_length) {
  if (NULL == i_data) {
    SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: trigger without binary data"));
    SendAck(i_packet, i_data, i_length, SOCKETIO_ACK_ERROR_DECODE_MESSAGE);
    return;
  }

  camera_protocol_CameraTrigger msg = camera_protocol_CameraTrigger_init_zero;
  SioPbStringBuffer request_id = { RequestId, sizeof(RequestId) };
  SioPbSetDecodeString(&msg.request_id, &request_id);

  pb_istream_t stream = pb_istream_from_buffer(i_data, i_length);
  if (false == pb_decode(&stream, camera_protocol_CameraTrigger_fields, &msg)) {
    SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: decoding of trigger failed: "), String(PB_GET_ERROR(&stream)));
    RequestId[0] = '\0';
    SendAck(i_packet, i_data, i_length, SOCKETIO_ACK_ERROR_DECODE_MESSAGE);
    return;
  }

  int32_t ack = SOCKETIO_ACK_OK;
  bool handled = false;
  bool failed = false;

  /* the timelapse first, the status in the same trigger has the new state */
  if (camera_protocol_BooleanState_INVALID != msg.set_timelapse_enable) {
    handled = true;
    ack = SetTimelapse(msg.set_timelapse_enable);
  }

  /* sending the photo to Prusa Connect in the interval, only in RAM, the same as Prusa-Cam. Before the status, the status in the same trigger has the new state */
  if (camera_protocol_BooleanState_INVALID != msg.set_snapshot_enable) {
    handled = true;
    if ((camera_protocol_BooleanState_ENABLE == msg.set_snapshot_enable) || (camera_protocol_BooleanState_DISABLE == msg.set_snapshot_enable)) {
      SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: trigger set_snapshot_enable: "), String(msg.set_snapshot_enable));
      Connect.SetSnapshotUploadEnable(camera_protocol_BooleanState_ENABLE == msg.set_snapshot_enable);
    } else {
      SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: invalid snapshot enable: "), String(msg.set_snapshot_enable));
      if (SOCKETIO_ACK_OK == ack) {
        ack = SOCKETIO_ACK_ERROR_CAMERA_FAILED_TO_SAVE_CONFIG;
      }
    }
  }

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

  /* the photo task sends the photo to Prusa Connect in the next second, the same as the button Send photo on the web page */
  if ((true == SOCKETIO_FEATURES_GET_SNAPSHOT) && (camera_protocol_BooleanState_ENABLE == msg.get_snapshot)) {
    SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: trigger get_snapshot, send the photo to Prusa Connect"));
    handled = true;
    Connect.SetSendingIntervalExpired();
  }

  /* the MJPEG stream of the web server is sent as the RTSP stream. It runs always, it can not be stopped */
  if ((true == SOCKETIO_FEATURES_GET_RTSP_STREAM) && (camera_protocol_BooleanState_INVALID != msg.start_rtsp_server)) {
    handled = true;
    if (camera_protocol_BooleanState_ENABLE == msg.start_rtsp_server) {
      SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: trigger start_rtsp_server, the MJPEG stream runs always"));
    } else {
      SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: the MJPEG stream can not be stopped: "), String(msg.start_rtsp_server));
      if (SOCKETIO_ACK_OK == ack) {
        ack = (camera_protocol_BooleanState_DISABLE == msg.start_rtsp_server) ? SOCKETIO_ACK_ERROR_CAMERA_UNSUPPORTED_FEATURE : SOCKETIO_ACK_ERROR_CAMERA_FAILED_TO_SAVE_CONFIG;
      }
    }
  }

  bool reboot = (true == SOCKETIO_FEATURES_SET_CAMERA_REBOOT) && (camera_protocol_BooleanState_ENABLE == msg.start_device_reboot);
  if (true == reboot) {
    SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: trigger start_device_reboot, reboot MCU!"));
    handled = true;
  }

  if (false == handled) {
    SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: unsupported trigger"));
    SendAck(i_packet, i_data, i_length, SOCKETIO_ACK_ERROR_CAMERA_UNSUPPORTED_FEATURE);
  } else if (SOCKETIO_ACK_OK != ack) {
    SendAck(i_packet, i_data, i_length, ack);
  } else if (true == failed) {
    SendAck(i_packet, i_data, i_length, SOCKETIO_ACK_UNKNOWN);
  } else {
    SendAck(i_packet, i_data, i_length, SOCKETIO_ACK_OK);
  }

  RequestId[0] = '\0';

  /* restart after WEB_APPLY_CFG_DELAY, the acknowledgment is sent before. The same as the reboot from the web page */
  if (true == reboot) {
    Server_RestartDelayed();
  }
}

/**
 * @brief Parts of the configuration from the server, which the camera supports
 *
 * @param const camera_protocol_ServerToCamera * - configuration
 * @param const char * - decoded camera name (only SocketIoComm_HasCameraName)
 * @return bool - true = the part is in the configuration
 */
static bool SocketIoComm_HasCameraName(const camera_protocol_ServerToCamera *i_msg, const char *i_name) {
  return (true == i_msg->has_system) && ('\0' != i_name[0]);
}

static bool SocketIoComm_HasLight(const camera_protocol_ServerToCamera *i_msg) {
  return (true == i_msg->has_control) && (camera_protocol_BooleanState_INVALID != i_msg->control.camera_light);
}

static bool SocketIoComm_HasFlash(const camera_protocol_ServerToCamera *i_msg) {
  return (true == i_msg->has_control) && (true == i_msg->control.has_camera_flash);
}

static bool SocketIoComm_HasRotation(const camera_protocol_ServerToCamera *i_msg) {
  return (true == i_msg->has_image) && (camera_protocol_ImageRotation_IMAGE_ROTATION_INVALID != i_msg->image.rotation);
}

static bool SocketIoComm_HasSnapshotInterval(const camera_protocol_ServerToCamera *i_msg) {
  return (true == i_msg->has_control) && (0 != i_msg->control.snapshot_interval);
}

static bool SocketIoComm_HasTimelapseInterval(const camera_protocol_ServerToCamera *i_msg) {
  return 0 != SioTimelapseInterval(i_msg);
}

static bool SocketIoComm_HasJobName(const camera_protocol_ServerToCamera *i_msg, const char *i_job_name) {
  return (true == i_msg->has_control) && ('\0' != i_job_name[0]);
}

static bool SocketIoComm_HasLogs(const camera_protocol_ServerToCamera *i_msg) {
  return (true == i_msg->has_logs) && ((camera_protocol_BooleanState_INVALID != i_msg->logs.enable) || (camera_protocol_LogLevel_LOG_LEVEL_INVALID != i_msg->logs.level));
}

static bool SocketIoComm_HasPhotoQuality(const camera_protocol_ServerToCamera *i_msg) {
  return (true == i_msg->has_image) && (0 != i_msg->image.quality);
}

static bool SocketIoComm_HasImageResolution(const camera_protocol_ServerToCamera *i_msg) {
  return (true == i_msg->has_image) && ((0 != i_msg->image.width) || (0 != i_msg->image.height));
}

static bool SocketIoComm_HasVideoQuality(const camera_protocol_ServerToCamera *i_msg) {
  return (true == i_msg->has_video) && (camera_protocol_VideoQuality_VIDEO_QUALITY_INVALID != i_msg->video.quality);
}

/**
 * @brief Configuration from the server: camera name (mDNS record), light, flash, image rotation, snapshot interval,
 *        timelapse interval, log level, photo quality and resolution. The configuration is changed only when all values are valid.
 *        The printing job name (sent after the timelapse is enabled) is only logged
 *
 * @param const SioPacket * - packet
 * @param const uint8_t * - protobuf ServerToCamera
 * @param size_t - data length
 * @return none
 */
void SocketIoComm::HandleConfiguration(const SioPacket *i_packet, const uint8_t *i_data, size_t i_length) {
  if (NULL == i_data) {
    SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: configuration without binary data"));
    SendAck(i_packet, i_data, i_length, SOCKETIO_ACK_ERROR_DECODE_MESSAGE);
    return;
  }

  char camera_name[SOCKETIO_CONFIG_STRING_MAX_LEN];
  SioPbStringBuffer camera_name_buffer = { camera_name, sizeof(camera_name) };
  char job_name[SOCKETIO_CONFIG_STRING_MAX_LEN];
  SioPbStringBuffer job_name_buffer = { job_name, sizeof(job_name) };
  camera_protocol_ServerToCamera msg = camera_protocol_ServerToCamera_init_zero;
  SioPbSetDecodeString(&msg.system.camera_name, &camera_name_buffer);
  /* only for the log, the longer name is truncated */
  SioPbSetDecodeStringTrunc(&msg.control.printing_job_name, &job_name_buffer);

  pb_istream_t stream = pb_istream_from_buffer(i_data, i_length);
  if (false == pb_decode(&stream, camera_protocol_ServerToCamera_fields, &msg)) {
    SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: decoding of configuration failed: "), String(PB_GET_ERROR(&stream)));
    SendAck(i_packet, i_data, i_length, SOCKETIO_ACK_ERROR_DECODE_MESSAGE);
    return;
  }

  int32_t ack = CheckConfiguration(&msg, camera_name, job_name);
  if (SOCKETIO_ACK_OK == ack) {
    if (true == SocketIoComm_HasCameraName(&msg, camera_name)) {
      SetCameraName(camera_name);
    }
    if (true == SocketIoComm_HasJobName(&msg, job_name)) {
      SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: printing job name: "), String(job_name));
    }
    if ((true == SocketIoComm_HasLight(&msg)) || (true == SocketIoComm_HasFlash(&msg))) {
      SetLightFlash(&msg.control);
    }
    if (true == SocketIoComm_HasRotation(&msg)) {
      SetImageRotation(msg.image.rotation);
    }
    /* snapshot and timelapse interval are one value on the ESP32, in one message they are the same (CheckConfiguration) */
    if ((true == SocketIoComm_HasSnapshotInterval(&msg)) || (true == SocketIoComm_HasTimelapseInterval(&msg))) {
      SetSnapshotInterval((true == SocketIoComm_HasSnapshotInterval(&msg)) ? msg.control.snapshot_interval : SioTimelapseInterval(&msg));
    }
    if (true == SocketIoComm_HasLogs(&msg)) {
      SetLogLevel(msg.logs.level);
    }
    if (true == SocketIoComm_HasPhotoQuality(&msg)) {
      SetPhotoQuality(msg.image.quality);
    }
    /* video quality and image resolution set the same frame size, in one message they are the same (CheckConfiguration).
       The camera without FHD sets the highest supported resolution, e.g. OV2640: FHD = 1600x1200 */
    if ((true == SocketIoComm_HasImageResolution(&msg)) || (true == SocketIoComm_HasVideoQuality(&msg))) {
      uint8_t frame_size = SIO_FRAME_SIZE_NONE;
      SioCheckResolution(msg.video.quality, msg.image.width, msg.image.height, SystemCamera.GetFrameSizeSupported(), &frame_size);
      SetResolution(frame_size);
    }
  }

  SendAck(i_packet, i_data, i_length, ack);
}

/**
 * @brief Check of the configuration from the server
 *
 * @param const camera_protocol_ServerToCamera * - configuration
 * @param const char * - camera name, empty = not in the configuration
 * @param const char * - printing job name, empty = not in the configuration
 * @return int32_t - acknowledgment code
 */
int32_t SocketIoComm::CheckConfiguration(const camera_protocol_ServerToCamera *i_msg, const char *i_name, const char *i_job_name) {
  bool name = SocketIoComm_HasCameraName(i_msg, i_name);
  bool job_name = SocketIoComm_HasJobName(i_msg, i_job_name);
  bool light = SocketIoComm_HasLight(i_msg);
  bool flash = SocketIoComm_HasFlash(i_msg);
  bool rotation = SocketIoComm_HasRotation(i_msg);
  bool snapshot = SocketIoComm_HasSnapshotInterval(i_msg);
  bool timelapse = SocketIoComm_HasTimelapseInterval(i_msg);
  bool logs = SocketIoComm_HasLogs(i_msg);
  bool quality = SocketIoComm_HasPhotoQuality(i_msg);
  bool image_resolution = SocketIoComm_HasImageResolution(i_msg);
  bool video_quality = SocketIoComm_HasVideoQuality(i_msg);

  if ((false == name) && (false == job_name) && (false == light) && (false == flash) && (false == rotation) && (false == snapshot) && (false == timelapse) &&
      (false == logs) && (false == quality) && (false == image_resolution) && (false == video_quality)) {
    SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: unsupported configuration"));
    return SOCKETIO_ACK_ERROR_CAMERA_UNSUPPORTED_FEATURE;
  }

  /* light and flash only on the board with the flash LED, timelapse only on the board with the micro SD card slot */
  if (((true == light) && (false == SOCKETIO_FEATURES_SET_LIGHTS)) || ((true == flash) && (false == SOCKETIO_FEATURES_SET_FLASH)) ||
      ((true == rotation) && (false == SOCKETIO_FEATURES_SET_IMG_ROT_EXIF)) || ((true == snapshot) && (false == SOCKETIO_FEATURES_SET_IMG_UPLOAD_INTERVAL)) ||
      ((true == timelapse) && (false == SOCKETIO_FEATURES_SET_TIMELAPSE_INTERVAL)) || ((true == logs) && (false == SOCKETIO_FEATURES_SET_LOG_LEVEL)) ||
      ((true == quality) && (false == SOCKETIO_FEATURES_SET_IMG_QUALITY)) || ((true == image_resolution) && (false == SOCKETIO_FEATURES_SET_IMG_RESOLUTION)) ||
      ((true == video_quality) && (false == SOCKETIO_FEATURES_SET_VIDEO_QUALITY))) {
    SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: configuration not supported on this board"));
    return SOCKETIO_ACK_ERROR_CAMERA_UNSUPPORTED_FEATURE;
  }

  if ((true == name) && (false == MdnsIsValidName(i_name, EEPROM_ADDR_MDNS_RECORD_LENGTH - 1))) {
    SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: invalid camera name, allowed a-z, A-Z, 0-9, '-': "), String(i_name));
    return SOCKETIO_ACK_ERROR_CAMERA_FAILED_TO_SAVE_CONFIG;
  }

  if ((true == light) || (true == flash)) {
    SioControlCheck check = SioCheckLightFlash(i_msg->control.camera_light, (true == flash) ? &i_msg->control.camera_flash : NULL, SOCKETIO_FLASH_TIME_MIN, SOCKETIO_FLASH_TIME_MAX);
    if (SIO_CONTROL_CONFLICT == check) {
      SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: light and flash can not be enabled in one message"));
      return SOCKETIO_ACK_ERROR_CAMERA_INVALID_COMMAND;
    } else if (SIO_CONTROL_INVALID_VALUE == check) {
      SystemLog.AddEvent(LogLevel_Warning, "Socket.IO: invalid light or flash, flash duration " + String(SOCKETIO_FLASH_TIME_MIN) + "-" + String(SOCKETIO_FLASH_TIME_MAX) + " ms: " + String(i_msg->control.camera_flash.interval));
      return SOCKETIO_ACK_ERROR_CAMERA_FAILED_TO_SAVE_CONFIG;
    }
  }

  if ((true == rotation) && (0 == SioRotationToExif(i_msg->image.rotation))) {
    SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: invalid image rotation: "), String(i_msg->image.rotation));
    return SOCKETIO_ACK_ERROR_CAMERA_FAILED_TO_SAVE_CONFIG;
  }

  if ((true == snapshot) || (true == timelapse)) {
    /* 0 = not in the configuration */
    SioControlCheck check = SioCheckInterval((true == snapshot) ? i_msg->control.snapshot_interval : 0, SioTimelapseInterval(i_msg), REFRESH_INTERVAL_MIN, REFRESH_INTERVAL_MAX);
    if (SIO_CONTROL_CONFLICT == check) {
      SystemLog.AddEvent(LogLevel_Warning, "Socket.IO: snapshot interval " + String(i_msg->control.snapshot_interval) + " s and timelapse interval " + String(SioTimelapseInterval(i_msg)) + " s must be the same");
      return SOCKETIO_ACK_ERROR_CAMERA_INVALID_COMMAND;
    } else if (SIO_CONTROL_INVALID_VALUE == check) {
      SystemLog.AddEvent(LogLevel_Warning, "Socket.IO: invalid snapshot or timelapse interval, " + String(REFRESH_INTERVAL_MIN) + "-" + String(REFRESH_INTERVAL_MAX) + " s: " + String(i_msg->control.snapshot_interval) + ", " + String(SioTimelapseInterval(i_msg)));
      return SOCKETIO_ACK_ERROR_CAMERA_FAILED_TO_SAVE_CONFIG;
    }
  }

  if (true == logs) {
    SioControlCheck check = SioCheckLogs(i_msg->logs.enable, i_msg->logs.level);
    if (SIO_CONTROL_UNSUPPORTED == check) {
      SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: logs can not be disabled"));
      return SOCKETIO_ACK_ERROR_CAMERA_UNSUPPORTED_FEATURE;
    } else if (SIO_CONTROL_INVALID_VALUE == check) {
      SystemLog.AddEvent(LogLevel_Warning, "Socket.IO: invalid logs enable or log level: " + String(i_msg->logs.enable) + ", " + String(i_msg->logs.level));
      return SOCKETIO_ACK_ERROR_CAMERA_FAILED_TO_SAVE_CONFIG;
    }
  }

  if (true == quality) {
    uint8_t jpeg_quality = 0;
    if (false == SioQualityFromPercent(i_msg->image.quality, SOCKETIO_PHOTO_QUALITY_BEST, SOCKETIO_PHOTO_QUALITY_WORST, &jpeg_quality)) {
      SystemLog.AddEvent(LogLevel_Warning, "Socket.IO: invalid photo quality, 1-100 %: " + String(i_msg->image.quality));
      return SOCKETIO_ACK_ERROR_CAMERA_FAILED_TO_SAVE_CONFIG;
    }
  }

  if ((true == image_resolution) || (true == video_quality)) {
    uint8_t frame_size = SIO_FRAME_SIZE_NONE;
    SioControlCheck check = SioCheckResolution(i_msg->video.quality, i_msg->image.width, i_msg->image.height, SystemCamera.GetFrameSizeSupported(), &frame_size);
    String text = String(i_msg->image.width) + "x" + String(i_msg->image.height) + ", video quality " + String(i_msg->video.quality);
    if (SIO_CONTROL_CONFLICT == check) {
      SystemLog.AddEvent(LogLevel_Warning, "Socket.IO: image resolution and video quality must be the same: " + text);
      return SOCKETIO_ACK_ERROR_CAMERA_INVALID_COMMAND;
    } else if (SIO_CONTROL_INVALID_VALUE == check) {
      SystemLog.AddEvent(LogLevel_Warning, "Socket.IO: invalid resolution or not supported by the sensor: " + text);
      return SOCKETIO_ACK_ERROR_CAMERA_FAILED_TO_SAVE_CONFIG;
    }
  }

  return SOCKETIO_ACK_OK;
}

/**
 * @brief Set the camera name (mDNS record) from the server. It is saved to EEPROM and used immediately
 *
 * @param const char * - camera name, checked by CheckConfiguration
 * @return none
 */
void SocketIoComm::SetCameraName(const char *i_name) {
  if (SystemWifiMngt.GetMdns() == i_name) {
    SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: camera name unchanged: "), String(i_name));
    return;
  }

  SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: set camera name: "), String(i_name));
  SystemWifiMngt.SetMdns(String(i_name));
  SystemWifiMngt.ApplyMdns();
  Connect.UpdateDeviceInformation();
}

/**
 * @brief Set the light and flash from the server, the same as on the web page. The flash first, then the light.
 *        Enabled flash turns off the light, enabled light disables the flash. The flash is saved to EEPROM, the light not
 *
 * @param const camera_protocol_CameraControl * - camera control, checked by CheckConfiguration
 * @return none
 */
void SocketIoComm::SetLightFlash(const camera_protocol_CameraControl *i_control) {
  if (true == i_control->has_camera_flash) {
    uint32_t interval = i_control->camera_flash.interval;
    if ((0 != interval) && (interval != SystemCamera.GetCameraFlashTime())) {
      SystemLog.AddEvent(LogLevel_Info, "Socket.IO: set flash duration: " + String(interval) + " ms");
      SystemCamera.SetCameraFlashTime(interval);
    }

    if (camera_protocol_BooleanState_ENABLE == i_control->camera_flash.enable) {
      SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: flash enabled"));
      if (false == SystemCamera.GetCameraFlashEnable()) {
        SystemCamera.SetCameraFlashEnable(true);
      }
      SystemCamera.SetFlashStatus(false);

    } else if (camera_protocol_BooleanState_DISABLE == i_control->camera_flash.enable) {
      SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: flash disabled"));
      if (true == SystemCamera.GetCameraFlashEnable()) {
        SystemCamera.SetCameraFlashEnable(false);
      }
    }
  }

  if (camera_protocol_BooleanState_ENABLE == i_control->camera_light) {
    SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: light on"));
    if (true == SystemCamera.GetCameraFlashEnable()) {
      SystemCamera.SetCameraFlashEnable(false);
    }
    SystemCamera.SetFlashStatus(true);

  } else if (camera_protocol_BooleanState_DISABLE == i_control->camera_light) {
    SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: light off"));
    SystemCamera.SetFlashStatus(false);
  }
}

/**
 * @brief Set the image rotation (EXIF orientation) from the server, the same as on the web page. It is saved to EEPROM
 *
 * @param camera_protocol_ImageRotation - rotation, checked by CheckConfiguration
 * @return none
 */
void SocketIoComm::SetImageRotation(camera_protocol_ImageRotation i_rotation) {
  uint8_t exif = SioRotationToExif(i_rotation);
  if (exif == SystemCamera.GetCameraImageRotation()) {
    SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: image rotation unchanged: "), String(exif));
    return;
  }

  SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: set image rotation, EXIF orientation: "), String(exif));
  SystemCamera.SetCameraImageRotation(exif);
}

/**
 * @brief Set the interval of sending the photo to Prusa Connect from the server, the same as on the web page. It is saved to EEPROM.
 *        The timelapse photo is saved with every sent photo, it is also the timelapse interval.
 *        The interval enables the sending disabled from the server (set_snapshot_enable), also the unchanged interval, the same as Prusa-Cam
 *
 * @param uint32_t - interval [s], checked by CheckConfiguration
 * @return none
 */
void SocketIoComm::SetSnapshotInterval(uint32_t i_interval) {
  if (i_interval == Connect.GetRefreshInterval()) {
    SystemLog.AddEvent(LogLevel_Info, "Socket.IO: snapshot interval unchanged: " + String(i_interval) + " s");
    Connect.SetSnapshotUploadEnable(true);
    return;
  }

  SystemLog.AddEvent(LogLevel_Info, "Socket.IO: set snapshot interval: " + String(i_interval) + " s");
  Connect.SetRefreshInterval((uint16_t)i_interval);
}

/**
 * @brief Enable or disable the timelapse (saving the photo to the micro SD card) from the server, the same as on the web page.
 *        It is saved to EEPROM. The timelapse can be enabled only with the micro SD card, otherwise it is not changed
 *
 * @param camera_protocol_BooleanState - enable/disable
 * @return int32_t - acknowledgment code
 */
int32_t SocketIoComm::SetTimelapse(camera_protocol_BooleanState i_enable) {
  SioControlCheck check = SioCheckTimelapseEnable(i_enable, SOCKETIO_FEATURES_SET_TIMELAPSE, SystemLog.GetCardDetectedStatus());
  if (SIO_CONTROL_UNSUPPORTED == check) {
    SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: timelapse not supported on this board"));
    return SOCKETIO_ACK_ERROR_CAMERA_UNSUPPORTED_FEATURE;
  } else if (SIO_CONTROL_NO_CARD == check) {
    SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: timelapse can not be enabled, micro SD card not detected"));
    return SOCKETIO_ACK_ERROR_CAMERA_FAILED_TO_SAVE_CONFIG;
  } else if (SIO_CONTROL_OK != check) {
    SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: invalid timelapse enable: "), String(i_enable));
    return SOCKETIO_ACK_ERROR_CAMERA_FAILED_TO_SAVE_CONFIG;
  }

  bool enable = (camera_protocol_BooleanState_ENABLE == i_enable);
  String text = (true == enable) ? "enabled" : "disabled";
  if (enable == Connect.GetTimeLapsPhotoSaveStatus()) {
    SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: timelapse unchanged: "), text);
    return SOCKETIO_ACK_OK;
  }

  SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: timelapse "), text);
  Connect.SetTimeLapsPhotoSaveStatus(enable);
  return SOCKETIO_ACK_OK;
}

/**
 * @brief Set the log level from the server, the same as on the web page. It is saved to EEPROM.
 *        DEBUG and TRACE are Verbose on the ESP32
 *
 * @param camera_protocol_LogLevel - log level, checked by CheckConfiguration. LOG_LEVEL_INVALID = not changed
 * @return none
 */
void SocketIoComm::SetLogLevel(camera_protocol_LogLevel i_level) {
  LogLevel_enum level = LogLevel_Info;
  if (false == SioLogLevelFromPb(i_level, &level)) {
    return;
  }

  if (level == SystemLog.GetLogLevel()) {
    SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: log level unchanged: "), String(level));
    return;
  }

  SystemLog.AddEvent(LogLevel_Info, F("Socket.IO: set log level: "), String(level));
  SystemConfig.SaveLogLevel(level);
  SystemLog.SetLogLevel(level);
}

/**
 * @brief Set the photo quality from the server, the same as on the web page. It is saved to EEPROM, the camera is reinitialized
 *        by the photo task. 1-100 % = JPEG quality SOCKETIO_PHOTO_QUALITY_WORST - SOCKETIO_PHOTO_QUALITY_BEST
 *
 * @param uint32_t - quality [%], checked by CheckConfiguration
 * @return none
 */
void SocketIoComm::SetPhotoQuality(uint32_t i_percent) {
  uint8_t quality = 0;
  if (false == SioQualityFromPercent(i_percent, SOCKETIO_PHOTO_QUALITY_BEST, SOCKETIO_PHOTO_QUALITY_WORST, &quality)) {
    return;
  }

  String text = String(i_percent) + " % (JPEG quality " + String(quality) + ")";
  if (quality == SystemCamera.GetPhotoQuality()) {
    SystemLog.AddEvent(LogLevel_Info, "Socket.IO: photo quality unchanged: " + text);
    return;
  }

  SystemLog.AddEvent(LogLevel_Info, "Socket.IO: set photo quality: " + text);
  SystemCamera.SetPhotoQuality(quality);
}

/**
 * @brief Set the resolution from the server, the same as on the web page. It is saved to EEPROM, the camera is reinitialized
 *        by the photo task. The photo and the MJPEG stream have the same resolution
 *
 * @param uint8_t - frame size value from the web, checked by CheckConfiguration. SIO_FRAME_SIZE_NONE = not changed
 * @return none
 */
void SocketIoComm::SetResolution(uint8_t i_frame_size) {
  uint32_t width = 0;
  uint32_t height = 0;
  if (false == SioFrameSizeToResolution(i_frame_size, &width, &height)) {
    return;
  }

  String text = String(width) + "x" + String(height);
  if (i_frame_size == SystemCamera.GetFrameSize()) {
    SystemLog.AddEvent(LogLevel_Info, "Socket.IO: resolution unchanged: " + text);
    return;
  }

  SystemLog.AddEvent(LogLevel_Info, "Socket.IO: set resolution: " + text);
  SystemCamera.SetFrameSize(i_frame_size);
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
