#include "ReaderBookState.h"

#include <ArduinoJson.h>
#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>

#include "CrossPointSettings.h"

namespace {
constexpr char MODULE[] = "RBS";
constexpr char STATE_DIR[] = "/.crosspoint/reader_state";

String serializeState(const ReaderBookState& state) {
  JsonDocument doc;
  doc["version"] = ReaderBookStateStore::FILE_VERSION;

  JsonObject profile = doc["profile"].to<JsonObject>();
  profile["enabled"] = state.profile.enabled;
  profile["orientation"] = state.profile.settings.orientation;
  profile["fontFamily"] = state.profile.settings.fontFamily;
  profile["fontSize"] = state.profile.settings.fontSize;
  profile["lineSpacing"] = state.profile.settings.lineSpacing;
  profile["paragraphAlignment"] = state.profile.settings.paragraphAlignment;
  profile["extraParagraphSpacing"] = state.profile.settings.extraParagraphSpacing;
  profile["screenMargin"] = state.profile.settings.screenMargin;
  profile["hyphenationEnabled"] = state.profile.settings.hyphenationEnabled;
  profile["embeddedStyle"] = state.profile.settings.embeddedStyle;
  profile["textAntiAliasing"] = state.profile.settings.textAntiAliasing;
  profile["imageRendering"] = state.profile.settings.imageRendering;

  JsonArray bookmarks = doc["bookmarks"].to<JsonArray>();
  for (const ReaderBookmark& bookmark : state.bookmarks) {
    JsonObject entry = bookmarks.add<JsonObject>();
    entry["chapterIndex"] = bookmark.chapterIndex;
    entry["pageNumber"] = bookmark.pageNumber;
    entry["label"] = bookmark.label;
  }

  String json;
  serializeJson(doc, json);
  return json;
}

bool writeJsonAtomicallyIfChanged(const char* path, const String& json) {
  if (Storage.exists(path)) {
    const String current = Storage.readFile(path);
    if (current.length() == json.length() && current == json) {
      LOG_DBG(MODULE, "Skipping unchanged reader state write: %s", path);
      return true;
    }
  }

  Storage.mkdir(STATE_DIR);

  const std::string tmpPath = std::string(path) + ".tmp";
  if (Storage.exists(tmpPath.c_str())) {
    Storage.remove(tmpPath.c_str());
  }

  if (!Storage.writeFile(tmpPath.c_str(), json)) {
    LOG_ERR(MODULE, "Failed to write temp reader state: %s", tmpPath.c_str());
    return false;
  }

  if (Storage.exists(path) && !Storage.remove(path)) {
    LOG_ERR(MODULE, "Failed to replace reader state: %s", path);
    Storage.remove(tmpPath.c_str());
    return false;
  }

  if (!Storage.rename(tmpPath.c_str(), path)) {
    LOG_ERR(MODULE, "Failed to promote reader state temp file: %s", path);
    Storage.remove(tmpPath.c_str());
    return false;
  }

  return true;
}

uint8_t readUint8(const JsonVariantConst& doc, const char* key, const uint8_t fallback) { return doc[key] | fallback; }
}  // namespace

void ReaderSettingsSnapshot::captureCurrent() {
  orientation = SETTINGS.orientation;
  fontFamily = SETTINGS.fontFamily;
  fontSize = SETTINGS.fontSize;
  lineSpacing = SETTINGS.lineSpacing;
  paragraphAlignment = SETTINGS.paragraphAlignment;
  extraParagraphSpacing = SETTINGS.extraParagraphSpacing;
  screenMargin = SETTINGS.screenMargin;
  hyphenationEnabled = SETTINGS.hyphenationEnabled;
  embeddedStyle = SETTINGS.embeddedStyle;
  textAntiAliasing = SETTINGS.textAntiAliasing;
  imageRendering = SETTINGS.imageRendering;
}

void ReaderSettingsSnapshot::apply() const {
  SETTINGS.orientation = orientation;
  SETTINGS.fontFamily = fontFamily;
  SETTINGS.fontSize = fontSize;
  SETTINGS.lineSpacing = lineSpacing;
  SETTINGS.paragraphAlignment = paragraphAlignment;
  SETTINGS.extraParagraphSpacing = extraParagraphSpacing;
  SETTINGS.screenMargin = screenMargin;
  SETTINGS.hyphenationEnabled = hyphenationEnabled;
  SETTINGS.embeddedStyle = embeddedStyle;
  SETTINGS.textAntiAliasing = textAntiAliasing;
  SETTINGS.imageRendering = imageRendering;
}

