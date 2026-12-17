#pragma once

#include "activities/Activity.h"

class ReadingStatsActivity final : public Activity {
  int chapterRemainingPages_;
  int bookRemainingPages_;

 public:
  ReadingStatsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, int chapterRemainingPages = -1,
                       int bookRemainingPages = -1);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&& lock) override;
};
