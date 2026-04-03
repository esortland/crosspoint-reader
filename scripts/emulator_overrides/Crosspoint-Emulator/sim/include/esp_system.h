#pragma once

#include "ESP.h"

#include <cstdint>

inline uint32_t esp_get_free_heap_size() {
  return ESP.getFreeHeap();
}
