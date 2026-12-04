/**
   @file sio_pb.h

   @brief nanopb callbacks for the protobuf string fields and the list of resolutions. The string is encoded directly from the existing memory,
          the received string is decoded only into the buffer of the processed field. Pure functions, tested on the host.

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   @bug: no know bug
*/

#pragma once

#include <stddef.h>
#include "../nanopb/pb.h"
#include "../nanopb/pb_encode.h"
#include "../nanopb/pb_decode.h"
#include "../protobuf/prusa_cam.pb.h"

/**
 * @brief buffer for the decoded string
 */
struct SioPbStringBuffer {
  char *Buffer;  ///< buffer for the string with the null terminator
  size_t Size;   ///< buffer size [B]
};

/**
 * @brief list of the resolutions for the repeated field
 */
struct SioPbResolutionList {
  const camera_protocol_Resolution *Items;  ///< resolutions
  size_t Count;                             ///< count of the resolutions
};

bool SioPbEncodeString(pb_ostream_t *, const pb_field_t *, void *const *);
bool SioPbDecodeString(pb_istream_t *, const pb_field_t *, void **);
void SioPbSetEncodeString(pb_callback_t *, const char *);
void SioPbSetDecodeString(pb_callback_t *, SioPbStringBuffer *);
bool SioPbDecodeStringTrunc(pb_istream_t *, const pb_field_t *, void **);
void SioPbSetDecodeStringTrunc(pb_callback_t *, SioPbStringBuffer *);
bool SioPbEncodeResolutions(pb_ostream_t *, const pb_field_t *, void *const *);
void SioPbSetEncodeResolutions(pb_callback_t *, const SioPbResolutionList *);

/* EOF */
