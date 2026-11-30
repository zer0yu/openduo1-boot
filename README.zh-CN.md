# OpenDuo1 Boot（中文）

[English](README.md) · **简体中文**

Surface Duo 1（Epsilon / SM8150）的 boot-management 与 UEFI 集成仓库。

> ⚠️ **安全关键的实验软件。** 本仓库涉及的代码路径可以写 boot image。错误使用可能导致设备无法启动或用户数据丢失。除非你理解 rollback 路径并拥有自己设备验证过的 stock backup，否则不要刷写任何东西。

## 目标

提供 pre-OS boot menu 与 boot-image 集成，可启动：

- stock Android；
- OpenDuo1 Linux；
- Android Recovery；
- Qualcomm Bootloader/fastboot 路径。

当前开发设备上的目标行为是：开盖进入 OpenDuo1 boot menu / Linux 路径，合盖进入 stock Android。

## 当前状态

V2 hybrid `boot_a` install image 曾于 2026-11-24 在私有开发环境中安装并真机验证：fastbootd 写入、byte-for-byte readback 通过。这证明架构有真实设备证据，但并不代表已经适合普通用户。当前没有公开发布二进制 boot image；provenance、第三方 license notices、stock-derived content boundary 与 rollback 文档仍需 release-grade review。

## 硬性边界

- 不对分区、GPT、slot、vbmeta、dtbo、boot、recovery 做未授权写入；
- 开发期优先 RAM boot / non-persistent test；
- 永不 relock 修改过的 bootloader；
- 永不使用其他设备的 persist/calibration/modem/identity 数据；
- 不提交 stock images、BMR packages、私有备份、serial、IMEI 或 calibration 数据。

## License

项目原创部分 MIT；见 `LICENSE` 与 `LICENSE-DECISION.md`。WOA Project Mu、EDK II/edk2-msm、BootShim、SimpleInit 等上游组件保留其原始许可证。
