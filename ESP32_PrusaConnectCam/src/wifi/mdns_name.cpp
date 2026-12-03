/**
   @file mdns_name.cpp

   @brief Check of the mDNS record (camera name). Without Arduino, it is tested on the PC

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   @bug: no know bug
*/

#include "mdns_name.h"

/**
 * @brief Check the mDNS record: host name label by RFC 1123. Only letters a-z, A-Z, digits and '-',
 *        '-' is not allowed at the beginning and at the end
 *
 * @param const char * - name, null-terminated
 * @param size_t - maximum length without NUL
 * @return bool - true = valid name
 */
bool MdnsIsValidName(const char *i_name, size_t i_max_len) {
  if (NULL == i_name) {
    return false;
  }

  size_t len = 0;
  for (; '\0' != i_name[len]; len++) {
    if (len >= i_max_len) {
      return false;
    }

    char c = i_name[len];
    bool letter = ((c >= 'a') && (c <= 'z')) || ((c >= 'A') && (c <= 'Z'));
    bool digit = (c >= '0') && (c <= '9');
    if ((false == letter) && (false == digit) && ('-' != c)) {
      return false;
    }
  }

  if ((0 == len) || ('-' == i_name[0]) || ('-' == i_name[len - 1])) {
    return false;
  }

  return true;
}

/* EOF */
