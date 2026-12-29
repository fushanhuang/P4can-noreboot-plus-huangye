#pragma once
// ─────────────────────────────────────────────────────────────
// 后排安全带免提醒（hy-v24）—— 0x3C2 VCLEFT_switchStatus mux0
//
// 设计原则（并入 Victor 3.35.3.10 共享 0x3C2 合成链，零绕过）：
//   1. 只观察/改写 CAN A (P4_BODY) 的 0x3C2，且严格限定 (d[0] & 3) == 0 (mux0)。
//      MUX1 的远光爆闪/转向灯/滚轮换挡/连续 AP/方向盘远光按键一概不碰。
//   2. MUX0 bit2 喇叭位、byte7 高 4 位不透明状态原样透传，仅改 opendbc BO_ 962
//      已确证的 2-bit 占用/安全带字段；该帧无 checksum/counter/CRC。
//   3. 全部 TX 走 canTxNativeASendValidated()：与作者共享 0x3C2 合成同一把
//      canTxBarrierMutex + epoch + freshMask + 非阻塞抢锁 + TX trace；
//      P4_TLSSC_NR_PRIORITY_YIELD() 为真（0x331 抢占 / 2s bootStagger）时直接让出。
//   4. 只在「后排占用 ON 且未系」的事件边界单发一次，已达标跳过 + 冷却，
//      上电 60s 窗口内生效；稳态绝不每帧 echo，黑屏/休眠边界不注入。
//   5. NVS 写入不在 portENTER_CRITICAL 自旋锁内执行。
// ─────────────────────────────────────────────────────────────

#include <Arduino.h>
#include <Preferences.h>

#define HY_RB_NVS_NS      "features"
#define HY_RB_KEY_ON      "rearBeltOff"
#define HY_RB_KEY_MODE    "rearBeltMode"

static constexpr uint32_t HY_RB_ID          = 0x3C2u;
static constexpr uint8_t  HY_RB_DLC         = 8u;
static constexpr uint32_t HY_RB_WINDOW_MS   = 60000u;
static constexpr uint32_t HY_RB_COOLDOWN_MS = 2000u;

// 2-bit switch 枚举（opendbc VAL_ 962）：0=SNA, 1=OFF, 2=ON, 3=FAULT
static constexpr uint8_t HY_RB_SW_OFF = 1u;
static constexpr uint8_t HY_RB_SW_ON  = 2u;

// 位起始（readBitsLE / writeBitsLE 语义）
static constexpr int HY_RB_FL_BUCKLE = 48;
static constexpr int HY_RB_FR_OCC    = 50;
static constexpr int HY_RB_RL_BUCKLE = 52;
static constexpr int HY_RB_RC_OCC    = 54;
static constexpr int HY_RB_RL_OCC    = 56;
static constexpr int HY_RB_RR_OCC    = 58;

static portMUX_TYPE       hyRbMux          = portMUX_INITIALIZER_UNLOCKED;
static volatile bool      hyRbEnabled      = false;
static volatile uint8_t   hyRbMode         = 0u;   // 0=后排三座, 1=前排+后排
static volatile uint32_t  hyRbRx           = 0;
static volatile uint32_t  hyRbTxOk         = 0;
static volatile uint32_t  hyRbTxSkip       = 0;
static volatile uint32_t  hyRbTxFail       = 0;
static volatile uint32_t  hyRbArmedMs      = 0;
static volatile uint32_t  hyRbLastTxMs     = 0;
static volatile bool      hyRbStockValid   = false;
static uint8_t            hyRbStock[8]     = {};

static inline uint8_t hyRbSanitizeMode(uint8_t m) { return m <= 1u ? m : 0u; }

static void hyRearBeltLoad() {
  Preferences p;
  if (!p.begin(HY_RB_NVS_NS, true)) return;
  const bool on = p.getBool(HY_RB_KEY_ON, false);
  const uint8_t mode = hyRbSanitizeMode(p.getUChar(HY_RB_KEY_MODE, 0u));
  p.end();
  portENTER_CRITICAL(&hyRbMux);
  hyRbEnabled = on;
  hyRbMode = mode;
  portEXIT_CRITICAL(&hyRbMux);
  hyRbArmedMs = (uint32_t)millis();
}

static bool hyRearBeltPersist() {
  bool on; uint8_t mode;
  portENTER_CRITICAL(&hyRbMux);
  on = hyRbEnabled; mode = hyRbMode;
  portEXIT_CRITICAL(&hyRbMux);
  Preferences p;
  if (!p.begin(HY_RB_NVS_NS, false)) return false;
  const size_t okOn = p.putBool(HY_RB_KEY_ON, on);
  const size_t okMode = p.putUChar(HY_RB_KEY_MODE, mode);
  p.end();
  return okOn > 0 && okMode > 0;
}

static bool hyRearBeltSetEnabled(bool on) {
  if (activeProfileIsYl()) return false;
  bool prev;
  portENTER_CRITICAL(&hyRbMux);
  prev = hyRbEnabled; hyRbEnabled = on;
  portEXIT_CRITICAL(&hyRbMux);
  if (hyRearBeltPersist()) {
    if (on) {
      hyRbArmedMs = (uint32_t)millis();
      hyRbLastTxMs = 0;
    }
    return true;
  }
  portENTER_CRITICAL(&hyRbMux); hyRbEnabled = prev; portEXIT_CRITICAL(&hyRbMux);
  return false;
}

