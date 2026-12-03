/**
   @file mdns_name.h

   @brief Check of the mDNS record (camera name). Without Arduino, it is tested on the PC

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   @bug: no know bug
*/

#pragma once

#include <stddef.h>

bool MdnsIsValidName(const char *, size_t);

/* EOF */
