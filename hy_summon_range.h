#pragma once

// ─────────────────────────────────────────────────────────────
// 3.35.3.12 无限距离召唤配套（/api/summon-range/stats|update）
// 监听 CHASSIS CAN 0x309 / 0x3DB / 0x3DC 的车端距离与召唤状态，
// 并提供 sruOn / goalM 配置持久化与诊断。
//
// 安全边界：0x309/0x3DB/0x3DC 的距离字段位域未在开源 3.35.3.10 源码中
// 给出，且 3.35.3.12 为闭源 OTA，无法高置信度还原；因此本模块严格
// 只读观测，不改写任何距离帧、不注入 GPS 心跳帧（modified=0, hb=0），
// 避免臆造车控帧造成召唤误判或伤车。待实车抓包标定后再开启改写。
// ─────────────────────────────────────────────────────────────

#include <Arduino.h>
#include <Preferences.h>

#define HY_SR_NVS_NS     "features"
#define HY_SR_KEY_ON     "sru_on"
#define HY_SR_KEY_GOAL   "goal_m"

static constexpr uint16_t HY_SR_GOAL_MAX = 65535u;

static volatile bool     hySrOn = false;
static volatile uint16_t hySrGoalM = 0u;
static volatile uint32_t hySrCarMs = 0u;
static volatile uint32_t hySrGoalMs = 0u;
static volatile bool     hySrCarValid = false;
static volatile bool     hySrGoalValid = false;
static volatile uint32_t hySrRx309 = 0u;
static volatile uint32_t hySrRx3db = 0u;
static volatile uint32_t hySrRx3dc = 0u;
static volatile uint32_t hySrSkipped = 0u;

static void hySummonRangeLoad() {
  Preferences p;
  if (!p.begin(HY_SR_NVS_NS, true)) return;
  hySrOn = p.getBool(HY_SR_KEY_ON, false);
  hySrGoalM = (uint16_t)p.getUInt(HY_SR_KEY_GOAL, 0u);
  p.end();
}

// 仅写 NVS 与状态变量，不触碰任何 CAN TX 路径
static bool hySummonRangeSet(bool on, uint16_t goalM, const char *&err) {
  if (!p4CanOnline[P4_CHASSIS]) { err = "chassis-can-required"; return false; }
  Preferences p;
  if (!p.begin(HY_SR_NVS_NS, false)) { err = "save-failed"; return false; }
  const size_t okOn = p.putBool(HY_SR_KEY_ON, on);
  const size_t okGoal = p.putUInt(HY_SR_KEY_GOAL, goalM);
  p.end();
  if (okOn == 0 || okGoal == 0) { err = "save-failed"; return false; }
  hySrOn = on;
  hySrGoalM = goalM;
  err = "applied";
  return true;
}

// 在 CHASSIS CAN RX 分发中调用；仅统计，绝不改写
static inline void hySummonRangeObserve(uint8_t bus, uint32_t id,
                                        uint8_t dlc, uint32_t ms) {
  if (bus != P4_CHASSIS || dlc < 8u) return;
  const uint32_t stamp = ms ? ms : 1u;
  if (id == 0x309u) {
    hySrRx309++;
    hySrCarMs = stamp;
    hySrCarValid = true;
  } else if (id == 0x3DBu) {
    hySrRx3db++;
    hySrGoalMs = stamp;
    hySrGoalValid = true;
  } else if (id == 0x3DCu) {
    hySrRx3dc++;
    hySrGoalMs = stamp;
    hySrGoalValid = true;
  }
  if (hySrOn) hySrSkipped++; // 0x331 让位 / 只读模式跳过改写计数
}

static inline String hySummonRangeStatsJson() {
  const uint32_t now = millis();
  const uint32_t carAge = hySrCarMs ? (uint32_t)(now - hySrCarMs) : 0xFFFFFFFFu;
  const uint32_t goalAge = hySrGoalMs ? (uint32_t)(now - hySrGoalMs) : 0xFFFFFFFFu;
  String j = "{";
  j += "\"ok\":true";
  j += ",\"sruOn\":";   j += hySrOn ? "true" : "false";
  j += ",\"goalM\":";   j += String((unsigned)hySrGoalM);
  j += ",\"stockM\":";  j += String((unsigned)hySrGoalM);
  j += ",\"carValid\":";  j += (hySrCarValid && carAge < 3000u) ? "true" : "false";
  j += ",\"carAgeMs\":"; j += String((unsigned long)carAge);
  j += ",\"goalValid\":"; j += (hySrGoalValid && goalAge < 3000u) ? "true" : "false";
  j += ",\"goalAgeMs\":"; j += String((unsigned long)goalAge);
  j += ",\"rx309\":"; j += String((unsigned long)hySrRx309);
  j += ",\"rx3db\":"; j += String((unsigned long)hySrRx3db);
  j += ",\"rx3dc\":"; j += String((unsigned long)hySrRx3dc);
  j += ",\"modified\":0";
  j += ",\"hb\":0";
  j += ",\"skipped\":"; j += String((unsigned long)hySrSkipped);
  j += ",\"frameRewriteReady\":false";
  j += ",\"chassisCanRequired\":true";
  j += "}";
  return j;
}
