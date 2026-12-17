#pragma once

#include <ArduinoJson.h>
#include <PersistableStore.h>

#include <cstdint>

class ReadingStatsStore : public PersistableStore<ReadingStatsStore> {
  ReadingStatsStore() = default;
  ~ReadingStatsStore() = default;

  friend class PersistableStore<ReadingStatsStore>;

  bool dirty = false;

 public:
  uint32_t totalSeconds = 0;
  uint32_t todaySeconds = 0;
  uint32_t todayPages = 0;
  uint32_t totalPages = 0;
  uint16_t streakDays = 0;
  uint32_t lastReadDay = 0;  // YYYYMMDD when clock is synced, 0 otherwise
  uint16_t dailyGoalMinutes = 30;

  static const char* getFilePath() { return "/.crosspoint/reading_stats.json"; }

  void toJson(JsonDocument& doc) const;
  bool fromJson(JsonVariantConst doc);

  static uint32_t todayYmdNow();
  void recordReadingTick(uint32_t activeSeconds, bool pageTurned, uint32_t todayYmd);
  float averagePagesPerMin() const;
  uint32_t estimatedMinutesLeft(int remainingPages) const;
  uint8_t dailyGoalPercent() const;
  void cycleDailyGoal(int delta = 1);
  void saveIfDirty();
};

#define READING_STATS ReadingStatsStore::getInstance()