void ReaderBookProfile::captureCurrentSettings() {
  enabled = true;
  settings.captureCurrent();
}

void ReaderBookProfile::applyToCurrentSettings() const {
  if (!enabled) {
    return;
  }
  settings.apply();
}

std::string ReaderBookStateStore::getStatePath(const std::string& cachePath) {
  const size_t lastSlash = cachePath.find_last_of('/');
  const std::string cacheKey = (lastSlash == std::string::npos) ? cachePath : cachePath.substr(lastSlash + 1);
  return std::string(STATE_DIR) + "/" + cacheKey + ".json";
}

bool ReaderBookStateStore::load(const std::string& cachePath, ReaderBookState& outState) {
  outState = {};

  const std::string statePath = getStatePath(cachePath);
  if (!Storage.exists(statePath.c_str())) {
    return true;
  }

  const String json = Storage.readFile(statePath.c_str());
  if (json.isEmpty()) {
    LOG_ERR(MODULE, "Reader state file is empty: %s", statePath.c_str());
    return false;
  }

  JsonDocument doc;
  const auto error = deserializeJson(doc, json);
  if (error) {
    LOG_ERR(MODULE, "Reader state JSON parse error: %s", error.c_str());
    return false;
  }

  const uint8_t version = doc["version"] | static_cast<uint8_t>(0);
  if (version != 1 && version != FILE_VERSION) {
    LOG_ERR(MODULE, "Unknown reader state version %u", version);
    return false;
  }

  JsonObjectConst profile = doc["profile"].as<JsonObjectConst>();
  outState.profile.enabled = profile["enabled"] | false;
  outState.profile.settings.orientation = readUint8(profile, "orientation", SETTINGS.orientation);
  outState.profile.settings.fontFamily = readUint8(profile, "fontFamily", SETTINGS.fontFamily);
  outState.profile.settings.fontSize = readUint8(profile, "fontSize", SETTINGS.fontSize);
  outState.profile.settings.lineSpacing = readUint8(profile, "lineSpacing", SETTINGS.lineSpacing);
  outState.profile.settings.paragraphAlignment = readUint8(profile, "paragraphAlignment", SETTINGS.paragraphAlignment);
  outState.profile.settings.extraParagraphSpacing =
      readUint8(profile, "extraParagraphSpacing", SETTINGS.extraParagraphSpacing);
  outState.profile.settings.screenMargin = readUint8(profile, "screenMargin", SETTINGS.screenMargin);
  outState.profile.settings.hyphenationEnabled = readUint8(profile, "hyphenationEnabled", SETTINGS.hyphenationEnabled);
  outState.profile.settings.embeddedStyle = readUint8(profile, "embeddedStyle", SETTINGS.embeddedStyle);
  outState.profile.settings.textAntiAliasing = readUint8(profile, "textAntiAliasing", SETTINGS.textAntiAliasing);
  outState.profile.settings.imageRendering = readUint8(profile, "imageRendering", SETTINGS.imageRendering);

  JsonArrayConst bookmarks = doc["bookmarks"].as<JsonArrayConst>();
  outState.bookmarks.reserve(std::min(bookmarks.size(), MAX_BOOKMARKS));
  for (JsonObjectConst entry : bookmarks) {
    if (outState.bookmarks.size() >= MAX_BOOKMARKS) {
      break;
    }

    ReaderBookmark bookmark;
    bookmark.chapterIndex = entry["chapterIndex"] | static_cast<uint16_t>(0);
    bookmark.pageNumber = entry["pageNumber"] | static_cast<uint16_t>(0);
    bookmark.label = entry["label"] | std::string("");
    outState.bookmarks.push_back(std::move(bookmark));
  }

  return true;
}

bool ReaderBookStateStore::save(const std::string& cachePath, const ReaderBookState& state) {
  const std::string statePath = getStatePath(cachePath);
  const String json = serializeState(state);
  return writeJsonAtomicallyIfChanged(statePath.c_str(), json);
}
