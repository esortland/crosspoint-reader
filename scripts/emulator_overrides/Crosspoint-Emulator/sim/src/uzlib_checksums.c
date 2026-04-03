#include "uzlib.h"

#include <stdint.h>

uint32_t TINFCC uzlib_adler32(const void *data, unsigned int length, uint32_t prev_sum) {
  const uint8_t *bytes = (const uint8_t *)data;
  uint32_t s1 = prev_sum & 0xffffu;
  uint32_t s2 = (prev_sum >> 16) & 0xffffu;

  if (s1 == 0 && s2 == 0) {
    s1 = 1;
  }

  while (length--) {
    s1 += *bytes++;
    if (s1 >= 65521u) s1 -= 65521u;
    s2 += s1;
    if (s2 >= 65521u) s2 -= 65521u;
  }

  return (s2 << 16) | s1;
}

uint32_t TINFCC uzlib_crc32(const void *data, unsigned int length, uint32_t crc) {
  const uint8_t *bytes = (const uint8_t *)data;

  while (length--) {
    crc ^= *bytes++;
    for (int i = 0; i < 8; i++) {
      const uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
      crc = (crc >> 1) ^ (0xedb88320u & mask);
    }
  }

  return crc;
}
