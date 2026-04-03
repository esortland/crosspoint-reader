#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace base64_compat {

static constexpr char kAlphabet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

inline int decodeChar(unsigned char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  if (c == '=') return -2;
  return -1;
}

inline std::string encodeToStdString(const uint8_t* data, size_t len) {
  std::string out;
  out.reserve(((len + 2) / 3) * 4);

  for (size_t i = 0; i < len; i += 3) {
    const uint32_t b0 = data[i];
    const uint32_t b1 = (i + 1 < len) ? data[i + 1] : 0;
    const uint32_t b2 = (i + 2 < len) ? data[i + 2] : 0;
    const uint32_t triple = (b0 << 16) | (b1 << 8) | b2;

    out.push_back(kAlphabet[(triple >> 18) & 0x3F]);
    out.push_back(kAlphabet[(triple >> 12) & 0x3F]);
    out.push_back(i + 1 < len ? kAlphabet[(triple >> 6) & 0x3F] : '=');
    out.push_back(i + 2 < len ? kAlphabet[triple & 0x3F] : '=');
  }

  return out;
}

inline bool decodeToVector(const unsigned char* src, size_t slen, std::vector<uint8_t>& out) {
  out.clear();
  if (src == nullptr) return false;
  if (slen == 0) return true;
  if ((slen % 4) != 0) return false;

  size_t padding = 0;
  if (slen >= 1 && src[slen - 1] == '=') padding++;
  if (slen >= 2 && src[slen - 2] == '=') padding++;

  out.reserve((slen / 4) * 3 - padding);

  for (size_t i = 0; i < slen; i += 4) {
    const int c0 = decodeChar(src[i]);
    const int c1 = decodeChar(src[i + 1]);
    const int c2 = decodeChar(src[i + 2]);
    const int c3 = decodeChar(src[i + 3]);

    if (c0 < 0 || c1 < 0 || c2 == -1 || c3 == -1) return false;
    if ((c2 == -2 || c3 == -2) && (i + 4) != slen) return false;

    const uint32_t triple = (static_cast<uint32_t>(c0) << 18) | (static_cast<uint32_t>(c1) << 12) |
                            (static_cast<uint32_t>(c2 < 0 ? 0 : c2) << 6) |
                            static_cast<uint32_t>(c3 < 0 ? 0 : c3);

    out.push_back(static_cast<uint8_t>((triple >> 16) & 0xFF));
    if (c2 != -2) {
      out.push_back(static_cast<uint8_t>((triple >> 8) & 0xFF));
    }
    if (c3 != -2) {
      out.push_back(static_cast<uint8_t>(triple & 0xFF));
    }
  }

  return true;
}

}  // namespace base64_compat
