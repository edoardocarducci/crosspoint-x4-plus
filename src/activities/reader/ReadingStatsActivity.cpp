#include "ReadingStatsActivity.h"

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "ReadingStatsStore.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
void formatDurationShort(uint32_t totalSeconds, char* out, size_t cap) {
  const uint32_t mins = totalSeconds / 60U;
  if (mins >= 60U) {
    snprintf(out, cap, "%luh %02lum", static_cast<unsigned long>(mins / 60U), static_cast<unsigned long>(mins % 60U));
  } else {
    snprintf(out, cap, "%lum", static_cast<unsigned long>(mins));
  }
}

void drawStatRow(const GfxRenderer& renderer, int x, int rightX, int y, const char* label, const char* value) {
  renderer.drawText(UI_10_FONT_ID, x, y, label, true, EpdFontFamily::REGULAR);
  const int valW = renderer.getTextWidth(UI_10_FONT_ID, value, EpdFontFamily::BOLD);
  renderer.drawText(UI_10_FONT_ID, std::max(x + 120, rightX - valW), y, value, true, EpdFontFamily::BOLD);
}
}  // namespace

ReadingStatsActivity::ReadingStatsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                           int chapterRemainingPages, int bookRemainingPages)
    : Activity("ReadingStats", renderer, mappedInput),
      chapterRemainingPages_(chapterRemainingPages),
      bookRemainingPages_(bookRemainingPages) {}

void ReadingStatsActivity::onEnter() {
  Activity::onEnter();
  requestUpdate();
}

void ReadingStatsActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
    READING_STATS.cycleDailyGoal(-1);
    requestUpdate();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Right) ||
      mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    READING_STATS.cycleDailyGoal(1);
    requestUpdate();
    return;
  }
}

void ReadingStatsActivity::render(RenderLock&&) {
  renderer.clearScreen();

  const Rect headerRect = UITheme::getInstance().getHeaderRect(renderer, true, false);
  GUI.drawHeader(renderer, headerRect, tr(STR_READING_STATS));

  const ThemeMetrics& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int x = safe.x + metrics.contentSidePadding;
  const int rightX = safe.x + safe.width - metrics.contentSidePadding;
  const int boxW = rightX - x;
  int y = safe.y + metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing + 8;

  // Daily Goal progress card
  const int cardH = 82;
  renderer.drawRect(x, y, boxW, cardH, 2, true);
  char goalVal[40];
  const uint32_t todayMin = READING_STATS.todaySeconds / 60U;
  const uint8_t pct = READING_STATS.dailyGoalPercent();
  snprintf(goalVal, sizeof(goalVal), "%lu / %u min (%u%%)", static_cast<unsigned long>(todayMin),
           READING_STATS.dailyGoalMinutes, pct);

  renderer.drawText(UI_12_FONT_ID, x + 12, y + 12, tr(STR_STATS_DAILY_GOAL), true, EpdFontFamily::BOLD);
  const int goalValW = renderer.getTextWidth(UI_10_FONT_ID, goalVal, EpdFontFamily::BOLD);
  renderer.drawText(UI_10_FONT_ID, rightX - 12 - goalValW, y + 14, goalVal, true, EpdFontFamily::BOLD);

  const int barX = x + 12;
  const int barY = y + 48;
  const int barW = boxW - 24;
  const int barH = 18;
  renderer.drawRect(barX, barY, barW, barH, true);
  if (pct > 0 && barW > 4) {
    const int fillW = std::max(4, ((barW - 4) * pct) / 100);
    renderer.fillRect(barX + 2, barY + 2, fillW, barH - 4, true);
  }

  y += cardH + 26;

  // Metrics rows
  constexpr int rowStep = 42;
  char durBuf[24];
  char valBuf[56];

  formatDurationShort(READING_STATS.todaySeconds, durBuf, sizeof(durBuf));
  snprintf(valBuf, sizeof(valBuf), "%s (%lu %s)", durBuf, static_cast<unsigned long>(READING_STATS.todayPages),
           tr(STR_STATS_PAGES_UNIT));
  drawStatRow(renderer, x, rightX, y, tr(STR_STATS_TODAY), valBuf);
  y += rowStep;
  renderer.drawLine(x, y - 12, rightX, y - 12, true);

  snprintf(valBuf, sizeof(valBuf), "%u %s", READING_STATS.streakDays, tr(STR_STATS_DAYS_UNIT));
  drawStatRow(renderer, x, rightX, y, tr(STR_STATS_STREAK), valBuf);
  y += rowStep;
  renderer.drawLine(x, y - 12, rightX, y - 12, true);

  const float ppm = READING_STATS.averagePagesPerMin();
  if (ppm > 0.0f) {
    snprintf(valBuf, sizeof(valBuf), "%.1f %s", ppm, tr(STR_STATS_PPM_UNIT));
  } else {
    snprintf(valBuf, sizeof(valBuf), "--");
  }
  drawStatRow(renderer, x, rightX, y, tr(STR_STATS_SPEED), valBuf);
  y += rowStep;
  renderer.drawLine(x, y - 12, rightX, y - 12, true);

  formatDurationShort(READING_STATS.totalSeconds, durBuf, sizeof(durBuf));
  snprintf(valBuf, sizeof(valBuf), "%s (%lu %s)", durBuf, static_cast<unsigned long>(READING_STATS.totalPages),
           tr(STR_STATS_PAGES_UNIT));
  drawStatRow(renderer, x, rightX, y, tr(STR_STATS_TOTAL), valBuf);
  y += rowStep;

  auto formatEta = [&](int remPages, char* out, size_t cap) {
    if (remPages == 0) {
      snprintf(out, cap, "< 1m");
    } else if (ppm <= 0.0f) {
      snprintf(out, cap, "--");
    } else {
      const uint32_t estMin = READING_STATS.estimatedMinutesLeft(remPages);
      formatDurationShort(estMin * 60U, out, cap);
    }
  };

  if (chapterRemainingPages_ >= 0) {
    renderer.drawLine(x, y - 12, rightX, y - 12, true);
    formatEta(chapterRemainingPages_, valBuf, sizeof(valBuf));
    drawStatRow(renderer, x, rightX, y, tr(STR_STATS_EST_CHAPTER), valBuf);
    y += rowStep;
  }

  if (bookRemainingPages_ >= 0) {
    renderer.drawLine(x, y - 12, rightX, y - 12, true);
    formatEta(bookRemainingPages_, valBuf, sizeof(valBuf));
    drawStatRow(renderer, x, rightX, y, tr(STR_STATS_EST_BOOK), valBuf);
    y += rowStep;
  }

  if (READING_STATS.totalPages == 0 && READING_STATS.totalSeconds == 0 && y + 32 <= safe.y + safe.height) {
    UITheme::drawCenteredText(renderer, safe, UI_10_FONT_ID, y + 12, tr(STR_STATS_NO_DATA), true);
  }

  GUI.drawButtonHints(renderer, tr(STR_BACK), tr(STR_STATS_CHANGE_GOAL), "-", "+");
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
