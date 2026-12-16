/**
   @file socketio_client.cpp

   @brief Socket.IO v4 client over the library WebSockets (Links2004)

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   @bug: no know bug
*/

#include "socketio_client.h"
#include "../logging/log.h"

#define SIO_ACK_ID_WRAP     1000000  ///< acknowledgment id of the sent events starts from 0 again
#define SIO_LOG_PAYLOAD_MAX 64       ///< maximum printed length of the unknown packet [B]

/**
 * @brief Constructor
 */
SioClient::SioClient() {
  Callback = NULL;
  BinaryPending = false;
  NextAckId = 0;
  DisconnectRequest = false;
  DisconnectedEvent = false;
  memset(&PendingPacket, 0, sizeof(PendingPacket));
}

/**
 * @brief Set the callback for the client events
 *
 * @param SioClientCallback - callback
 * @return none
 */
void SioClient::SetCallback(SioClientCallback i_callback) {
  Callback = i_callback;
}

/**
 * @brief Start the connection to the server. The connection is created in Loop()
 *
 * @param const char * - server host
 * @param uint16_t - server port
 * @param const char * - URL, for Socket.IO v4 "/socket.io/?EIO=4"
 * @param bool - true = TLS (wss)
 * @param const char * - CA certificates (PEM) for the TLS
 * @return none
 */
void SioClient::Begin(const char *i_host, uint16_t i_port, const char *i_url, bool i_tls, const char *i_ca) {
  BinaryPending = false;
  DisconnectRequest = false;

  if (true == i_tls) {
    /* SocketIOclient::beginSSLWithCA() is implemented only for ESP8266 (BearSSL) */
    WebSocketsClient::beginSocketIOSSLWithCA(i_host, i_port, i_url, i_ca);
  } else {
    WebSocketsClient::beginSocketIO(i_host, i_port, i_url);
  }
  WebSocketsClient::enableHeartbeat(SOCKETIO_WS_PING_INTERVAL, SOCKETIO_WS_PONG_TIMEOUT, SOCKETIO_WS_DISCONNECT_COUNT);
  /* EIO=4 in the URL: the client does not send Engine.IO ping, the server sends ping */
  initClient();
}

/**
 * @brief Client loop: connection, receiving of data, heartbeat. Call it periodically from one task
 *
 * @param none
 * @return none
 */
void SioClient::Loop() {
  unsigned long last_fail = _lastConnectionFail;
  DisconnectedEvent = false;

  loop();

  /* the library does not report the failed connection, _lastConnectionFail is changed */
  if ((last_fail != _lastConnectionFail) && (0 != _lastConnectionFail) && (false == DisconnectedEvent) && (false == isConnected())) {
    RunCallback(SioClientEvent_ConnectFailed, NULL, NULL, 0);
  }

  if (true == DisconnectRequest) {
    DisconnectRequest = false;
    disconnect();
  }
}

/**
 * @brief Disconnect after the end of Loop(). For calling from the callback
 *
 * @param none
 * @return none
 */
void SioClient::RequestDisconnect() {
  DisconnectRequest = true;
}

/**
 * @brief Send the binary event with one attachment and with the acknowledgment
 *
 * @param const char * - event name
 * @param const uint8_t * - data
 * @param size_t - data length
 * @return int32_t - acknowledgment id, -1 = error
 */
int32_t SioClient::SendBinaryEvent(const char *i_event, const uint8_t *i_data, size_t i_length) {
  if (false == isConnected()) {
    return -1;
  }

  char header[SIO_HEADER_MAX_LEN];
  int32_t ack_id = NextAckId;
  size_t header_len = SioBuildBinaryEventHeader(header, sizeof(header), i_event, ack_id);
  if (0 == header_len) {
    return -1;
  }

  if ((false == WebSocketsClient::sendTXT(header, header_len)) || (false == WebSocketsClient::sendBIN(i_data, i_length))) {
    return -1;
  }

  NextAckId = (NextAckId + 1) % SIO_ACK_ID_WRAP;
  return ack_id;
}

/**
 * @brief Send the acknowledgment with the code to the server
 *
 * @param int64_t - acknowledgment id from the received packet
 * @param int32_t - code
 * @return bool - true = sent
 */
