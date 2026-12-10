# K10 Pro 中英文界面验收包

适用机型为 UV-K10 Pro GPS＋短波版。固件包含 Dondji 使用的文泉驿宋体 9pt 汉字子集，按原字形显示。在「显示 → 语言」或「Display → Lang」选择中文或 English，按 MENU 保存；主界面、菜单和三个应用共用这项设置。菜单同时显示上一项、当前项、下一项，三角标记指向当前项。双守主屏保留 FM、SQL、L/M/H、W/N 等紧凑标识。APRS 呼号与消息继续使用原有协议字符。

## 安装和验收

1. 解压后在 K10 的 DFU 模式选主镜像 `f4hwn.k10.bin`。英文使用 F4HWN 的常规绘制路径。
2. 正常模式先将随包的 `K10Font.app` 安装到槽 45（物理地址 `0x1FC000–0x1FDFFF`），按原有槽位分别更新 `apps/SystemInfo.app`、`apps/SWRadio.app`、`apps/BroadcastFM.app`。内置 APRS 随主固件更新。
3. 从主屏打开菜单，观察选中项和前后两项。长按 6 进入应用列表。依次打开系统信息、短波收音、调频广播。短波按 3 切换解调，MENU 选择带宽或步进，方向键调整。
4. APRS 已设本机呼号后，按 4 进入消息页，输入目标呼号（可带 SSID），按 MENU 继续。正文最多 67 个协议字符。正文每行 18 字符，同屏三行，再继续输入时按整行滚动；EXIT 取消，正文页的 MENU 发送。只验显示时用 EXIT 退出。

## 复现构建

使用 Arm GNU Toolchain 13.3.Rel1，在仓库根目录执行。App 包装脚本需要 Docker。

```sh
cmake --preset K10-ZH
cmake --build --preset K10-ZH
APP_TARGET=k10 APP_LANG=zh_CN ./compile-app.sh sysinfo siradio fm
python3 tools/check_k10_build.py --build-dir build/K10-ZH
```

字形子集已随源码保存。更新界面词汇时使用 `python3 tools/k10_zh_font.py <Dondji检出目录>` 重新提取。当前使用 Dondji 提交 `c80bea0ec52303c565070922a9db85bac2e8e5d1`。包内 `font-NOTICE.txt` 记录字库来源，`verification.json` 给出本次产物大小及 SHA-256。
