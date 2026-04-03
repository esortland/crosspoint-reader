#pragma once

#include "WString.h"
#include "base64_compat.h"

namespace base64 {

inline String encode(const char* input) {
  if (input == nullptr) return String();
  const auto encoded =
      base64_compat::encodeToStdString(reinterpret_cast<const uint8_t*>(input), strlen(input));
  return String(encoded.c_str());
}

inline String encode(const uint8_t* input, size_t len) {
  if (input == nullptr) return String();
  const auto encoded = base64_compat::encodeToStdString(input, len);
  return String(encoded.c_str());
}

}  // namespace base64