bool SioClient::SendAck(int64_t i_ack_id, int32_t i_code) {
  if (false == isConnected()) {
    return false;
  }

  /* the longest ack "43" + id 2^53 - 1 (16 digits) + "[" + code -2147483648 + "]" = 31 B + NUL */
  char ack[32];
  size_t len = SioBuildAck(ack, sizeof(ack), i_ack_id, i_code);
  if (0 == len) {
    return false;
  }

  return WebSocketsClient::sendTXT(ack, len);
}

/**
 * @brief Callback of the websocket client. Replaces the processing in SocketIOclient
 *
 * @param WStype_t - type of the websocket event
 * @param uint8_t * - payload
 * @param size_t - payload length
 * @return none
 */
void SioClient::runCbEvent(WStype_t type, uint8_t *payload, size_t length) {
  switch (type) {
    case WStype_CONNECTED:
      /* the library opens the Engine.IO session over long-polling and then upgrades it to the websocket.
         The server closes the websocket, if the first packet is not "2probe" or "5". Then connect to the namespace "/" */
      BinaryPending = false;
      WebSocketsClient::sendTXT("2probe");
      WebSocketsClient::sendTXT("5");
      WebSocketsClient::sendTXT("40");
      break;

    case WStype_DISCONNECTED:
      /* payload = reason of the disconnection from the library (text), or NULL */
      BinaryPending = false;
      DisconnectedEvent = true;
      RunCallback(SioClientEvent_Disconnected, NULL, payload, length);
      break;

    case WStype_TEXT:
      if ((length > 0) && (eIOtype_MESSAGE == payload[0])) {
        HandleMessage((const char *)payload, length);
      } else {
        /* Engine.IO ping -> pong, other Engine.IO packets are ignored by the library */
        handleCbEvent(type, payload, length);
      }
      break;

    case WStype_BIN:
      if (true == BinaryPending) {
        BinaryPending = false;
        RunCallback(SioClientEvent_Event, &PendingPacket, payload, length);
      } else {
        SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: binary data without event header, size: "), String(length));
      }
      break;

    case WStype_FRAGMENT_BIN_START:
    case WStype_FRAGMENT_TEXT_START:
      BinaryPending = false;
      SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: fragmented frames are not supported"));
      break;

    default:
      break;
  }
}

/**
 * @brief Process the Socket.IO packet (Engine.IO message "4...")
 *
 * @param const char * - payload
 * @param size_t - payload length
 * @return none
 */
void SioClient::HandleMessage(const char *payload, size_t length) {
  SioPacket packet;
  if (false == SioParseMessage(payload, length, &packet)) {
    char msg[SIO_LOG_PAYLOAD_MAX + 1];
    size_t len = (length < SIO_LOG_PAYLOAD_MAX) ? length : SIO_LOG_PAYLOAD_MAX;
    memcpy(msg, payload, len);
    msg[len] = '\0';
    SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: unknown packet: "), String(msg));
    return;
  }

  /* any packet after the binary event header cancels the waiting for the binary frame */
  BinaryPending = false;

  switch (packet.Type) {
    case SioPacket_Connect:
      RunCallback(SioClientEvent_Connected, &packet, NULL, 0);
      break;

    case SioPacket_ConnectError:
      SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: connection to the namespace refused"));
      RequestDisconnect();
      break;

    case SioPacket_Disconnect:
      SystemLog.AddEvent(LogLevel_Warning, F("Socket.IO: disconnected from the namespace by the server"));
      RequestDisconnect();
      break;

    case SioPacket_Ack:
      RunCallback(SioClientEvent_Ack, &packet, NULL, 0);
      break;

    case SioPacket_Event:
      RunCallback(SioClientEvent_Event, &packet, NULL, 0);
      break;

    case SioPacket_BinaryEvent:
      if (1 == packet.Attachments) {
        PendingPacket = packet;
        BinaryPending = true;
      } else {
        SystemLog.AddEvent(LogLevel_Warning, "Socket.IO: unsupported count of binary attachments: " + String(packet.Attachments) + ", event: " + String(packet.Event));
        RunCallback(SioClientEvent_Event, &packet, NULL, 0);
      }
      break;

    default:
      break;
  }
}

/**
 * @brief Call the callback, if it is set
 *
 * @param SioClientEventType - event type
 * @param const SioPacket * - packet
 * @param const uint8_t * - binary data
 * @param size_t - data length
 * @return none
 */
void SioClient::RunCallback(SioClientEventType i_type, const SioPacket *i_packet, const uint8_t *i_data, size_t i_length) {
  if (NULL != Callback) {
    Callback(i_type, i_packet, i_data, i_length);
  }
}

/* EOF */
