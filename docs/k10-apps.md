# 通透 K10 Pro App 目录 / K10 Pro app catalogue

以 F4HWN v7.0 的发布目录、随源码提供的示例和 UV Studio 社区目录为范围。网页分别标注已上机、已编译待上机、待移植。作者提交的固件版本、源码入口和原始文件指纹保存在 [社区清单](community-apps.json)。该指纹用于识别上游版本；网页显示各个 K10 构建产物自己的 SHA-256。

The [F4HWN v7.0 archive](https://github.com/armel/uv-k1-k5v3-firmware-custom/tree/main/archive/apps/v7.0.0) contains 49 official apps. The community snapshot contains 44 submissions. HF Receiver (AM) uses the built-in K10 Si4732. The FLEX RX build comes from the author’s published development branch and identifies itself as RX05, independently of the community binary version. This project also includes additional examples and the K10 shortwave receiver. Community submissions are indexed against the [UV Studio community snapshot](https://github.com/armel/fusion-community/blob/3fc6aa510ce8343a96286ade3999e4c7e6a39d6d/apps.json). Each imported source directory carries an UPSTREAM pointer and license. Binary-only submissions remain visible for tracking.

- SystemInfo、SW Radio、BroadcastFM 有本项目的实机操作记录。其他标为已编译的 App 经过链接、ABI、装载地址、代码与资源 CRC 检查。音频、射频、外接附件及应用之间的跳转仍需按 App 验收。
- K10 的模拟接收音频由驻留驱动采 PB1；PTT 是 PC13。K1 的手电筒寄存器操作不能照搬。K10 FlashMap 显示本机布局，MENU 可预览支持读取的 NOR 分区起始字节。
- 普通 App 使用 0–44 号槽，每槽 8 KiB；45 号槽留给中文字库。组合中勾选较多 App 时，剩余可用空间还取决于机器上已有的内容。USB CW 电键模式需要专用无源附件，使用期间 USB 数据连接会中断。
- 依赖 Beam 接口的 App 需要对应的主固件。扫描进度条与 Beam 接口合用超过 120 KiB 主固件窗口。
- The default preset keeps all v1.0.0 base features. Optional overlays share 45 general-purpose slots and do not consume one another's 4 KiB execution workspace. Existing unrelated slots are preserved during installation. A stock firmware ZIP is a separate recovery artifact.