static bool hyRearBeltSetMode(uint8_t mode) {
  mode = hyRbSanitizeMode(mode);
  uint8_t prev;
  portENTER_CRITICAL(&hyRbMux);
  prev = hyRbMode; hyRbMode = mode;
  portEXIT_CRITICAL(&hyRbMux);
  if (hyRearBeltPersist()) return true;
  portENTER_CRITICAL(&hyRbMux); hyRbMode = prev; portEXIT_CRITICAL(&hyRbMux);
  return false;
}

// 在屏障锁内基于最新原厂 mux0 帧合成：仅把 ON(2) 的占用位改 OFF(1)。
// 返回是否真的有字段被改写（无字段需改则返回 false，实现已达标跳过）。
static bool hyRearBeltComposeLocked(uint8_t *out, uint8_t mode) {
  if (!hyRbStockValid) return false;
  memcpy(out, hyRbStock, 8);
  if ((out[0] & 0x03u) != 0u) return false; // 仅 mux0

  // 仅改占用位；不碰前排安全带扣 (bit48)，避免误改原厂扣具状态。
  static const int occBits[4] = {
    HY_RB_RL_OCC, HY_RB_RC_OCC, HY_RB_RR_OCC, HY_RB_FR_OCC
  };
  const int count = (mode == 0u) ? 3 : 4;
  bool changed = false;
  for (int i = 0; i < count; i++) {
    const uint8_t v = (uint8_t)readBitsLE(out, occBits[i], 2);
    if (v == HY_RB_SW_ON) {
      writeBitsLE(out, occBits[i], 2, (uint32_t)HY_RB_SW_OFF);
      changed = true;
    }
  }
  return changed;
}

struct HyRearBeltTxContext {
  uint8_t data[8];
  uint8_t mode;
};

static bool hyRearBeltValidateNativeA(struct CanFrame *out, void *arg) {
  HyRearBeltTxContext &ctx = *(HyRearBeltTxContext *)arg;
  const uint32_t now = (uint32_t)millis();
  if (!out) return false;
  // 0x331 抢占最高优先级 / 2s 错峰期间让出屏障
  if (P4_TLSSC_NR_PRIORITY_YIELD(now)) return false;
  if (canTxAdministrativeHold || !nativeAReady) return false;
  uint8_t composed[8] = {};
  portENTER_CRITICAL(&hyRbMux);
  const bool ok = hyRearBeltComposeLocked(composed, ctx.mode);
  portEXIT_CRITICAL(&hyRbMux);
  if (!ok) return false;
  out->bus = P4_BODY;
  out->can_id = HY_RB_ID;
  out->can_dlc = HY_RB_DLC;
  memcpy(out->data, composed, 8);
  memcpy(ctx.data, composed, 8);
  return true;
}

static void hyRearBeltObserve(uint8_t bus, uint32_t id, uint8_t dlc, const uint8_t *data) {
  if (bus != P4_BODY || id != HY_RB_ID || dlc < HY_RB_DLC || !data) return;
  if ((data[0] & 0x03u) != 0u) return; // 绝不碰 MUX1

  const uint32_t now = (uint32_t)millis();
  portENTER_CRITICAL(&hyRbMux);
  hyRbRx++;
  memcpy(hyRbStock, data, 8);
  hyRbStockValid = true;
  const bool enabled = hyRbEnabled;
  const uint8_t mode = hyRbMode;
  const uint32_t armed = hyRbArmedMs;
  const uint32_t lastTx = hyRbLastTxMs;
  portEXIT_CRITICAL(&hyRbMux);

  if (!enabled || armed == 0u) return;
  if ((uint32_t)(now - armed) > HY_RB_WINDOW_MS) return;
  if (lastTx != 0u && (uint32_t)(now - lastTx) < HY_RB_COOLDOWN_MS) return;
  if (P4_TLSSC_NR_PRIORITY_YIELD(now)) return;

  const uint32_t epoch = canTxEpochSnapshot();
  if (epoch == 0u) return;
  HyRearBeltTxContext ctx = {};
  ctx.mode = mode;
  struct CanFrame out = {};
  esp_err_t err = ESP_FAIL;
  const bool attempted = canTxNativeASendValidated(&out, epoch, hyRearBeltValidateNativeA, &ctx, err);
  if (attempted && err == ESP_OK) {
    hyRbTxOk++;
    hyRbLastTxMs = now;
  } else if (attempted) {
    hyRbTxFail++;
    hyRbLastTxMs = now; // 失败也冷却，避免短时反复打总线
  } else {
    hyRbTxSkip++;
  }
}

static String hyRearBeltStatusJson() {
  const uint32_t now = (uint32_t)millis();
  uint32_t left = 0;
  if (hyRbArmedMs != 0u && (uint32_t)(now - hyRbArmedMs) <= HY_RB_WINDOW_MS)
    left = (HY_RB_WINDOW_MS - (uint32_t)(now - hyRbArmedMs)) / 1000u;
  String j = "{";
  j += "\"enabled\":"; j += hyRbEnabled ? "true" : "false";
  j += ",\"mode\":";    j += String((unsigned)hyRbMode);
  j += ",\"supported\":"; j += activeProfileIsYl() ? "false" : "true";
  j += ",\"bus\":\"P4_BODY\",\"id\":962,\"mux\":0";
  j += ",\"rx\":";      j += String((unsigned long)hyRbRx);
  j += ",\"txOk\":";    j += String((unsigned long)hyRbTxOk);
  j += ",\"txFail\":";  j += String((unsigned long)hyRbTxFail);
  j += ",\"txSkip\":";  j += String((unsigned long)hyRbTxSkip);
  j += ",\"windowLeft\":"; j += String((unsigned long)left);
  j += "}";
  return j;
}
