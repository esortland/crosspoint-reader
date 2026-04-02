#pragma once

#include "RecentBooksStore.h"

class LibraryIndexStore {
  static LibraryIndexStore instance;
  std::vector<RecentBook> books;

 public:
  static LibraryIndexStore& getInstance() { return instance; }

  const std::vector<RecentBook>& getBooks() const { return books; }
  void replaceBooks(std::vector<RecentBook>&& newBooks);
  bool loadFromFile();
  bool saveToFile() const;
};

#define LIBRARY_INDEX LibraryIndexStore::getInstance()
