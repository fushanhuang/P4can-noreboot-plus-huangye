#pragma once
// ─────────────────────────────────────────────────────────────
// 自动关闭热点（3.35.3.11）—— /api/wifi/auto-off
// 通电后若超时无设备连接即关闭 Wi-Fi SoftAP（下次通电自动恢复），
// 全程不触碰 S3XY 蓝牙按键功能。
// ─────────────────────────────────────────────────────────────

#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>

#define HY_AO_NVS_NS      "features"
#define HY_AO_KEY_ON      "auto_off"
#define HY_AO_KEY_MIN     "auto_off_m"

static constexpr uint16_t HY_AO_MIN_LIMIT = 1440u;

static volatile bool     hyAoEnabled = false;
static volatile uint16_t hyAoMin = 10u;
static volatile uint32_t hyAoBootMs = 0;
static volatile bool     hyAoEverClient = false;
static volatile bool     hyAoClosed = false;
static volatile uint32_t hyAoLastCheckMs = 0;

static void hyWifiAutoOffLoad() {
  Preferences p;
  if (!p.begin(HY_AO_NVS_NS, true)) return;
  hyAoEnabled = p.getBool(HY_AO_KEY_ON, false);
  const uint16_t m = (uint16_t)p.getUInt(HY_AO_KEY_MIN, 10u);
  hyAoMin = (m >= 1u && m <= HY_AO_MIN_LIMIT) ? m : 10u;
  p.end();
  hyAoBootMs = (uint32_t)millis();
  hyAoEverClient = false;
  hyAoClosed = false;
  hyAoLastCheckMs = 0;
}

static bool hyWifiAutoOffSet(bool on, uint16_t minutes, const char *&err) {
  if (minutes < 1u || minutes > HY_AO_MIN_LIMIT) {
    err = "autoOffMin must be 1-1440";
    return false;
  }
  Preferences p;
  if (!p.begin(HY_AO_NVS_NS, false)) { err = "nvs-open-failed"; return false; }
  const size_t okOn = p.putBool(HY_AO_KEY_ON, on);
  const size_t okMin = p.putUInt(HY_AO_KEY_MIN, minutes);
  p.end();
  if (okOn == 0 || okMin == 0) { err = "nvs-write-failed"; return false; }
  hyAoEnabled = on;
  hyAoMin = minutes;
  hyAoBootMs = (uint32_t)millis();
  hyAoEverClient = false;
  hyAoClosed = false;
  err = "applied";
  return true;
}

static void hyWifiAutoOffLoop() {
  const uint32_t now = (uint32_t)millis();
  if (now - hyAoLastCheckMs < 1000u) return;
  hyAoLastCheckMs = now;
  if (!hyAoEnabled || hyAoClosed || hyAoBootMs == 0u) return;
  if (WiFi.softAPgetStationNum() > 0) {
    hyAoEverClient = true;
    return;
  }
  if (hyAoEverClient) return; // 本次上电已有设备连过，不再自动关闭
  const uint32_t limitMs = (uint32_t)hyAoMin * 60000u;
  if ((uint32_t)(now - hyAoBootMs) >= limitMs) {
    WiFi.softAPdisconnect(true);
    hyAoClosed = true;
  }
}

static String hyWifiAutoOffStatusJson() {
  const uint32_t now = (uint32_t)millis();
  uint32_t remain = 0;
  if (hyAoEnabled && !hyAoClosed && !hyAoEverClient && hyAoBootMs != 0u) {
    const uint32_t limitMs = (uint32_t)hyAoMin * 60000u;
    const uint32_t elapsed = (uint32_t)(now - hyAoBootMs);
    remain = elapsed < limitMs ? (limitMs - elapsed) / 1000u : 0u;
  }
  String j = "{";
  j += "\"autoOff\":"; j += hyAoEnabled ? "true" : "false";
  j += ",\"autoOffMin\":"; j += String((unsigned)hyAoMin);
  j += ",\"autoOffRemainingSec\":"; j += String((unsigned long)remain);
  j += ",\"closed\":"; j += hyAoClosed ? "true" : "false";
  j += "}";
  return j;
}
