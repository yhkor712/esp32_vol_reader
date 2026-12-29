#pragma once

#include <stdint.h>

#include "settings.h"

// 在獨立的工作裡量測，並從 USB 輸出 CSV。網頁再忙也不會影響取樣。
namespace sampler {

struct Snapshot {
  uint32_t timeMs;
  const char* status;
  bool valid;       // false 時以下電壓都沒有意義
  float rawV;       // 校正前
  float volts;      // 校正後
  int avgCount;     // 平均用了幾筆，最多 kAverageCount
  float rawAvgV;    // 最近幾筆原始讀值的平均，校正時使用
  float rawSpreadV; // 最近幾筆的最大值減最小值，用來判斷電壓是否穩定
};

constexpr int kAverageCount = 10;

void begin(const settings::Calibration& calibration);
Snapshot latest();
settings::Calibration calibration();
void setCalibration(const settings::Calibration& calibration);

}  // namespace sampler
