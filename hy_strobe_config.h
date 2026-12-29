#pragma once
// ─────────────────────────────────────────────────────────────
// 3.35.3.12 远光频闪速度可调 + 防忘关模式
// 40-250ms 半周期（默认 70ms / 7.1Hz），远光爆闪与喇叭联动共用，掉电保存。
// strobeMode: 0=经典三拉启动/一拉停止（默认）；1=防忘关（单拉闪两次、按住持续、松手即关）
// ─────────────────────────────────────────────────────────────

#include <Arduino.h>
#include <Preferences.h>

#define HY_STROBE_NVS_NS    "lighting"
#define HY_STROBE_KEY_HALF  "strobeHalfMs"
#define HY_STROBE_KEY_MODE  "strobeMode"

static constexpr uint16_t HY_STROBE_HALF_MIN = 40u;
static constexpr uint16_t HY_STROBE_HALF_MAX = 250u;
static constexpr uint16_t HY_STROBE_HALF_DEF = 70u;

static volatile uint16_t hyStrobeHalfMs = HY_STROBE_HALF_DEF;
static volatile uint8_t  hyStrobeMode = 0u;

static inline uint16_t hyStrobeHalfMsGet() { return hyStrobeHalfMs; }
static inline uint8_t  hyStrobeModeGet() { return hyStrobeMode; }

static void hyStrobeConfigLoad() {
  Preferences p;
  if (!p.begin(HY_STROBE_NVS_NS, true)) return;
  const uint16_t half = (uint16_t)p.getUInt(HY_STROBE_KEY_HALF, HY_STROBE_HALF_DEF);
  const uint8_t mode = (uint8_t)p.getUChar(HY_STROBE_KEY_MODE, 0u);
  p.end();
  hyStrobeHalfMs = (half >= HY_STROBE_HALF_MIN && half <= HY_STROBE_HALF_MAX)
                       ? half : HY_STROBE_HALF_DEF;
  hyStrobeMode = (mode <= 1u) ? mode : 0u;
}

static bool hyStrobeConfigSet(uint16_t half, uint8_t mode, const char *&err) {
  if (half < HY_STROBE_HALF_MIN || half > HY_STROBE_HALF_MAX) {
    err = "invalid-strobe-half-ms";
    return false;
  }
  if (mode > 1u) {
    err = "invalid-strobe-mode";
    return false;
  }
  Preferences p;
  if (!p.begin(HY_STROBE_NVS_NS, false)) { err = "nvs-open-failed"; return false; }
  const size_t okH = p.putUInt(HY_STROBE_KEY_HALF, half);
  const size_t okM = p.putUChar(HY_STROBE_KEY_MODE, mode);
  p.end();
  if (okH == 0 || okM == 0) { err = "nvs-write-failed"; return false; }
  hyStrobeHalfMs = half;
  hyStrobeMode = mode;
  err = "applied";
  return true;
}
