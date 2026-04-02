#include "LibraryIndexStore.h"

#include <ArduinoJson.h>
#include <HalStorage.h>
#include <Logging.h>

namespace {
constexpr char MODULE[] = "LIB";
constexpr char LIBRARY_INDEX_PATH[] = "/.crosspoint/library.json";
constexpr uint8_t LIBRARY_INDEX_VERSION = 1;

String serializeBooks(const std::vector<RecentBook>& books) {
  JsonDocument doc;
  doc["version"] = LIBRARY_INDEX_VERSION;
  JsonArray array = doc["books"].to<JsonArray>();
  for (const RecentBook& book : books) {
    JsonObject entry = array.add<JsonObject>();
    entry["path"] = book.path;
    entry["title"] = book.title;
    entry["author"] = book.author;
    entry["coverBmpPath"] = book.coverBmpPath;
  }

  String json;
  serializeJson(doc, json);
  return json;
}
}  // namespace

LibraryIndexStore LibraryIndexStore::instance;

void LibraryIndexStore::replaceBooks(std::vector<RecentBook>&& newBooks) { books = std::move(newBooks); }

bool LibraryIndexStore::loadFromFile() {
  books.clear();
  if (!Storage.exists(LIBRARY_INDEX_PATH)) {
    return false;
  }

  const String json = Storage.readFile(LIBRARY_INDEX_PATH);
  if (json.isEmpty()) {
    return false;
  }

  JsonDocument doc;
  const auto error = deserializeJson(doc, json);
  if (error) {
    LOG_ERR(MODULE, "Failed to parse library index: %s", error.c_str());
    return false;
  }

  if ((doc["version"] | static_cast<uint8_t>(0)) != LIBRARY_INDEX_VERSION) {
    LOG_ERR(MODULE, "Unknown library index version");
    return false;
  }

  JsonArrayConst array = doc["books"].as<JsonArrayConst>();
  books.reserve(array.size());
  for (JsonObjectConst entry : array) {
    books.push_back({
        entry["path"] | std::string(""),
        entry["title"] | std::string(""),
        entry["author"] | std::string(""),
        entry["coverBmpPath"] | std::string(""),
    });
  }

  return true;
}

bool LibraryIndexStore::saveToFile() const {
  Storage.mkdir("/.crosspoint");
  const String json = serializeBooks(books);
  if (Storage.exists(LIBRARY_INDEX_PATH)) {
    const String current = Storage.readFile(LIBRARY_INDEX_PATH);
    if (current == json) {
      return true;
    }
  }

  const std::string tempPath = std::string(LIBRARY_INDEX_PATH) + ".tmp";
  if (Storage.exists(tempPath.c_str())) {
    Storage.remove(tempPath.c_str());
  }

  if (!Storage.writeFile(tempPath.c_str(), json)) {
    LOG_ERR(MODULE, "Failed to write library temp file");
    return false;
  }

  if (Storage.exists(LIBRARY_INDEX_PATH) && !Storage.remove(LIBRARY_INDEX_PATH)) {
    LOG_ERR(MODULE, "Failed to replace library index");
    Storage.remove(tempPath.c_str());
    return false;
  }

  if (!Storage.rename(tempPath.c_str(), LIBRARY_INDEX_PATH)) {
    LOG_ERR(MODULE, "Failed to finalize library index");
    Storage.remove(tempPath.c_str());
    return false;
  }

  return true;
}
