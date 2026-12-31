[English](README.md) | 简体中文

# TFT Firework

在 ESP32-S3 开发板屏幕上呈现一场实时夜空烟花秀。开机后，烟花自动从城市剪影上空升起，楼宇窗灯随连发节拍渐次亮起，湖面实时映出星光与火花。双击发射键可召唤火龙掠过夜空、于画面中央盘旋化粉，最终绽放金环与彩色烟花。

项目同时包含四款开发板的完整 PlatformIO 固件工程，以及可复用的 `TFTFireworks` 烟花渲染库。

## 核心特色

- **13 种烟花造型**：随机绽放球形、环形、垂柳、菊花、棕榈、双重、爱心、五角星、花朵、螺旋、瀑布、爆裂球与彗星，约三分之一采用彩虹配色。
- **动态夜景与火龙特效**：自带星空闪烁、流星群、动态城市窗灯与湖面波纹倒影；火龙沿轨迹游动并在中央盘旋，化为金粉后触发双段爆发。
- **内置中文设置菜单**：支持调节自动烟花、自动火龙、流星间隔、画面方向、FPS 显示等选项；仅将变更项写入 ESP32 NVS，断电可恢复。
- **多板适配与专属交互**：开箱支持 4 款 ESP32-S3 屏幕开发板；Waveshare 2.16 额外支持触控指尖漩涡、摇晃九连发与电量显示；T-Embed CC1101 支持 8 颗 WS2812 灯环联动、BQ27220 电量显示与菜单深度睡眠关机。

## 支持的开发板与选型

请按实际开发板型号与屏幕接口，选择 [platformio.ini](platformio.ini) 中对应的 PlatformIO 环境。两款 LilyGo T-Display-S3 使用不同的面板驱动与按键引脚，切勿混用。

