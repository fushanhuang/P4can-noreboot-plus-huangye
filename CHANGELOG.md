# CHANGELOG（huangye 改版）

本文件只记录 huangye 改版线（`hy-v24` 起，基于 VictorHall6055/P4can-universal-noreboot-plus `3.35.3.10`）。
上游 `3.35.3.10` 及更早的历史见 [docs/upstream/CHANGELOG.md](docs/upstream/CHANGELOG.md)。

版本号规则：版本串 `3.35.3.10+hy-vNN-huangye`，Git 标签 `hy-vNN`，交付文件名 `hy-vNN-huangye.zh-CN.*`。

## hy-v29-huangye（2026-12-29）

- 开源首发：面板「关于」页署名改为改版作者 **Huang（huangye）**，开源仓库指向本仓库；保留上游署名（一缕微光、LP_YL、XBmod、Frizull、3dfx、SupXL）与 GPL-3.0 许可。
- 版本串与交付文件名加入 `huangye` 标识（`3.35.3.10+hy-v29-huangye`）。
- 新增 README / NOTICE / CHANGELOG 开源文档；功能与 hy-v28 相同（无行为改动）。

## hy-v28（2026-12-29）冷启动极早秒注入

针对「开门上车（车机与手套箱 USB 同时上电、模块彻底冷启动）仍重启 2 次」：

- 修正 RTC 依赖：彻底断电后 `RTC_NOINIT_ATTR` 不保留，秒注入只认 NVS 的 `tlssNrFrame`。
- 去掉 setup 前的 `delay(300)` / `delay(100)`，`p4NetworkPrepare()` 后移到 WiFi 启动前。
- `tlssNrLoad()` 从 20+ 项配置加载中提前到 NVS/profile 就绪后立即执行。
- 仅装 CAN B（CHASSIS）即进入 `tlssNrEarlyBootWindow()`：≤1200 ms 轮询 TWAI RX 队列等车端首帧，证明总线有活跃节点后 `canTxMarkFresh(CAN_TX_FRESH_VH)`，以 50 ms 间隔最多直发 12 帧缓存的 0x331（避免无 ACK 盲发抬高 TEC）；后续安装循环跳过已装 CAN B。
- 状态字段新增 `earlyFired` / `earlyMs`。
- 面板入口「副驾座椅记忆」改名「座椅 / 安全带」，中文/英文面板文案与灯光页指引同步。

## hy-v27（2026-12-28）中文最终版

- `hy_strobe_guard.h`：防忘关频闪状态机（`strobeManualActive`，3 min 兜底撤销 + 手动 release off）；0x3C2 MUX1 模板与 0x2E1 喇叭只读观测（`mux1TemplateReady` / `high3c2Tx` / `highSource`）。
- `hy_gear_control_v1.h`：`p4can.gear-shift.control.v1` 控制权限诊断（`gearShiftV1`）。
- `hy_summon_range.h`：召唤距离观测（`/api/summon-range/stats|update`，`sruOn` / `goalM`，只读观测 0x309 / 0x3DB / 0x3DC；不改距离帧、不发 GPS 心跳）。
- 中英文面板新增「召唤距离观测（只读）」控件。

## hy-v26（2026-12-28）

- 回植 3.35.3.12 灯光组第一批：频闪半周期 40–250 ms 可调（默认 70 ms，爆闪与喇叭联动共用、掉电保存）+ `/api/lighting/update|stats` 的 `strobeHalfMs` / `strobeMode`。
- AP 激活时推远光常亮、不误进爆闪手势。

## hy-v25（2026-12-28）中文版

- 回植 3.35.3.11 其余适用项：`0x249` 精确 4 字节 echo + 120 ms 窗口与爆闪单拉撤防门控。
- 自动关闭热点：`hy_wifi_auto_off.h`（`/api/wifi/auto-off`，`autoOffMin` 1–1440 分钟）。
- 副驾座椅记忆开关提交竞态修复，删除「选项 B」文案。
- 中文面板新增后排安全带免提醒、自动关闭热点控件。

## hy-v24（2026-12-28）

- 回植 3.35.3.11 冷启动防重启：`RTC_NOINIT_ATTR` 快缓存（magic+CRC）、P 档最高优先级、毫秒级秒注入、2 s bootStagger 错峰；诊断 `parkPriority` / `rtcHits` / `bootStagger`。
- 移除 `TLSS_NR_IDLE_REARM_MS` 静默重开窗（避免休眠边界重新激活 0x331 注入）。
- 新增 `hy_rear_belt.h`：0x3C2 MUX0（`data[0]&3==0`）后排安全带占用位（bit52/54/56/58）事件边界单发，走共享 `canTxNativeASendValidated()` 屏障，不碰 MUX1；`/api/rear-belt/status|set`。
