/**
   @file sio_pb.cpp

   @brief nanopb callbacks for the protobuf string fields and the list of resolutions

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   @bug: no know bug
*/

#include "sio_pb.h"

#include <string.h>

/**
 * @brief nanopb callback for encoding the string. NULL or empty string is not encoded (the same as the empty value in proto3)
 *
 * @param pb_ostream_t * - output stream
 * @param const pb_field_t * - field
 * @param void * const * - arg: const char * string
 * @return bool - true = OK
 */
bool SioPbEncodeString(pb_ostream_t *stream, const pb_field_t *field, void *const *arg) {
  const char *str = (const char *)(*arg);
  if ((NULL == str) || ('\0' == str[0])) {
    return true;
  }

  if (false == pb_encode_tag_for_field(stream, field)) {
    return false;
  }

  return pb_encode_string(stream, (const pb_byte_t *)str, strlen(str));
}

/**
 * @brief nanopb callback for decoding the string into the buffer. The string longer than the buffer size - 1 is an error
 *
 * @param pb_istream_t * - input stream
 * @param const pb_field_t * - field
 * @param void ** - arg: SioPbStringBuffer *
 * @return bool - true = OK
 */
bool SioPbDecodeString(pb_istream_t *stream, const pb_field_t *field, void **arg) {
  (void)field;
  SioPbStringBuffer *buf = (SioPbStringBuffer *)(*arg);
  if ((NULL == buf) || (NULL == buf->Buffer) || (0 == buf->Size)) {
    PB_RETURN_ERROR(stream, "no string buffer");
  }

  size_t length = stream->bytes_left;
  if (length >= buf->Size) {
    PB_RETURN_ERROR(stream, "string too long");
  }

  if (false == pb_read(stream, (pb_byte_t *)buf->Buffer, length)) {
    return false;
  }

  buf->Buffer[length] = '\0';
  return true;
}

/**
 * @brief Set the encode callback for the string field
 *
 * @param pb_callback_t * - field callback
 * @param const char * - string, must be valid until the message is encoded
 * @return none
 */
void SioPbSetEncodeString(pb_callback_t *cb, const char *str) {
  cb->funcs.encode = SioPbEncodeString;
  cb->arg = (void *)str;
}

/**
 * @brief Set the decode callback for the string field
 *
 * @param pb_callback_t * - field callback
 * @param SioPbStringBuffer * - buffer for the string, must be valid until the message is decoded
 * @return none
 */
void SioPbSetDecodeString(pb_callback_t *cb, SioPbStringBuffer *buf) {
  if ((NULL != buf) && (NULL != buf->Buffer) && (buf->Size > 0)) {
    buf->Buffer[0] = '\0';
  }
  cb->funcs.decode = SioPbDecodeString;
  cb->arg = (void *)buf;
}

/**
 * @brief nanopb callback for decoding the string into the buffer. The string longer than the buffer size - 1 is truncated,
 *        the rest of the string is skipped (e.g. the printing job name only for the log)
 *
 * @param pb_istream_t * - input stream
 * @param const pb_field_t * - field
 * @param void ** - arg: SioPbStringBuffer *
 * @return bool - true = OK
 */
bool SioPbDecodeStringTrunc(pb_istream_t *stream, const pb_field_t *field, void **arg) {
  (void)field;
  SioPbStringBuffer *buf = (SioPbStringBuffer *)(*arg);
  if ((NULL == buf) || (NULL == buf->Buffer) || (0 == buf->Size)) {
    PB_RETURN_ERROR(stream, "no string buffer");
  }

  size_t length = stream->bytes_left;
  size_t copy = (length < buf->Size) ? length : (buf->Size - 1);

  if (false == pb_read(stream, (pb_byte_t *)buf->Buffer, copy)) {
    return false;
  }
  buf->Buffer[copy] = '\0';

  /* NULL = skip the rest of the string */
  return pb_read(stream, NULL, length - copy);
}

/**
 * @brief Set the decode callback for the string field, the longer string is truncated
 *
 * @param pb_callback_t * - field callback
 * @param SioPbStringBuffer * - buffer for the string, must be valid until the message is decoded
 * @return none
 */
void SioPbSetDecodeStringTrunc(pb_callback_t *cb, SioPbStringBuffer *buf) {
  if ((NULL != buf) && (NULL != buf->Buffer) && (buf->Size > 0)) {
    buf->Buffer[0] = '\0';
  }
  cb->funcs.decode = SioPbDecodeStringTrunc;
  cb->arg = (void *)buf;
}

/**
 * @brief nanopb callback for encoding the repeated field with the resolutions. Empty list is not encoded
 *
 * @param pb_ostream_t * - output stream
 * @param const pb_field_t * - field
 * @param void * const * - arg: const SioPbResolutionList *
 * @return bool - true = OK
 */
bool SioPbEncodeResolutions(pb_ostream_t *stream, const pb_field_t *field, void *const *arg) {
  const SioPbResolutionList *list = (const SioPbResolutionList *)(*arg);
  if ((NULL == list) || (NULL == list->Items)) {
    return true;
  }

  for (size_t i = 0; i < list->Count; i++) {
    if (false == pb_encode_tag_for_field(stream, field)) {
      return false;
    }
    if (false == pb_encode_submessage(stream, camera_protocol_Resolution_fields, &list->Items[i])) {
      return false;
    }
  }

  return true;
}

/**
 * @brief Set the encode callback for the repeated field with the resolutions
 *
 * @param pb_callback_t * - field callback
 * @param const SioPbResolutionList * - list, must be valid until the message is encoded
 * @return none
 */
void SioPbSetEncodeResolutions(pb_callback_t *cb, const SioPbResolutionList *list) {
  cb->funcs.encode = SioPbEncodeResolutions;
  cb->arg = (void *)list;
}

/* EOF */
