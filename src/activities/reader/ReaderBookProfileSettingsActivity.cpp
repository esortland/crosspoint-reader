#include "ReaderBookProfileSettingsActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
constexpr int MENU_ITEMS = 12;

const StrId menuNames[MENU_ITEMS] = {
    StrId::STR_BOOK_PROFILE, StrId::STR_ORIENTATION,    StrId::STR_FONT_FAMILY,    StrId::STR_FONT_SIZE,
    StrId::STR_LINE_SPACING, StrId::STR_SCREEN_MARGIN,  StrId::STR_PARA_ALIGNMENT, StrId::STR_EXTRA_SPACING,
    StrId::STR_HYPHENATION,  StrId::STR_EMBEDDED_STYLE, StrId::STR_TEXT_AA,        StrId::STR_IMAGES,
};

const StrId orientationNames[4] = {StrId::STR_PORTRAIT, StrId::STR_LANDSCAPE_CW, StrId::STR_INVERTED,
                                   StrId::STR_LANDSCAPE_CCW};
const StrId fontFamilyNames[3] = {StrId::STR_BOOKERLY, StrId::STR_NOTO_SANS, StrId::STR_OPEN_DYSLEXIC};
const StrId fontSizeNames[4] = {StrId::STR_SMALL, StrId::STR_MEDIUM, StrId::STR_LARGE, StrId::STR_X_LARGE};
const StrId lineSpacingNames[3] = {StrId::STR_TIGHT, StrId::STR_NORMAL, StrId::STR_WIDE};
const StrId paragraphAlignmentNames[5] = {StrId::STR_JUSTIFY, StrId::STR_ALIGN_LEFT, StrId::STR_CENTER,
                                          StrId::STR_ALIGN_RIGHT, StrId::STR_BOOK_S_STYLE};
const StrId imageRenderingNames[3] = {StrId::STR_IMAGES_DISPLAY, StrId::STR_IMAGES_PLACEHOLDER,
                                      StrId::STR_IMAGES_SUPPRESS};
}  // namespace

void ReaderBookProfileSettingsActivity::onEnter() {
  Activity::onEnter();
  selectedIndex = 0;
  requestUpdate();
}

void ReaderBookProfileSettingsActivity::onExit() { Activity::onExit(); }

void ReaderBookProfileSettingsActivity::loop() {
  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    setResult(buildResult());
    finish();
    return;
  }

  if (mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
    handleSelection();
    requestUpdate();
    return;
  }

  buttonNavigator.onNextRelease([this] {
    selectedIndex = ButtonNavigator::nextIndex(selectedIndex, MENU_ITEMS);
    requestUpdate();
  });

  buttonNavigator.onPreviousRelease([this] {
    selectedIndex = ButtonNavigator::previousIndex(selectedIndex, MENU_ITEMS);
    requestUpdate();
  });

  buttonNavigator.onNextContinuous([this] {
    selectedIndex = ButtonNavigator::nextIndex(selectedIndex, MENU_ITEMS);
    requestUpdate();
  });

  buttonNavigator.onPreviousContinuous([this] {
    selectedIndex = ButtonNavigator::previousIndex(selectedIndex, MENU_ITEMS);
    requestUpdate();
  });
}

void ReaderBookProfileSettingsActivity::handleSelection() {
  if (selectedIndex == 0) {
    enabled = !enabled;
    return;
  }

  enabled = true;
  switch (selectedIndex) {
    case 1:
      settings.orientation = (settings.orientation + 1) % 4;
      break;
    case 2:
      settings.fontFamily = (settings.fontFamily + 1) % 3;
      break;
    case 3:
      settings.fontSize = (settings.fontSize + 1) % 4;
      break;
    case 4:
      settings.lineSpacing = (settings.lineSpacing + 1) % 3;
      break;
    case 5:
      if (settings.screenMargin + 5 > 40) {
        settings.screenMargin = 5;
      } else {
        settings.screenMargin += 5;
      }
      break;
    case 6:
      settings.paragraphAlignment = (settings.paragraphAlignment + 1) % 5;
      break;
    case 7:
      settings.extraParagraphSpacing = (settings.extraParagraphSpacing + 1) % 2;
      break;
    case 8:
      settings.hyphenationEnabled = (settings.hyphenationEnabled + 1) % 2;
      break;
    case 9:
      settings.embeddedStyle = (settings.embeddedStyle + 1) % 2;
      break;
    case 10:
      settings.textAntiAliasing = (settings.textAntiAliasing + 1) % 2;
      break;
    case 11:
      settings.imageRendering = (settings.imageRendering + 1) % 3;
      break;
    default:
      break;
  }
}

ActivityResult ReaderBookProfileSettingsActivity::buildResult() const {
  BookProfileSettingsResult result;
  result.enabled = enabled;
  result.orientation = settings.orientation;
  result.fontFamily = settings.fontFamily;
  result.fontSize = settings.fontSize;
  result.lineSpacing = settings.lineSpacing;
  result.paragraphAlignment = settings.paragraphAlignment;
  result.extraParagraphSpacing = settings.extraParagraphSpacing;
  result.screenMargin = settings.screenMargin;
  result.hyphenationEnabled = settings.hyphenationEnabled;
  result.embeddedStyle = settings.embeddedStyle;
  result.textAntiAliasing = settings.textAntiAliasing;
  result.imageRendering = settings.imageRendering;
  return ActivityResult(result);
}

void ReaderBookProfileSettingsActivity::render(RenderLock&&) {
  renderer.clearScreen();

  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();
  const auto& metrics = UITheme::getInstance().getMetrics();

  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, tr(STR_BOOK_PROFILE));

  GUI.drawList(
      renderer,
      Rect{0, metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing, pageWidth,
           pageHeight -
               (metrics.topPadding + metrics.headerHeight + metrics.buttonHintsHeight + metrics.verticalSpacing * 2)},
      MENU_ITEMS, selectedIndex, [](int index) { return std::string(I18N.get(menuNames[index])); }, nullptr, nullptr,
      [this](int index) {
        switch (index) {
          case 0:
            return std::string(enabled ? tr(STR_STATE_ON) : tr(STR_STATE_OFF));
          case 1:
            return std::string(I18N.get(orientationNames[settings.orientation % 4]));
          case 2:
            return std::string(I18N.get(fontFamilyNames[settings.fontFamily % 3]));
          case 3:
            return std::string(I18N.get(fontSizeNames[settings.fontSize % 4]));
          case 4:
            return std::string(I18N.get(lineSpacingNames[settings.lineSpacing % 3]));
          case 5:
            return std::to_string(settings.screenMargin);
          case 6:
            return std::string(I18N.get(paragraphAlignmentNames[settings.paragraphAlignment % 5]));
          case 7:
            return std::string(settings.extraParagraphSpacing ? tr(STR_STATE_ON) : tr(STR_STATE_OFF));
          case 8:
            return std::string(settings.hyphenationEnabled ? tr(STR_STATE_ON) : tr(STR_STATE_OFF));
          case 9:
            return std::string(settings.embeddedStyle ? tr(STR_STATE_ON) : tr(STR_STATE_OFF));
          case 10:
            return std::string(settings.textAntiAliasing ? tr(STR_STATE_ON) : tr(STR_STATE_OFF));
          case 11:
            return std::string(I18N.get(imageRenderingNames[settings.imageRendering % 3]));
          default:
            return std::string();
        }
      },
      true);

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_TOGGLE), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
