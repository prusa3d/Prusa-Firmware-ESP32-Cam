/**
   @file sio_pb.h

   @brief nanopb callbacks for the protobuf string fields. The string is encoded directly from the existing memory,
          the received string is decoded only into the buffer of the processed field. Pure functions, tested on the host.

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   @bug: no know bug
*/

#pragma once

#include <stddef.h>
#include "src/nanopb/pb.h"
#include "src/nanopb/pb_encode.h"
#include "src/nanopb/pb_decode.h"

/**
 * @brief buffer for the decoded string
 */
struct SioPbStringBuffer {
  char *Buffer;  ///< buffer for the string with the null terminator
  size_t Size;   ///< buffer size [B]
};

bool SioPbEncodeString(pb_ostream_t *, const pb_field_t *, void *const *);
bool SioPbDecodeString(pb_istream_t *, const pb_field_t *, void **);
void SioPbSetEncodeString(pb_callback_t *, const char *);
void SioPbSetDecodeString(pb_callback_t *, SioPbStringBuffer *);

/* EOF */
