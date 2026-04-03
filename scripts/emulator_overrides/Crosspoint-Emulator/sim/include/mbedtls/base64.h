#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include "base64_compat.h"

#define MBEDTLS_ERR_BASE64_BUFFER_TOO_SMALL -0x002A
#define MBEDTLS_ERR_BASE64_INVALID_CHARACTER -0x002C

inline int mbedtls_base64_decode(unsigned char* dst, size_t dlen, size_t* olen, const unsigned char* src,
                                 size_t slen) {
  std::vector<uint8_t> decoded;
  if (!base64_compat::decodeToVector(src, slen, decoded)) {
    if (olen) *olen = 0;
    return MBEDTLS_ERR_BASE64_INVALID_CHARACTER;
  }

  if (olen) *olen = decoded.size();

  if (dst == nullptr || dlen < decoded.size()) {
    return MBEDTLS_ERR_BASE64_BUFFER_TOO_SMALL;
  }

  if (!decoded.empty()) {
    memcpy(dst, decoded.data(), decoded.size());
  }
  return 0;
}
