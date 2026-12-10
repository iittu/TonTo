# UV-K10 Pro · F4HWN v7.0 移植

面向带 GPS、短波的泉盛 UV-K10 Pro。当前交付是可以离线重建的实验固件，尚待原厂机串口备份、首刷和回退验证。

- [工程架构、板级连接与片内/片外地址图](docs/architecture.md)
- [从备份、编译和刷写到验收、救砖与发布的操作流程](docs/operations.md)
- [第一阶段验证记录与未决问题](docs/phase1.md)

常驻程序继承 f0c 的 K10 板级适配和 F4HWN Fusion v7.0.0。主界面、菜单、App 调度和 K10 GNSS/Si4732 驱动沿用其实现。本版本关闭多启动以保护 0x045000 的原厂图，禁用原厂协议的通用物理写命令，保留常规物理读取和 App 安装通路。SystemInfo 按 K10 的 120 KiB 应用窗显示占用；外置器件容量显示 UNPROBED，等待本机识别。

## 构建

从仓库根目录运行。原生工具链使用 Arm GNU Toolchain 13.3.Rel1（arm-none-eabi），另需 CMake ≥3.22、Ninja、Python 3 和 Bash。本次 macOS 工作区已将工具链放入忽略目录，可直接设置：

    export PATH="$PWD/local/toolchains/arm-gnu-toolchain-13.3.rel1-darwin-arm64-arm-none-eabi/bin:$PATH"

    cmake --preset K10
    cmake --build --preset K10
    (
        set -e
        mkdir -p build/Apps-K10
        for app in sysinfo siradio fm; do
            (cd "App/apps/$app" && APP_EXTRA_CFLAGS=-DAPP_K10 bash build.sh)
            cp "App/apps/$app"/*.app build/Apps-K10/
        done
        python3 tools/check_k10_build.py
    )

主镜像输出到 `build/K10/f4hwn.k10.bin`。上游 Docker 构建入口为 `./compile-firmware.sh K10` 和 `APP_TARGET=k10 ./compile-app.sh sysinfo siradio fm`。首批只交付已检查的三个 App，FlashMap 仍含 K1 的地址常量，其余 App 需逐个审核板型假设。固件内有编译时间，复现某次二进制须固定源码、工具链、构建时间和环境。

## 来源与发布

根目录是独立 Git 仓库。固件源树取自 f0c 的不可变提交，保留许可证、依赖声明和 NOTICE。上游非构建用归档、预编译原厂包、M5 工具和网页服务未导入。原版 K1 的参照构建位于本机 `local/reference-builds/K1-Fusion-v7.0.0/`。所有设备资料与官网二进制集中在忽略目录 `local/`。公开仓库和刷机页面安排在实机验收后的发布阶段。
