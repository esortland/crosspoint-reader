#pragma once

#include <functional>
#include <string>
#include <vector>

#include "../Activity.h"
#include "RecentBooksStore.h"
#include "util/ButtonNavigator.h"

class FileBrowserActivity final : public Activity {
 private:
  // Deletion
  void clearFileMetadata(const std::string& fullPath);

  ButtonNavigator buttonNavigator;

  size_t selectorIndex = 0;

  // Files state
  std::string basepath = "/";
  std::vector<std::string> files;
  bool hasRenderedFrame = false;
  size_t lastRenderedSelectorIndex = 0;
  size_t lastRenderedPageStartIndex = 0;
  size_t lastRenderedFileCount = 0;
  bool lastRenderedShowActionHint = false;
  bool lastRenderedSelectedIsFile = false;
  std::string lastRenderedBasepath;

  // Data loading
  void loadFiles();
  size_t findEntry(const std::string& name) const;
  void rememberSelection() const;
  void restoreSelection();
  void jumpToQuery(const std::string& query);

 public:
  explicit FileBrowserActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string initialPath = "/")
      : Activity("FileBrowser", renderer, mappedInput), basepath(initialPath.empty() ? "/" : std::move(initialPath)) {}
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

#ifdef BENCHMARK_MODE
  bool benchRender();
  void benchMoveSelection(int delta);
  size_t benchFileCount() const { return files.size(); }
  size_t benchSelectionIndex() const { return selectorIndex; }
#endif
};
