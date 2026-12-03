/**
   @file sio_packet.cpp

   @brief Socket.IO packets: building and parsing of the Socket.IO v4 text packets (Engine.IO message "4").
          Packet format: 4<type>[<attachments>-][<namespace>,][<ack id>][<json data>]

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   @bug: no know bug
*/

#include "sio_packet.h"

#include <stdio.h>
#include <string.h>

#define SIO_ACK_ID_MAX 99999999  ///< maximum acknowledgment id and code in the received packet

/**
 * @brief Parse the decimal number from the payload
 *
 * @param const char * - payload
 * @param size_t - payload length
 * @param size_t * - position in the payload, moved behind the number
 * @param int32_t * - parsed number
 * @return bool - true = number found
 */
static bool SioParseNumber(const char *payload, size_t length, size_t *pos, int32_t *number) {
  size_t start = *pos;
  int32_t value = 0;

  while ((*pos < length) && (payload[*pos] >= '0') && (payload[*pos] <= '9')) {
    value = (value * 10) + (payload[*pos] - '0');
    if (value > SIO_ACK_ID_MAX) {
      return false;
    }
    (*pos)++;
  }

  if (*pos == start) {
    return false;
  }

  *number = value;
  return true;
}

/**
 * @brief Parse the Socket.IO packet from the Engine.IO text message
 *
 * @param const char * - payload of the websocket text frame, does not have to be null-terminated
 * @param size_t - payload length
 * @param SioPacket * - parsed packet
 * @return bool - true = valid packet
 */
bool SioParseMessage(const char *payload, size_t length, SioPacket *out) {
  if (NULL == out) {
    return false;
  }

  out->Type = SioPacket_Unknown;
  out->AckId = -1;
  out->AckCode = -1;
  out->Attachments = 0;
  out->Event[0] = '\0';

  if ((NULL == payload) || (length < 2) || ('4' != payload[0])) {
    return false;
  }

  char type = payload[1];
  size_t pos = 2;

  /* count of the binary attachments: "<count>-" */
  if ('5' == type) {
    int32_t attachments = 0;
    if ((false == SioParseNumber(payload, length, &pos, &attachments)) || (attachments > 255) || (pos >= length) || ('-' != payload[pos])) {
      return false;
    }
    out->Attachments = (uint8_t)attachments;
    pos++;
  }

  /* namespace: "/name," */
  if ((pos < length) && ('/' == payload[pos])) {
    while ((pos < length) && (',' != payload[pos])) {
      pos++;
    }
    if (pos < length) {
      pos++;
    }
  }

  /* acknowledgment id */
  int32_t ack_id = -1;
  if ((pos < length) && (payload[pos] >= '0') && (payload[pos] <= '9')) {
    if (false == SioParseNumber(payload, length, &pos, &ack_id)) {
      return false;
    }
  }

  switch (type) {
    case '0':
      out->Type = SioPacket_Connect;
      return true;

    case '1':
      out->Type = SioPacket_Disconnect;
      return true;

    case '4':
      out->Type = SioPacket_ConnectError;
      return true;

    case '3': {
      /* acknowledgment: "<id>[<code>,...]" */
      if ((ack_id < 0) || (pos >= length) || ('[' != payload[pos])) {
        return false;
      }
      pos++;
      int32_t code = -1;
      if (false == SioParseNumber(payload, length, &pos, &code)) {
        code = -1;
      }
      out->AckId = ack_id;
      out->AckCode = code;
      out->Type = SioPacket_Ack;
      return true;
    }

    case '2':
    case '5': {
      /* event: "[\"<name>\",...]" */
      if (((pos + 1) >= length) || ('[' != payload[pos]) || ('"' != payload[pos + 1])) {
        return false;
      }
      pos += 2;
      size_t name_len = 0;
      while ((pos < length) && ('"' != payload[pos])) {
        if (name_len >= SIO_EVENT_NAME_MAX_LEN) {
          out->Event[0] = '\0';
          return false;
        }
        out->Event[name_len++] = payload[pos++];
      }
      out->Event[name_len] = '\0';
      if ((pos >= length) || (0 == name_len)) {
        out->Event[0] = '\0';
        return false;
      }
      out->AckId = ack_id;
      out->Type = ('5' == type) ? SioPacket_BinaryEvent : SioPacket_Event;
      return true;
    }

    default:
      return false;
  }
}

/**
 * @brief Build the text header of the binary event with one attachment. The binary frame with data follows the header
 *
 * @param char * - output buffer
 * @param size_t - output buffer size
 * @param const char * - event name
 * @param int32_t - acknowledgment id, -1 = without acknowledgment
 * @return size_t - header length, 0 = error (small buffer)
 */
size_t SioBuildBinaryEventHeader(char *buf, size_t size, const char *event, int32_t ackId) {
  if ((NULL == buf) || (NULL == event) || (0 == size)) {
    return 0;
  }

  int len = 0;
  if (ackId >= 0) {
    len = snprintf(buf, size, "451-%ld[\"%s\",{\"_placeholder\":true,\"num\":0}]", (long)ackId, event);
  } else {
    len = snprintf(buf, size, "451-[\"%s\",{\"_placeholder\":true,\"num\":0}]", event);
  }

  if ((len < 0) || ((size_t)len >= size)) {
    buf[0] = '\0';
    return 0;
  }

  return (size_t)len;
}

/**
 * @brief Build the acknowledgment packet with the code: "43<id>[<code>]"
 *
 * @param char * - output buffer
 * @param size_t - output buffer size
 * @param int32_t - acknowledgment id from the received packet
 * @param int32_t - acknowledgment code
 * @return size_t - packet length, 0 = error (small buffer)
 */
size_t SioBuildAck(char *buf, size_t size, int32_t ackId, int32_t code) {
  if ((NULL == buf) || (0 == size)) {
    return 0;
  }

  int len = snprintf(buf, size, "43%ld[%ld]", (long)ackId, (long)code);
  if ((len < 0) || ((size_t)len >= size)) {
    buf[0] = '\0';
    return 0;
  }

  return (size_t)len;
}

/* EOF */
