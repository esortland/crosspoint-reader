#include "ReaderStatsActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include "MappedInputManager.h"
#include "components/UITheme.h"
#include "fontIds.h"

void ReaderStatsActivity::onEnter() {
  Activity::onEnter();
  requestUpdate();
}

void ReaderStatsActivity::onExit() { Activity::onExit(); }

void ReaderStatsActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) ||
      mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    ActivityResult result;
    result.isCancelled = true;
    setResult(std::move(result));
    finish();
  }
}

void ReaderStatsActivity::render(RenderLock&&) {
  renderer.clearScreen();

  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();
  const auto& metrics = UITheme::getInstance().getMetrics();

  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, title.c_str());

  int y = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing + 20;
  const int lineHeight = renderer.getLineHeight(UI_10_FONT_ID) + 10;
  const int maxWidth = pageWidth - metrics.contentSidePadding * 2;
  for (const std::string& line : lines) {
    const std::string text = renderer.truncatedText(UI_10_FONT_ID, line.c_str(), maxWidth);
    renderer.drawText(UI_10_FONT_ID, metrics.contentSidePadding, y, text.c_str());
    y += lineHeight;
    if (y >= pageHeight - metrics.buttonHintsHeight - metrics.verticalSpacing) {
      break;
    }
  }

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  renderer.displayBuffer();
}
