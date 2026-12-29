# NOTICE / 修改声明

本仓库（`P4can-noreboot-plus-huangye`）是下列上游项目的**修改版（衍生作品）**，依据 **GNU General Public License v3.0** 第 5 条发布，并保留上游全部版权与许可声明。

## 上游项目

- **直接上游**：[VictorHall6055/P4can-universal-noreboot-plus](https://github.com/VictorHall6055/P4can-universal-noreboot-plus) `3.35.3.10`
  - 上游作者：**一缕微光、LP_YL、XBmod、Frizull、3dfx、SupXL**
- **上游所基于的项目**：
  - [CARyanChan/P4can-universal-noreboot](https://github.com/CARyanChan/P4can-universal-noreboot)（`v3.35.3-norestart2`）
  - [i520e3e4/p4can-unlock-more](https://github.com/i520e3e4/p4can-unlock-more)
  - [06066060606060/P4can-universal-unlock](https://github.com/06066060606060/P4can-universal-unlock)（GPL-3.0）

## 修改者

- **Huang（huangye）** — GitHub [@fushanhuang](https://github.com/fushanhuang)
- 改版仓库：https://github.com/fushanhuang/P4can-noreboot-plus-huangye
- 修改时间：2026-12-28 起（版本 `hy-v24` → `hy-v29`）

## 修改内容概要

详见 [CHANGELOG.md](CHANGELOG.md) 与 [README.md](README.md)。主要包括：

1. 回植并重写 3.35.3.11 / 3.35.3.12 的防重启与面板、灯光、SmartShift、召唤距离观测等行为（`tlssc_norestart.h` 等）。
2. 新增后排安全带免提醒（0x3C2 MUX0 占用位单发，`hy_rear_belt.h`）。
3. 新增自动关闭热点、频闪半周期/模式配置与防忘关保护（`hy_wifi_auto_off.h`、`hy_strobe_config.h`、`hy_strobe_guard.h`）。
4. 新增 `p4can.gear-shift.control.v1` 控制权限诊断与召唤距离只读观测（`hy_gear_control_v1.h`、`hy_summon_range.h`）。
5. 冷启动极早 0x331 秒注入与 NVS 持久缓存（`tlssc_norestart.h` 的 `hy-v28` 改动）。
6. 中文/英文面板「关于」页署名改为改版作者 Huang，仓库地址指向本仓库；新增版本文档。

## 许可

本项目整体（含修改部分）以 **GPL-3.0** 发布，全文见 [LICENSE](LICENSE)。再分发衍生作品时请保留本文件、上游署名与相同许可。
