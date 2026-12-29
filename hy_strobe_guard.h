#pragma once

// 3.35.3.12 防忘关频闪模式 + 无怀挡车型 0x3C2 MUX1 远光按键 / 0x2E1 喇叭兜底观测。
// 设计约束：纯软件状态机与只读观测，不新增任何未经实车标定的 CAN 注入帧。
#include <stdint.h>
#include <string.h>

static constexpr uint32_t HY_STROBE_GUARD_IDLE_MS = 180000u; // 3 分钟无刷新自动撤销，防忘关

static bool hyStrobeManualActive = false;
static uint32_t hyStrobeManualStartMs = 0u;
static uint32_t hyStrobeManualRefreshMs = 0u;
static uint32_t hyStrobeAutoOffCount = 0u;
static uint32_t hyStrobeManualReleaseCount = 0u;

static bool hyMux1TemplateReady = false;
static uint32_t hyMux1TemplateMs = 0u;
static uint8_t hyMux1Template[8] = {0u};
static bool hyHigh3c2Tx = false;
static uint32_t hyHigh3c2TxCount = 0u;
static uint8_t hyHighSource = 0u; // 0=none 1=stalk 2=3C2-MUX1 3=AP-forced
static uint32_t hyHorn2E1Rx = 0u;
static uint32_t hyHorn2E1Ms = 0u;

static inline void hyStrobeGuardMarkActive(uint32_t now) {
  const uint32_t stamp = now ? now : 1u;
  if (!hyStrobeManualActive) hyStrobeManualStartMs = stamp;
  hyStrobeManualActive = true;
  hyStrobeManualRefreshMs = stamp;
}

static inline void hyStrobeGuardMarkInactive() {
  hyStrobeManualActive = false;
  hyStrobeManualStartMs = 0u;
  hyStrobeManualRefreshMs = 0u;
}

static inline bool hyStrobeGuardSetManual(bool active) {
  if (active) {
    if (!P4_LIGHTING_BODY_TX_SUPPORTED() ||
        activeTurnSignalVariant != TURN_SIGNAL_STALK) return false;
    if (!lightingSetStrobeActive(true)) return false;
    hyStrobeGuardMarkActive(millis());
  } else {
    if (hyStrobeManualActive) ++hyStrobeManualReleaseCount;
    hyStrobeGuardMarkInactive();
    if (lightingState.hs2.armed) {
      if (!lightingSetStrobeActive(false)) return false;
    }
  }
  return true;
}

// 观察 0x3C2 MUX1 模板与 0x2E1 喇叭兜底帧（只读，不修改任何发送路径）
static inline void hyStrobeGuardObserve(uint8_t bus, uint32_t id, uint8_t dlc,
                                        const uint8_t *data, uint32_t ms) {
  if (!data || dlc < 8u) return;
  (void)bus;
  if (id == 0x3C2u) {
    if ((uint8_t)(data[0] & 0x03u) == 1u) {
      memcpy(hyMux1Template, data, 8u);
      hyMux1TemplateReady = true;
      hyMux1TemplateMs = ms ? ms : 1u;
    }
  } else if (id == 0x2E1u) {
    ++hyHorn2E1Rx;
    hyHorn2E1Ms = ms ? ms : 1u;
  }
}

// 在 loop 中调用（内部 1000ms 限频）：防忘关超时撤销 + 更新远光来源诊断
static inline void hyStrobeGuardTick(uint32_t now) {
  static uint32_t lastTickMs = 0u;
  if ((uint32_t)(now - lastTickMs) < 1000u) return;
  lastTickMs = now;
  if (hyStrobeManualActive) {
    const bool hs2Armed = lightingState.hs2.armed;
    if (!hs2Armed) {
      hyStrobeGuardMarkInactive();
    } else if ((uint32_t)(now - hyStrobeManualRefreshMs) >= HY_STROBE_GUARD_IDLE_MS) {
      lightingSetStrobeActive(false);
      hyStrobeGuardMarkInactive();
      ++hyStrobeAutoOffCount;
    }
  }
  const bool apForced = lightingPermission;
  const bool hs2Armed = lightingState.hs2.armed;
  const uint8_t source = apForced ? 3u
      : (hs2Armed ? (hyStrobeManualActive ? 2u : 1u)
                  : (hyMux1TemplateReady && (uint32_t)(now - hyMux1TemplateMs) < 1000u ? 2u : 0u));
  hyHighSource = source;
  hyHigh3c2Tx = hs2Armed && P4_LIGHTING_BODY_TX_SUPPORTED();
  if (hyHigh3c2Tx) ++hyHigh3c2TxCount;
}

static inline String hyStrobeGuardStatsJson() {
  const uint32_t now = millis();
  String json;
  JsonWriterArduino jw(json);
  jw.boolean("ok", true);
  jw.boolean("strobeManualActive", hyStrobeManualActive);
  jw.u32("strobeManualMs", hyStrobeManualActive ? (uint32_t)(now - hyStrobeManualStartMs) : 0u);
  jw.u32("strobeAutoOffCount", hyStrobeAutoOffCount);
  jw.u32("strobeManualReleaseCount", hyStrobeManualReleaseCount);
  jw.boolean("mux1TemplateReady", hyMux1TemplateReady &&
             (uint32_t)(now - hyMux1TemplateMs) < 5000u);
  jw.boolean("highStrobeSupported", activeTurnSignalVariant == TURN_SIGNAL_STALK);
  jw.boolean("high3c2Tx", hyHigh3c2Tx);
  jw.u32("high3c2TxCount", hyHigh3c2TxCount);
  jw.u32("highSource", hyHighSource);
  jw.u32("horn2E1Rx", hyHorn2E1Rx);
  jw.u32("horn2E1AgeMs", hyHorn2E1Ms ? (uint32_t)(now - hyHorn2E1Ms) : 0xFFFFFFFFu);
  jw.finish();
  return json;
}
