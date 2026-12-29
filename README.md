# P4can-noreboot-plus-huangye

> 面向 **微雪 ESP32-P4-WIFI6-DB（ESP32-P4 + ESP32-C5）** 的三路 CAN 特斯拉改版固件 · 中文面板
> **改版作者 / Maintainer：Huang（huangye）** · GitHub [@fushanhuang](https://github.com/fushanhuang)
> 基于 [VictorHall6055/P4can-universal-noreboot-plus](https://github.com/VictorHall6055/P4can-universal-noreboot-plus) `3.35.3.10` 修改（上游作者：一缕微光、LP_YL、XBmod、Frizull、3dfx、SupXL）

- 仓库：https://github.com/fushanhuang/P4can-noreboot-plus-huangye
- 当前版本：`3.35.3.10+hy-v29-huangye`（Git 标签 `hy-v29`）
- 许可：GPL-3.0（见 [LICENSE](LICENSE)、[NOTICE.md](NOTICE.md)）
- 上游原始说明：[docs/upstream/README.zh-CN.md](docs/upstream/README.zh-CN.md)（中文）、[docs/upstream/README.en.md](docs/upstream/README.en.md)（英文）、[docs/upstream/CHANGELOG.md](docs/upstream/CHANGELOG.md)

## 硬件与接线

主控：微雪 ESP32-P4-WIFI6-DB（ESP32-P4 rev v3.x + ESP32-C5，ESP-Hosted over SDIO，Wi-Fi 6 双频，32 MB Flash + PSRAM）。当前发布与验证的构建目标为 **C5 + 中文面板**。

| X179 线束 | 模块通道 | 角色 | P4 GPIO（TX / RX，见 `pin_config.h`） |
|---|---|---|---|
| 9 / 10 | can0 / TWAI0 | BODY | 20 / 21 |
| 13 / 14 | can1 / TWAI1 | CHASSIS | 50 / 49 |
| 2 / 3 | can2 / TWAI2 | PARTY | 26 / 27 |

偶数针脚 = H，奇数针脚 = L。`0x331`、方向盘扭矩、AP/DAS 状态均在 CHASSIS（can1）。

## 版本号与交付文件

版本号沿用改版线自己的编号：**`hy-vNN`**；固件版本串为 `3.35.3.10+hy-vNN-huangye`，Git 标签为 `hy-vNN`，交付文件名 `hy-vNN-huangye.zh-CN.*`。

当前版本 `hy-v29-huangye`（`firmware/` 目录）：

| 文件 | 用途 | 大小 | SHA-256 |
|---|---|---|---|
| `hy-v29-huangye.zh-CN.FULLFLASH.merged.bin` | 32 MB 整片镜像，USB 串口从 `0x0` 整片刷（清 NVS） | 33,554,432 B | `057ab709ec7871e26708440835c7881becfc30668b6a7c6bdb2eef7e6075440c` |
| `hy-v29-huangye.zh-CN.OTA.bin` | app 分区镜像，面板 OTA 上传或串口写 `0x10000`（保留 NVS） | 1,647,520 B | `12af4e05d95d53c93edc16f9a68e39ac0e799f0ce103492ee06835697ad7a4c6` |

刷入后可在三处读到一致的版本串：启动串口横幅、面板「关于」页、`/api/system/stats?section=system` 的 `fwVersion`。

## 刷机与 NVS 说明（重要）

```bash
# 整片刷（清 NVS / 接近恢复出厂，换板或需要干净基线时用）
python -m esptool --chip esp32p4 -p COMx --baud 921600 write_flash 0x0 hy-v29-huangye.zh-CN.FULLFLASH.merged.bin

# 只写 app 分区（推荐日常升级，保留 NVS 开关与缓存）
python -m esptool --chip esp32p4 -p COMx --baud 921600 write_flash 0x10000 hy-v29-huangye.zh-CN.OTA.bin
```

- 面板「设置 → 固件更新」上传 `.OTA.bin`。**不要**把 `FULLFLASH.merged.bin` 当 OTA 上传。
- NVS（`0x9000` 起）保存所有功能开关、WiFi/频闪/安全带/热点配置，以及 `tlsscnr` 命名空间中的 0x331 补丁帧缓存（`tlssNrFrame`）。
- **整片刷会清空 NVS**：开关回默认、`tlssNrFrame` 缓存丢失，下一轮冷启动的极早秒注入（`earlyFired`）不会触发；当车机广播 0x331 被固件读到后会立即回写 NVS，之后冷启动早窗自动恢复。若要保持 hy-v28+ 的冷启动早窗效果，日常升级请用 OTA / `0x10000` 写法。

## 改版内容（相对上游 3.35.3.10，hy-v24 → hy-v29）

完整记录见 [CHANGELOG.md](CHANGELOG.md)。

- **hy-v24**：回植 3.35.3.11 冷启动防重启——`RTC_NOINIT_ATTR` 快缓存（magic+CRC）、P 档最高优先级、毫秒级秒注入、2 s bootStagger；移除 6 s 静默重开窗。新增 `hy_rear_belt.h`：0x3C2 MUX0 后排安全带占用位（bit52/54/56/58）事件边界单发，走共享 `canTxNativeASendValidated()` 屏障，不碰 MUX1。
- **hy-v25**：`0x249` 精确 4 字节 echo + 120 ms 窗口与爆闪单拉撤防门控；自动关闭热点（`hy_wifi_auto_off.h`）；副驾座椅记忆开关提交竞态修复；中文面板新增安全带/热点控件。
- **hy-v26**：频闪半周期 40–250 ms 可调（默认 70 ms，爆闪与喇叭联动共用、掉电保存）、`strobeMode`；AP 激活推远光常亮不误进爆闪。
- **hy-v27**：防忘关频闪状态机（3 min 兜底撤销）；0x3C2 MUX1 模板与 0x2E1 喇叭只读观测；`p4can.gear-shift.control.v1` 控制权限诊断；召唤距离只读观测（0x309/0x3DB/0x3DC）。
- **hy-v28**：冷启动极早秒注入——彻底断电后 RTC 不保留，只认 NVS 的 0x331 缓存；去掉 setup 前的 `delay(300)`/`delay(100)`、`p4NetworkPrepare()` 后移、`tlssNrLoad()` 提前；仅装 CAN B 即进入 `tlssNrEarlyBootWindow()`（≤1200 ms 轮询 TWAI RX 队列等车端首帧 → `canTxMarkFresh(VH)` → 50 ms 间隔最多直发 12 帧缓存 0x331，避免无 ACK 盲发）；状态新增 `earlyFired`/`earlyMs`；面板入口「副驾座椅记忆」改名「座椅 / 安全带」。
- **hy-v29**：开源首发，面板英文/中文「关于」页署名改为改版作者 Huang，仓库指向本仓库；版本串与交付文件名加入 `huangye` 标识；功能与 hy-v28 相同。

### 新增/改动 HTTP API

- `/api/rear-belt/status`、`/api/rear-belt/set`
- `/api/wifi/auto-off`
- `/api/lighting/update`、`/api/lighting/stats`（`strobeHalfMs`、`strobeMode`）、`/api/lighting/strobe-guard`
- `/api/gear-shift/control`
- `/api/summon-range/stats`、`/api/summon-range/update`

## 目录结构

| 路径 | 说明 |
|---|---|
| `hy-victor-fullport.ino` 及根目录 `*.h`/`*.c` | 固件源码（Arduino / ESP-IDF，三路 TWAI、CAN 调度、防重启、Web API） |
| `zh-CN/dashboard_source.zh-CN.html`、`dashboard_source.html` | 中文 / 英文面板源（改完由脚本压成 `index_html.h`） |
| `lighting/`、`automatic_shift/`、`src/`、`vendor/`、`third_party/`、`fonts/`、`assets/` | 上游功能模块与资源 |
| `tools/` | 构建辅助脚本（`prepare_chinese_build.py`、`build_dashboard.py` 等） |
| `tests/` | 主机侧 Python 自测脚本（不依赖硬件，逐个 `python tests/test_xxx.py` 运行） |
| `firmware/` | 发布固件（FULLFLASH + OTA） |
| `docs/upstream/` | 上游原始 README 与 CHANGELOG（溯源用） |

## 编译

要求：Arduino CLI、esp32 core **3.3.12**（P4 postv3）与上游文档所述 P4/C5 构建依赖（见 [docs/upstream/README.zh-CN.md](docs/upstream/README.zh-CN.md)）。

```bash
# 1) 生成隔离 sketch，并把中文面板打进 index_html.h
python tools/prepare_chinese_build.py \
  --project . \
  --destination build_check/work_zh \
  --output-root build_check

# 2) 编译（sketch 为第一步打印出的目录）
arduino-cli compile \
  --fqbn "esp32:esp32:esp32p4:ChipVariant=postv3,FlashSize=32M,PartitionScheme=app5M_fat24M_32MB,PSRAM=enabled,USBMode=hwcdc,CDCOnBoot=cdc,FlashMode=qio" \
  --build-path build_check/build \
  --output-dir build_check/out \
  build_check/work_zh/<zh-CN-xxxx>/hy-victor-fullport
```

产物：`build_check/out/hy-victor-fullport.ino.bin`（即 `*.OTA.bin`）与 `hy-victor-fullport.ino.merged.bin`（即 32 MB `*.FULLFLASH.merged.bin`）。发布前用 `python tests/test_*.py` 与串口/面板检查版本串、内嵌面板。

> **Windows 编译踩坑**：若工具链数据目录路径过深/过长，会报 `bits/c++config.h: No such file or directory`。把 arduino-cli 的 `data`/工具链目录放到短路径（例如 `subst S: <tools 目录>`，并在 `arduino-cli.yaml` 里用 `S:/...` 路径）即可正常编译。

## 已知限制

- `/api/summon-range/*` 为**只读观测**：不改距离帧、不发 GPS 心跳（闭源 3.35.3.12 的位域未公开，盲写有伤车风险）。
- 冷启动早窗依赖 NVS 缓存，彻底清空 NVS 后需一次正常上电学习 0x331 才恢复。
- 本仓库只发布并验证 C5 中文构建；C6 或其它平台未在此线发布。
- 不同车型/年款/固件版本的 CAN 行为可能不同，请先在隔离总线台架或封闭场地验证。

## 安全声明与许可

- 本固件为个人车辆上的实验性工具，会改写车辆 CAN 总线帧；**仅限封闭场地/自有车辆研究测试**，上路使用请遵守当地法律法规，因使用产生的任何后果由使用者自行承担。
- 与 Tesla、VictorHall6055 及上游作者无隶属或背书关系。
- 本项目（含修改部分）以 **GPL-3.0** 发布；上游版权与署名保留，详见 [LICENSE](LICENSE) 与 [NOTICE.md](NOTICE.md)。
- 致谢上游作者：**一缕微光、LP_YL、XBmod、Frizull、3dfx、SupXL**，以及 CARyanChan、i520e3e4、06066060606060 等开源作者。
