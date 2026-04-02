#include <cstdint>
#include <cstdlib>
#include <iostream>

#include "src/activities/reader/ReaderProgressDebouncer.h"

namespace {

void expect(const bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAILED: " << message << '\n';
    std::exit(1);
  }
}

ReaderProgressSnapshot snapshot(const int chapter, const int page, const int pageCount) {
  return {.chapterIndex = chapter, .pageNumber = page, .pageCount = pageCount};
}

}  // namespace

int main() {
  ReaderProgressDebouncer debouncer;

  debouncer.reset(snapshot(0, 0, 10), 1000);
  expect(!debouncer.needsPersist(1000), "reset state should not be dirty");

  debouncer.observe(snapshot(0, 1, 10));
  expect(!debouncer.needsPersist(1001), "single page turn should stay debounced");

  debouncer.observe(snapshot(0, 2, 10));
  debouncer.observe(snapshot(0, 3, 10));
  expect(!debouncer.needsPersist(1002), "three page turns should still be debounced");

  debouncer.observe(snapshot(0, 4, 10));
  expect(debouncer.needsPersist(1003), "four page turns should trigger persistence");

  debouncer.markPersisted(snapshot(0, 4, 10), 1003);
  expect(!debouncer.needsPersist(1003), "markPersisted should clear dirty state");

  debouncer.observe(snapshot(0, 5, 10));
  expect(!debouncer.needsPersist(ReaderProgressDebouncer::MAX_INTERVAL_MS + 1002),
         "interval check should not trigger before threshold");
  expect(debouncer.needsPersist(1003 + ReaderProgressDebouncer::MAX_INTERVAL_MS),
         "interval threshold should trigger persistence");

  debouncer.markPersisted(snapshot(0, 5, 10), 1003 + ReaderProgressDebouncer::MAX_INTERVAL_MS);
  debouncer.observe(snapshot(0, 6, 10));
  expect(debouncer.needsPersist(1004, true), "force persist should override debounce");

  debouncer.clear();
  debouncer.observe(snapshot(1, 0, 12));
  expect(!debouncer.needsPersist(5000), "first observation after clear should establish baseline");

  std::cout << "ReaderProgressDebouncer tests passed\n";
  return 0;
}
