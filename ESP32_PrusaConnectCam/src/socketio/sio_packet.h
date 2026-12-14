/**
   @file sio_packet.h

   @brief Socket.IO packets: building and parsing of the Socket.IO v4 text packets (Engine.IO message "4"),
          binary data as the hex text for the log. Pure functions without Arduino, tested on the host.

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   @bug: no know bug
*/

#pragma once

#include <stddef.h>
#include <stdint.h>

#define SIO_EVENT_NAME_MAX_LEN 32  ///< maximum length of the event name in the received packet

/**
 * @brief type of the received Socket.IO packet
 */
enum SioPacketType {
  SioPacket_Unknown = 0,   ///< unknown or invalid packet
  SioPacket_Connect,       ///< "40" connected to the namespace
  SioPacket_Disconnect,    ///< "41" disconnected from the namespace by the server
  SioPacket_Event,         ///< "42" event without binary data
  SioPacket_Ack,           ///< "43" acknowledgment
  SioPacket_ConnectError,  ///< "44" connection to the namespace refused
  SioPacket_BinaryEvent,   ///< "45" event with binary attachments
};

/**
 * @brief parsed Socket.IO packet
 */
struct SioPacket {
  SioPacketType Type;                      ///< packet type
  int64_t AckId;                           ///< acknowledgment id, -1 = packet without acknowledgment id. From the server up to 2^53 - 1 (one counter for all cameras)
  int32_t AckCode;                         ///< first number in the acknowledgment data, -1 = not a number
  uint8_t Attachments;                     ///< count of the binary attachments (binary event)
  char Event[SIO_EVENT_NAME_MAX_LEN + 1];  ///< event name (event, binary event)
};

bool SioParseMessage(const char *, size_t, SioPacket *);
size_t SioBuildBinaryEventHeader(char *, size_t, const char *, int32_t);
size_t SioBuildAck(char *, size_t, int64_t, int32_t);
size_t SioHexText(const uint8_t *, size_t, const char *, char *, size_t);

/* EOF */
