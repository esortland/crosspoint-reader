#pragma once

#include <string>
#include <vector>

struct ReaderSettingsSnapshot {
  uint8_t orientation = 0;
  uint8_t fontFamily = 0;
  uint8_t fontSize = 0;
  uint8_t lineSpacing = 0;
  uint8_t paragraphAlignment = 0;
  uint8_t extraParagraphSpacing = 0;
  uint8_t screenMargin = 0;
  uint8_t hyphenationEnabled = 0;
  uint8_t embeddedStyle = 0;
  uint8_t textAntiAliasing = 0;
  uint8_t imageRendering = 0;

  void captureCurrent();
  void apply() const;
};

struct ReaderBookmark {
  uint16_t chapterIndex = 0;
  uint16_t pageNumber = 0;
  std::string label;
};

struct ReaderBookProfile {
  bool enabled = false;
  ReaderSettingsSnapshot settings = {};

  void captureCurrentSettings();
  void applyToCurrentSettings() const;
};

struct ReaderBookState {
  ReaderBookProfile profile = {};
  std::vector<ReaderBookmark> bookmarks = {};
};

class ReaderBookStateStore {
 public:
  static constexpr uint8_t FILE_VERSION = 2;
  static constexpr size_t MAX_BOOKMARKS = 32;

  static std::string getStatePath(const std::string& cachePath);
  static bool load(const std::string& cachePath, ReaderBookState& outState);
  static bool save(const std::string& cachePath, const ReaderBookState& state);
};
