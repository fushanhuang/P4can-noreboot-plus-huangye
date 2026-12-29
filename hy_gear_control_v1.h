#pragma once

// 3.35.3.12 新版 SmartShift 控制权限与诊断层（p4can.gear-shift.control.v1 / gearShiftV1）。
// 基于 3.35.3.10 已开源的 albert_gear 控制器状态快照做等价暴露，不新增车控帧。
#include <stdint.h>

static inline String hyGearControlV1Json() {
  albert_gear::Config cfg{};
  albert_gear::StatusSnapshot st{};
  bool nvsErr = false;
  uint32_t rev = 0u;
  gearShiftSnapshot(cfg, st, nvsErr, rev);

  const uint32_t now = millis();
  const bool profileSupported = vehicleProfileTopologyValid(activeVehicleProfile, activeVehicleTopology);
  const bool protocolVerified = st.activeProtocol != 0u;
  const bool vehicleBehaviorVerified = st.template678Ready || st.template229Ready;
  const bool displayOnly = !cfg.enabled || !profileSupported || !protocolVerified;
  const bool executionEnabled = cfg.enabled && profileSupported && protocolVerified &&
                                p4CanAllRunning();
  const uint8_t brakeRule = cfg.brakeSafetyBypassEnabled ? 0u
      : (cfg.scrollBrakeAuthorizationEnabled ? 2u : 1u);
  const bool brakeRequired = !cfg.brakeSafetyBypassEnabled &&
                             (cfg.steeringEnabled || cfg.scrollEnabled || cfg.obstacleEnabled);

  String json;
  JsonWriterArduino jw(json);
  jw.beginObject("gearShiftV1");
  jw.string("schema", "p4can.gear-shift.control.v1");
  jw.boolean("executionEnabled", executionEnabled);
  jw.boolean("displayOnly", displayOnly);
  jw.boolean("controlPermission", executionEnabled);
  jw.boolean("profileSupported", profileSupported);
  jw.boolean("brakeRequired", brakeRequired);
  jw.u32("brakeRule", brakeRule);
  jw.boolean("protocolVerified", protocolVerified);
  jw.boolean("vehicleBehaviorVerified", vehicleBehaviorVerified);
  jw.u32("configuredProtocol", cfg.protocolMode);
  jw.u32("protocol", st.activeProtocol);
  jw.u32("nowMs", now);
  jw.u32("serviceCount", rev);
  jw.boolean("configReadOk", !nvsErr);
  jw.boolean("configWriteOk", !nvsErr);
  jw.u32("epochShifts", st.shiftCountInBrake);
  const char *fromGear = "-";
  if (st.currentGear == albert_gear::GearCode::Park) fromGear = "P";
  else if (st.currentGear == albert_gear::GearCode::Reverse) fromGear = "R";
  else if (st.currentGear == albert_gear::GearCode::Neutral) fromGear = "N";
  else if (st.currentGear == albert_gear::GearCode::Drive) fromGear = "D";
  jw.string("fromGear", fromGear);
  jw.u32("shiftLimit", cfg.shiftLimitPerBrake);
  jw.u32("sameGearIgnored",
         (uint32_t)st.echo678SuppressedCount + (uint32_t)st.echo229SuppressedCount);
  jw.finish();
  return json;
}