| 开发板 | 屏幕与总线 | 硬件规格要点 | PlatformIO 环境 |
| --- | --- | --- | --- |
| LilyGo T-Display-S3（默认） | ST7789V，320 × 170，8 位并口 | 默认目标，按键 GPIO 0 / 14 | `lilygo-t-display-s3` |
| [LilyGo T-Display-S3 AMOLED](https://github.com/Xinyuan-LilyGO/T-Display-S3-AMOLED)（1.91 英寸非触控版） | RM67162，536 × 240，80 MHz QSPI | PSRAM，按键 GPIO 0 / 21 | `lilygo-t-display-s3-amoled` |
| [LilyGo T-Embed CC1101](https://wiki.lilygo.cc/products/t-embed-series/t-embed-cc1101/) | ST7789V，320 × 170，40 MHz SPI | 16 MB Flash / OPI PSRAM，旋钮编码器 + 侧键，8× WS2812，BQ27220 | `lilygo-t-embed-cc1101` |
| [Waveshare ESP32-S3-Touch-AMOLED-2.16](https://docs.waveshare.net/ESP32-S3-Touch-AMOLED-2.16/) | CO5300，480 × 480，80 MHz QSPI | 16 MB Flash / OPI PSRAM，触控 + QMI8658 + AXP2101 | `waveshare-esp32-s3-touch-amoled-2-16` |

> **T-Display-S3 AMOLED 烧录前务必核对硬件版本：**
> - 默认配置适用于 **V1.0**（GPIO 38 输出低电平以关闭绿色状态灯）。
> - 若为 **V2.0**（需 GPIO 38 输出高电平为屏幕供电），请在 `platformio.ini` 的 `[env:lilygo-t-display-s3-amoled]` → `build_flags` 下另加一行缩进的 `-DFW_AMOLED_V2`，保留其余参数不变。
> - **触控版 T-Display-S3 AMOLED 不适用当前配置**：其触摸中断占用 GPIO 21，与当前 DOWN 按键引脚冲突。

## 安装、编译与烧录

### 1. 准备环境

安装 Git 与 [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html)。如使用 VS Code，也可安装 **PlatformIO IDE** 扩展并在其内置终端中执行命令。

### 2. 获取代码

克隆仓库并进入包含 `platformio.ini` 的项目根目录（已有本地副本可直接跳过克隆）：

```sh
git clone https://github.com/xster555/TFT_Firework.git
cd TFT_Firework
pio --version
```

### 3. 连接开发板并编译烧录

用支持数据传输的 USB 线连接开发板，先运行 `pio device list` 确认串口号。随后**仅执行对应开发板的一组命令**（依次为编译、烧录、打开 115200 波特率串口监视器；若只验证编译，执行第一条即可）。

> 首次编译需要联网。PlatformIO 会自动拉取 `espressif32` 平台、Arduino 框架与 `bodmer/TFT_eSPI@^2.5.43`；仅 `lilygo-t-display-s3-amoled` 额外依赖上游同版本 `Arduino_GFX` v1.4.7（通过 `platformio.ini` 中的 GitHub Release ZIP 拉取）。屏幕引脚配置与中文菜单位图均已随仓库提供，无需手动修改库文件。

**LilyGo T-Display-S3（TFT，默认环境）**

```sh
pio run
pio run -t upload
pio device monitor -e lilygo-t-display-s3
```

**LilyGo T-Display-S3 AMOLED**

```sh
pio run -e lilygo-t-display-s3-amoled
pio run -e lilygo-t-display-s3-amoled -t upload
pio device monitor -e lilygo-t-display-s3-amoled
```

**LilyGo T-Embed CC1101**

```sh
pio run -e lilygo-t-embed-cc1101
pio run -e lilygo-t-embed-cc1101 -t upload
pio device monitor -e lilygo-t-embed-cc1101
```

**Waveshare ESP32-S3-Touch-AMOLED-2.16**

```sh
pio run -e waveshare-esp32-s3-touch-amoled-2-16
pio run -e waveshare-esp32-s3-touch-amoled-2-16 -t upload
pio device monitor -e waveshare-esp32-s3-touch-amoled-2-16
```

### 4. 首次运行验证

烧录重启后应能看到夜空背景、底部按键提示与自动升空的烟花。可按以下顺序快速验收：

1. 短按一次 **UP**：手动发射单发烟花（同时淡出提示栏）。
2. 快速双击 **UP**：召唤火龙掠空并盘旋爆发。
3. 复位开发板时请确保松开 **GPIO 0（BOOT）**，以免进入下载模式。

## 交互操作指南

### 表演模式

| 开发板 | UP（单发 / 火龙 / 清屏） | DOWN（九连发 / 彩虹扇） | 补充说明 |
| --- | --- | --- | --- |
| T-Display-S3 TFT | GPIO 0 | GPIO 14 | — |
| T-Display-S3 AMOLED | GPIO 0 | GPIO 21 | — |
| T-Embed CC1101 | 按下编码器（GPIO 0） | 独立侧键（GPIO 6） | 表演模式下忽略编码器旋转 |
| Waveshare 2.16 | BOOT（GPIO 0）或轻点/长按左半屏 | GPIO 18 或轻点右半屏 | 右半屏长按可触发指尖漩涡 |

通用动作规则：

- **短按 UP**：发射 1 枚随机烟花。若连续两次短按的松开间隔小于 **400 ms**，两枚烟花照常发射，并额外召唤火龙。
- **长按 UP（约 900 ms）**：清空当前天空中的所有烟花、火龙与队列，自动表演计时器保持有效。
- **短按 DOWN**：排队连发 **9 枚**烟花。
- **长按实体 DOWN 键约 900 ms（彩虹扇）**：七枚烟花从湖岸中央呈扇形升空，三对彩环从两侧向内依次绽放，最后在中央点亮一颗金色五角星。松开时不会补发九连发。若当前可用的发射槽不足七个，本次发射会跳过。Waveshare 请长按 GPIO 18，右半屏长按仍为指尖漩涡。

![彩虹扇烟花的 320 × 170 模拟画面](docs/rainbow-fan.gif)

### Waveshare 2.16 专属：触控漩涡与摇晃发射

Waveshare 2.16 将屏幕均分为左、右两个触控区，触控区随画面 180° 翻转自动同步。每次按下时即锁定所属半屏，直到松手为止。左半屏支持单击发射、双击召唤火龙与长按 900 ms 清屏。

- **指尖漩涡（右半屏长按）**：仅在表演模式下可用。轻点右半屏为九连发；按住右半屏至少 **150 ms** 后即可拖动指尖漩涡穿过全屏。触点持续喷出暖金色与白色火花，并吸引、旋转附近粒子。松手、超过 **180 ms** 未收到触摸报告或进入设置菜单时，漩涡自动关闭，粒子沿原有速度散开，且松手不会补发九连发。
- **摇晃发射（QMI8658）**：默认关闭。在设置菜单中选择 **低 / 中 / 高** 灵敏度后，加速度偏差在 **600 ms** 内跨阈值反向 **4 次**即触发一次九连发，随后进入 **800 ms** 冷却。关闭该项时会跳过逐帧 IMU 读取。注：低灵敏度的负阈值（`−0.90 g`）尚未完成实机校准。

### T-Embed CC1101 专属：灯环联动、电量显示与深度睡眠关机

- **8 颗 WS2812 灯环（GPIO 14）**：进入菜单第 3 页可调节灯效模式与亮度。**烟花同步**模式在菜单中以暖色脉冲预览，退出菜单后跟随烟花爆炸颜色渐暗，空闲时熄灭；双击旋钮或自动触发火龙时，金色灯点带着红橙拖尾绕环游动，随盘旋加速，最后整环亮起金光，再以彩虹渐暗收尾。
- **BQ27220 电量显示**：在菜单第 4 页可独立开关电量显示。右上角每 **5 秒**读取一次 BQ27220 电量计，读取失败时显示 `--%`；同时开启 FPS 显示时，电量徽标会自动下移至其下方。
- **深度睡眠关机与侧键唤醒**：进入菜单后反向旋转编码器一格，选中最后一项“**关机**”，长按旋钮约 **1 秒**。设备会保存当前设置、关闭屏幕与灯环并进入深度睡眠；按下**侧键（GPIO 6）**即可唤醒。注：深度睡眠状态下仍有一定待机耗电。

### 中文设置菜单与断电保存

使用组合键进入设置后，请**先松开双键再操作**。菜单每页显示 2 项，继续切换会自动翻页；停止操作并松开按键 **30 秒**后也会自动保存并退出。

| 开发板 | 进入设置 | 切换项目 | 调整数值 | 保存并退出 |
| --- | --- | --- | --- | --- |
| 两款 T-Display-S3 | UP + DOWN | UP | DOWN | UP + DOWN |
| T-Embed CC1101 | 按下编码器 + 侧键 | 双向旋转编码器 | 按下编码器 | 短按侧键 |
| Waveshare 2.16 | BOOT + GPIO 18 或短按 PWR | 右半屏或 GPIO 18 | 左半屏或 BOOT | BOOT + GPIO 18 或短按 PWR |

> Waveshare 2.16 仅支持使用实体按键主动打开或退出设置菜单，触屏与实体键组合不会误触进入菜单。长按 PWR 仍由 AXP2101 电源管理芯片控制。

| 设置项 | 适用板型 | 默认值 | 可选范围 |
| --- | --- | --- | --- |
| 屏幕亮度 | 两款 AMOLED | 82%（208/255） | 10%、25%、50%、75%、82%、100% |
| 屏幕方向 | 全部 | 默认（旋转值 3） | 默认（3）、翻转（1，即 180° 翻转） |
| 自动烟花 | 全部 | 随机（约 0.9～2.6 秒） | 随机、0.5、1、2、3、5、10 秒、关闭 |
| 自动火龙 | 全部 | 关闭 | 关闭、15、30 秒、1、2、5、10 分钟 |
| 流星间隔 | 全部 | 10 秒 | 2、3、5、10、15、30 秒、1 分钟、关闭 |
| 摇晃发射 | Waveshare 2.16 | 关闭 | 关闭、低、中、高 |
| 灯环模式 | T-Embed CC1101 | 烟花同步 | 关闭、烟花同步、彩虹流转、暖光常亮 |
| 灯环亮度 | T-Embed CC1101 | 低 | 低、中、高 |
| 显示 FPS | 全部 | 关闭 | 关闭、开启 |
| 显示电量 | T-Embed CC1101、Waveshare 2.16 | 开启 | 开启、关闭（与 FPS 独立开关） |
| 关机 | T-Embed CC1101 | 动作项 | 长按编码器约 1 秒进入深度睡眠 |

运行与持久化细节：

- **NVS 存储**：退出菜单时仅将发生变动的设置写入 ESP32 NVS（命名空间 `fireworks`），断电重启后自动恢复。
- **菜单暂停机制**：打开菜单期间，动画与所有计时器暂停；退出后原动画从暂停处衔接继续，已修改过的间隔从退出时刻重新计时。
- **流星与火龙节拍**：流星每次以 1～3 颗成组出现，实际间隔在设定值上下浮动约 30%。手动召唤火龙会重置自动火龙倒计时；火龙盘旋期间自动烟花暂停，直至彩色爆发至少 **1.5 秒**后恢复，期间手动操作始终可用。

## 常见问题与排障

- **找不到串口或烧录失败**
  - 确认 USB 线具备数据传输能力，且没有其他串口监视器占用端口，运行 `pio device list` 核对设备号。
  - 同时连接多块开发板时，在烧录命令后追加 `--upload-port COM3`，在监视命令后追加 `--port COM3`（将 `COM3` 替换为实际端口）。
  - 若在非交互式终端中无法使用 `pio device monitor`，可安装 `pyserial` 后运行 `python tools/read_serial.py COM3 30` 读取 30 秒串口日志（该脚本会尝试通过 DTR/RTS 复位开发板）。
- **编译成功但屏幕黑屏，或编译提示找不到头文件**
  - 先核对环境名：不加 `-e` 时默认仅构建 `lilygo-t-display-s3`（TFT）。
  - 使用 T-Display-S3 AMOLED 时，确认硬件版本与 `-DFW_AMOLED_V2`（GPIO 38 电平）是否匹配。
  - T-Embed CC1101 与 Waveshare 2.16 依赖 `16MB` Flash 与 `qio_opi` PSRAM 配置，请直接使用对应环境。
  - 若默认 TFT 环境提示找不到 `Setup206_LilyGo_T_Display_S3.h`，请确保在项目根目录执行命令，并保留 `platformio.ini` 中的相对路径与 `-DUSER_SETUP_LOADED`。
- **如何查看帧率与性能数据**
  - 在菜单中开启“显示 FPS”，屏幕右上角会显示最近约 0.5 秒的平均帧率；也可打开 115200 波特率串口查看约每 2 秒一次的统计日志（以下为 TFT 历史示例）：

```text
fps 37.4  particles 56  stars 4  dragon 0  bg 3872us  draw 3532us  push 24929us  sky 274x136
```

  - 字段说明：`particles` 为活跃粒子数，`stars` 为闪烁星点数，`dragon` 为火龙状态，`sky` 为天空脏区刷新尺寸，`bg / draw / push` 分别为背景、绘制与传输耗时（微秒）。
  - Waveshare 2.16 使用双核并行处理湖面倒影与天空传输，`draw` 与 `push` 在时间上重叠，评估性能时请直接以 `fps` 为准。

## 代码结构与移植

- [src/main.cpp](src/main.cpp)：Arduino 入口。[src/app/](src/app/) 负责主循环和 NVS 持久化，[src/boards/](src/boards/) 管理板级配置，[src/services/](src/services/) 处理按键和手势。
- [src/ui/MenuView.h](src/ui/MenuView.h) 与 [src/ui/MenuLabels.h](src/ui/MenuLabels.h)：中文设置界面绘制与预生成字形位图；修改菜单文案后，可用 Pillow 与 Noto Sans SC Variable 运行 [tools/menu_labels.py](tools/menu_labels.py) 重新生成。
- [lib/TFTFireworks/src/Fireworks.cpp](lib/TFTFireworks/src/Fireworks.cpp)：跨板共享烟花引擎，以 320 × 170 为参考基准按屏宽/高比例缩放。火龙沿龙头轨迹绘制，盘旋时自尾部化为金粉，约第 3.15 秒绽放金环、第 3.40 秒绽放彩色烟花。
- [src/drivers/display/](src/drivers/display/)：两款 AMOLED 面板适配层。天空采用脏区更新，湖面每帧刷新；Waveshare 2.16 直接调用 ESP32 SPI 驱动与双 8 KiB DMA 缓冲区，触控坐标映射参考[厂商 Arduino 示例](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16/tree/main/examples/arduino)。
- 外设驱动分布在 [src/drivers/input/CST92xx.cpp](src/drivers/input/CST92xx.cpp)（CST92xx 触控）、[src/drivers/power/AXP2101.cpp](src/drivers/power/AXP2101.cpp)（AXP2101 电源/电量）、[src/drivers/sensors/QMI8658.cpp](src/drivers/sensors/QMI8658.cpp)（QMI8658 加速度计）、[src/services/ShakeDetect.h](src/services/ShakeDetect.h)（摇晃检测器）、[src/drivers/Ring.cpp](src/drivers/Ring.cpp)（WS2812 灯环）与 [src/drivers/power/BQ27220.h](src/drivers/power/BQ27220.h)（BQ27220 电量计）。T-Embed CC1101 启动时将 CC1101 与 TF 卡片选拉高，避免干扰屏幕 SPI 总线。

如需将烟花引擎移植到其他屏幕，请查阅 [TFTFireworks 库说明](lib/TFTFireworks/README.md) 与 [最小示例 Basic.ino](lib/TFTFireworks/examples/Basic/Basic.ino)：先完成 `TFT_eSPI` 引脚配置、屏幕初始化与方向设置，检查 `begin()` 返回值，并在主循环持续调用 `update()`。RGB565 帧缓冲每像素约占 2 字节，大屏建议搭配带 PSRAM 的主控。

## 测试与贡献

修改共享代码后，请在项目根目录编译全部四个环境并运行自包含的主机回归测试。主机测试需安装 **Python 3** 以及支持 **C++17** 的 `g++` 或 MSVC（在 Developer Command Prompt 中运行）：

```sh
pio run -e lilygo-t-display-s3 -e lilygo-t-display-s3-amoled -e lilygo-t-embed-cc1101 -e waveshare-esp32-s3-touch-amoled-2-16
python test/host/run.py
```

仓库已配置 **GitHub Actions CI**，在提交与 Pull Request 时自动执行全部四块开发板的固件编译以及主机测试。

主机测试覆盖内容（执行 `python test/host/run.py` 会按顺序自动编译并运行以下全部测试）：

- [test/host/shake_check.cpp](test/host/shake_check.cpp)：由 [test/host/run.py](test/host/run.py) 优先调用，以独立可执行程序验证摇晃检测算法与阈值边界（通过 `src/services/ShakeDetect.h`，不依赖渲染引擎）。
- [输入测试](test/host/input_check.cpp) 与 [菜单测试](test/host/menu_check.cpp)：验证按键时序、触控映射、四种板型的菜单和模拟 NVS 写入。
- [test/host/check.cpp](test/host/check.cpp)：校验多分辨率适配、菜单暂停与恢复一致性、窗灯活跃度以及指尖漩涡的吸引、旋转、发射、释放散开与关闭不变性。
- **自包含 720 帧一致性比对**：在三种分辨率下各渲染 720 帧——320 × 170 校验增量面板传输与同帧完整 RGB565 缓冲区的逐像素一致；536 × 240 与 480 × 480 校验分块更新与整矩形重绘的逐像素一致。

贡献约定：

- **提交 Issue**：请附上开发板型号、硬件版本、PlatformIO 环境名、复现步骤、预期与实际表现，以及相关串口日志或实拍画面。
- **提交 Pull Request**：请说明改动目的、影响板型、四环境编译与主机测试结果；视觉改动请附前后对比并注明已实测的板型。主机测试无法替代实机验证屏幕时序、色彩顺序、按键/触控接线、摇晃手感与 NVS 断电保存。

## 许可

本项目采用 **MIT 协议**开源，完整条款见 [LICENSE](LICENSE)。项目使用的第三方库与依赖均遵循其各自许可证。
