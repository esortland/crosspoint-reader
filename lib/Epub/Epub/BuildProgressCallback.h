#pragma once

#include <cstdint>

struct BuildProgressCallback {
  void* ctx = nullptr;
  void (*fn)(void* ctx, uint32_t current, uint32_t total) = nullptr;

  void report(uint32_t current, uint32_t total) const {
    if (fn) {
      fn(ctx, current, total);
    }
  }

  explicit operator bool() const { return fn != nullptr; }
};
