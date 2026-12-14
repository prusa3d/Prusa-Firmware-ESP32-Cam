/**
   @file socketio_client.h

   @brief Socket.IO v4 client over the library WebSockets (Links2004). Adds functions missing in SocketIOclient on ESP32:
          TLS with the CA certificate, binary events, acknowledgments and the connection to the namespace

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   @bug: no know bug
*/

#pragma once

#include <Arduino.h>
#include <SocketIOclient.h>

#include "../../mcu_cfg.h"
#include "sio_packet.h"

#define SIO_HEADER_MAX_LEN 96  ///< maximum length of the text header of the sent binary event [B]

/**
 * @brief event from the Socket.IO client
 */
enum SioClientEventType {
  SioClientEvent_Connected,      ///< connected to the namespace "/"
  SioClientEvent_Disconnected,   ///< websocket disconnected, data = reason (text) or NULL
  SioClientEvent_ConnectFailed,  ///< connection to the server failed (TCP or TLS)
  SioClientEvent_Ack,            ///< acknowledgment from the server
  SioClientEvent_Event,          ///< event from the server, data = binary attachment or NULL
};

typedef void (*SioClientCallback)(SioClientEventType, const SioPacket *, const uint8_t *, size_t);

class SioClient : public SocketIOclient {
private:
  SioClientCallback Callback;  ///< callback for events
  bool BinaryPending;          ///< the header of the binary event was received, waiting for the binary frame
  SioPacket PendingPacket;     ///< header of the binary event
  int32_t NextAckId;           ///< acknowledgment id for the next sent event
  bool DisconnectRequest;      ///< disconnect after the end of loop(), disconnect from the callback is not safe
  bool DisconnectedEvent;      ///< disconnect event in the current loop()

  void HandleMessage(const char *, size_t);
  void RunCallback(SioClientEventType, const SioPacket *, const uint8_t *, size_t);

protected:
  void runCbEvent(WStype_t, uint8_t *, size_t) override;

public:
  SioClient();
  ~SioClient(){};

  void SetCallback(SioClientCallback);
  void Begin(const char *, uint16_t, const char *, bool, const char *);
  void Loop();
  void RequestDisconnect();
  int32_t SendBinaryEvent(const char *, const uint8_t *, size_t);
  bool SendAck(int64_t, int32_t);
};

/* EOF */
