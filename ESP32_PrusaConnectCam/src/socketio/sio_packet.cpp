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

#define SIO_ACK_ID_MAX 9007199254740991LL  ///< maximum number in the received packet: 2^53 - 1, the biggest integer of the JavaScript number on the server. The server has one acknowledgment id counter for all cameras

/**
 * @brief Parse the decimal number from the payload
 *
 * @param const char * - payload
 * @param size_t - payload length
 * @param size_t * - position in the payload, moved behind the number
 * @param int64_t * - parsed number, up to SIO_ACK_ID_MAX
 * @return bool - true = number found
 */
static bool SioParseNumber(const char *payload, size_t length, size_t *pos, int64_t *number) {
  size_t start = *pos;
  int64_t value = 0;

  while ((*pos < length) && (payload[*pos] >= '0') && (payload[*pos] <= '9')) {
    int64_t digit = payload[*pos] - '0';
    /* checked before the multiplication, the value * 10 + digit can not overflow */
    if (value > ((SIO_ACK_ID_MAX - digit) / 10)) {
      return false;
    }
    value = (value * 10) + digit;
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
    int64_t attachments = 0;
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
  int64_t ack_id = -1;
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
      int64_t code = -1;
      if ((false == SioParseNumber(payload, length, &pos, &code)) || (code > INT32_MAX)) {
        code = -1;
      }
      out->AckId = ack_id;
      out->AckCode = (int32_t)code;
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
 * @param int64_t - acknowledgment id from the received packet
 * @param int32_t - acknowledgment code
 * @return size_t - packet length, 0 = error (small buffer)
 */
size_t SioBuildAck(char *buf, size_t size, int64_t ackId, int32_t code) {
  if ((NULL == buf) || (0 == size)) {
    return 0;
  }

  int len = snprintf(buf, size, "43%lld[%ld]", (long long)ackId, (long)code);
  if ((len < 0) || ((size_t)len >= size)) {
    buf[0] = '\0';
    return 0;
  }

  return (size_t)len;
}

/**
 * @brief Binary data of the message as the hex text for the log: "0a 16 ff". Every occurrence of the secret text (token)
 *        is masked as "**". When the text buffer is small, the text has as many bytes as fit and " ..."
 *
 * @param const uint8_t * - binary data
 * @param size_t - data length
 * @param const char * - secret text to mask, NULL or "" = nothing to mask
 * @param char * - output text
 * @param size_t - output text buffer size, 3 B for each byte
 * @return size_t - count of the bytes in the text
 */
size_t SioHexText(const uint8_t *data, size_t length, const char *mask, char *text, size_t size) {
  if ((NULL == text) || (0 == size)) {
    return 0;
  }

  text[0] = '\0';
  if ((NULL == data) || (0 == length)) {
    return 0;
  }

  /* all bytes "xx" with the space between them and NUL, or as many bytes as fit before " ..." */
  size_t count = length;
  bool truncated = false;
  if ((length * 3) > size) {
    count = (size >= 5) ? ((size - 4) / 3) : 0;
    truncated = true;
  }

  size_t mask_len = (NULL == mask) ? 0 : strlen(mask);
  size_t masked = 0;
  size_t pos = 0;
  for (size_t i = 0; i < count; i++) {
    if ((0 == masked) && (mask_len > 0) && ((i + mask_len) <= length) && (0 == memcmp(&data[i], mask, mask_len))) {
      masked = mask_len;
    }

    if (i > 0) {
      text[pos++] = ' ';
    }

    if (masked > 0) {
      text[pos++] = '*';
      text[pos++] = '*';
      masked--;
    } else {
      static const char hex[] = "0123456789abcdef";
      text[pos++] = hex[data[i] >> 4];
      text[pos++] = hex[data[i] & 0x0f];
    }
  }

  if (true == truncated) {
    const char *dots = (count > 0) ? " ..." : "...";
    size_t dots_len = strlen(dots);
    if ((pos + dots_len) < size) {
      memcpy(&text[pos], dots, dots_len);
      pos += dots_len;
    }
  }

  text[pos] = '\0';
  return count;
}

/* EOF */
