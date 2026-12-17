#include "ReadingStatsStore.h"

#include <Logging.h>
#include <TrustedTime.h>

#include <algorithm>
#include <ctime>
#include <iterator>

namespace {
constexpr uint16_t DAILY_GOAL_PRESETS[] = {15, 30, 45, 60, 90};

uint32_t ymdToJdn(uint32_t ymd) {
  int y = static_cast<int>(ymd / 10000);
  int m = static_cast<int>((ymd / 100) % 100);
  int d = static_cast<int>(ymd % 100);
  if (y < 1970 || m < 1 || m > 12 || d < 1 || d > 31) return 0;
  const int a = (14 - m) / 12;
  y = y + 4800 - a;
  m = m + 12 * a - 3;
  return static_cast<uint32_t>(d + (153 * m + 2) / 5 + 365 * y + y / 4 - y / 100 + y / 400 - 32045);
}
}  // namespace

void ReadingStatsStore::toJson(JsonDocument& doc) const {
  doc["totalSeconds"] = totalSeconds;
  doc["todaySeconds"] = todaySeconds;
  doc["todayPages"] = todayPages;
  doc["totalPages"] = totalPages;
  doc["streakDays"] = streakDays;
  doc["lastReadDay"] = lastReadDay;
  doc["dailyGoalMinutes"] = dailyGoalMinutes;
}

bool ReadingStatsStore::fromJson(JsonVariantConst doc) {
  totalSeconds = doc["totalSeconds"] | 0U;
  todaySeconds = doc["todaySeconds"] | 0U;
  todayPages = doc["todayPages"] | 0U;
  totalPages = doc["totalPages"] | 0U;
  streakDays = doc["streakDays"] | 0U;
  lastReadDay = doc["lastReadDay"] | 0U;
  dailyGoalMinutes = doc["dailyGoalMinutes"] | 30U;
  if (dailyGoalMinutes < 5 || dailyGoalMinutes > 600) {
    dailyGoalMinutes = 30;
  }
  dirty = false;
  LOG_DBG("RSS", "Reading stats loaded (totalPages=%lu, streak=%u)", static_cast<unsigned long>(totalPages),
          streakDays);
  return true;
}

uint32_t ReadingStatsStore::todayYmdNow() {
  const time_t now = trustedtime::trustedNow();
  if (now <= 0) return 0;
  struct tm tmNow {};
  if (!localtime_r(&now, &tmNow)) return 0;
  return static_cast<uint32_t>((tmNow.tm_year + 1900) * 10000 + (tmNow.tm_mon + 1) * 100 + tmNow.tm_mday);
}

void ReadingStatsStore::recordReadingTick(uint32_t activeSeconds, bool pageTurned, uint32_t todayYmd) {
  activeSeconds = std::min<uint32_t>(activeSeconds, 120U);

  if (todayYmd != 0 && todayYmd != lastReadDay) {
    if (lastReadDay == 0) {
      streakDays = 1;
      lastReadDay = todayYmd;
    } else if (todayYmd > lastReadDay) {
      todaySeconds = 0;
      todayPages = 0;
      const uint32_t prevJdn = ymdToJdn(lastReadDay);
      const uint32_t currJdn = ymdToJdn(todayYmd);
      if (prevJdn != 0 && currJdn == prevJdn + 1) {
        streakDays++;
      } else {
        streakDays = 1;
      }
      lastReadDay = todayYmd;
    }
  } else if (streakDays == 0 && (pageTurned || activeSeconds > 0)) {
    streakDays = 1;
  }

  totalSeconds += activeSeconds;
  todaySeconds += activeSeconds;
  if (pageTurned) {
    totalPages++;
    todayPages++;
  }
  dirty = true;
}

float ReadingStatsStore::averagePagesPerMin() const {
  if (totalSeconds < 60 || totalPages == 0) return 0.0f;
  return static_cast<float>(totalPages) / (static_cast<float>(totalSeconds) / 60.0f);
}

uint32_t ReadingStatsStore::estimatedMinutesLeft(int remainingPages) const {
  if (remainingPages <= 0) return 0;
  const float ppm = averagePagesPerMin();
  if (ppm <= 0.0f) return 0;
  const uint32_t mins = static_cast<uint32_t>(static_cast<float>(remainingPages) / ppm + 0.5f);
  return std::max<uint32_t>(1U, mins);
}

uint8_t ReadingStatsStore::dailyGoalPercent() const {
  const uint32_t targetSec = static_cast<uint32_t>(dailyGoalMinutes) * 60U;
  if (targetSec == 0) return 100;
  return static_cast<uint8_t>(std::min<uint32_t>(100U, (todaySeconds * 100U) / targetSec));
}

void ReadingStatsStore::cycleDailyGoal(int delta) {
  constexpr int count = static_cast<int>(std::size(DAILY_GOAL_PRESETS));
  int idx = 0;
  uint16_t bestDiff = UINT16_MAX;
  for (int i = 0; i < count; i++) {
    const uint16_t diff =
        dailyGoalMinutes > DAILY_GOAL_PRESETS[i] ? dailyGoalMinutes - DAILY_GOAL_PRESETS[i] : DAILY_GOAL_PRESETS[i] - dailyGoalMinutes;
    if (diff < bestDiff) {
      bestDiff = diff;
      idx = i;
    }
  }
  const int step = (delta >= 0) ? 1 : -1;
  idx = (idx + step + count) % count;
  dailyGoalMinutes = DAILY_GOAL_PRESETS[idx];
  if (saveToFile()) {
    dirty = false;
  }
}

void ReadingStatsStore::saveIfDirty() {
  if (!dirty) return;
  if (saveToFile()) {
    dirty = false;
  }
}
