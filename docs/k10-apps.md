# 通透 K10 Pro App 目录 / K10 Pro app catalogue

网页列出仓库中可从源码构建的 K10 Pro 应用，分别标注已有实机记录和已编译待上机。每项链接指向用于对应构建的源码，网页也提供 K10 产物的 SHA-256。保留的社区应用及其上游版本记录在 [社区清单](community-apps.json)。

The web catalogue lists apps built from the repository’s K10 Pro sources. Each app links to its build source and has a SHA-256 digest for its K10 artifact. Each imported source directory carries an upstream pointer and license. HF Receiver (AM) uses the built-in K10 Si4732. The FLEX RX build comes from the author’s development branch and identifies itself as RX05.

| 来源 / Origin | 可选 / Selectable | 范围 / Scope |
| --- | ---: | --- |
| F4HWN v7.0 发布目录 | 49 | 按上游 .app 文件名逐一核对 |
| TonTo 和源码示例 | 4 | SW Radio、Handoff A、Handoff B、VFO Test |
| UV Studio 社区应用 | 26 | 含 TPMS 的五个地区与协议组合 |

- 网页默认勾选 0 个 App。整包默认包含主固件和中文字库。普通 App 使用 0–44 号槽，每槽 8 KiB。字库使用 45 号槽。可用 App 槽数取决于机器已有的内容。
- SystemInfo、SW Radio、BroadcastFM 有本项目的实机操作记录。其他标为已编译的 App 经过链接、ABI、装载地址、代码与资源 CRC 检查。音频、射频、外接附件及应用之间的跳转仍需按 App 验收。
- K10 的模拟接收音频由驻留驱动采 PB1，PTT 使用 PC13。K10 FlashMap 可查看本机布局，按 MENU 可预览支持读取的 NOR 分区起始字节。USB CW 电键模式需要专用无源附件，使用期间 USB 数据连接会中断。
- 依赖 Beam 接口的 App 需要对应的主固件。扫描进度条与 Beam 接口合用超过 120 KiB 主固件窗口。
