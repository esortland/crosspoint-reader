#pragma once

#include <cstdint>

struct ReaderProgressSnapshot {
  int32_t chapterIndex = 0;
  int32_t pageNumber = 0;
  int32_t pageCount = 0;

  bool operator==(const ReaderProgressSnapshot& other) const {
    return chapterIndex == other.chapterIndex && pageNumber == other.pageNumber && pageCount == other.pageCount;
  }

  bool operator!=(const ReaderProgressSnapshot& other) const { return !(*this == other); }
};

class ReaderProgressDebouncer {
 public:
  static constexpr uint8_t MAX_STEPS_BEFORE_PERSIST = 4;
  static constexpr unsigned long MAX_INTERVAL_MS = 15000UL;

  void clear() {
    initialized = false;
    dirty = false;
    stepsSincePersist = 0;
    lastPersistMs = 0UL;
    lastObserved = {};
    lastPersisted = {};
  }

  void reset(const ReaderProgressSnapshot& snapshot, unsigned long nowMs) {
    initialized = true;
    dirty = false;
    stepsSincePersist = 0;
    lastPersistMs = nowMs;
    lastObserved = snapshot;
    lastPersisted = snapshot;
  }

  void observe(const ReaderProgressSnapshot& snapshot) {
    if (!initialized) {
      lastObserved = snapshot;
      lastPersisted = snapshot;
      initialized = true;
      dirty = false;
      stepsSincePersist = 0;
      return;
    }

    if (snapshot == lastObserved) {
      return;
    }

    lastObserved = snapshot;
    if (snapshot == lastPersisted) {
      dirty = false;
      stepsSincePersist = 0;
      return;
    }

    dirty = true;
    if (stepsSincePersist < UINT8_MAX) {
      stepsSincePersist++;
    }
  }

  bool needsPersist(unsigned long nowMs, bool force = false) const {
    if (!initialized || !dirty) {
      return false;
    }
    if (force) {
      return true;
    }
    if (stepsSincePersist >= MAX_STEPS_BEFORE_PERSIST) {
      return true;
    }
    return (nowMs - lastPersistMs) >= MAX_INTERVAL_MS;
  }

  void markPersisted(const ReaderProgressSnapshot& snapshot, unsigned long nowMs) {
    initialized = true;
    dirty = false;
    stepsSincePersist = 0;
    lastPersistMs = nowMs;
    lastObserved = snapshot;
    lastPersisted = snapshot;
  }

 private:
  ReaderProgressSnapshot lastObserved{};
  ReaderProgressSnapshot lastPersisted{};
  unsigned long lastPersistMs = 0UL;
  uint8_t stepsSincePersist = 0;
  bool initialized = false;
  bool dirty = false;
};
