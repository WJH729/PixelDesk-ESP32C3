# PixelDesk · PlatformIO（ESP32-C3 SuperMini 版）

> **ESP32-C3 迁移副本**：本目录已由 ESP32-WROOM-32D 迁移到 **ESP32-C3 SuperMini**（COM4、4 MB Flash、原生 USB-Serial/JTAG）。数据脚仍为 **GPIO5**；亮度电位器改为 **GPIO3**（C3 没有 GPIO34，且默认关闭旋钮、改用网页亮度）；设备热点 `/admin` 密码固定为 **12345678**；工具链、下载缓存与构建输出全部位于本目录 `.platformio`，命令可使用 `D:\PixelDesk-C3\.venv\Scripts\platformio.exe`。C3 专用接线、烧录、首次配网和与源工程的差异见 [C3迁移说明](C3迁移说明.md)。下文原 WROOM 说明保留作参考。


## 控制台网页与 Apple 家庭方案

[桌面预览（模拟数据）](docs/images/dashboard-desktop.png) · [手机预览（模拟数据）](docs/images/dashboard-mobile.png)

网页已改为 Home Assistant 风格的本地控制台：侧边导航 / 手机横向导航、灯板实时画面、开关与定时覆盖、亮度来源切换、温湿度 / AQI / PM2.5 数据卡片、今日 / 明日预报，以及折叠的设备诊断。原有轮播、主题、画布、配网和矩阵设置继续使用原接口。

概览页的亮度滑块在旋钮控制时禁用，点击“改用网页亮度”才交还网页，避免旋钮立即覆盖设置。百分比表示项目允许的 0～128 区间；电流限制后的真实亮度仍在诊断里显示。缺少数据、空气 API 未配置、停用、过期与刷新失败均分开显示。

样式源文件为 `web/dashboard.css`。`tools/embed_ui.py` 在构建前将 CSS 内联进 `include/WebUI.h`，设备只提供一个页面，不需要 CDN、字体下载、额外 CSS 路由或文件系统上传。不要手工替换生成头文件内的一部分内容。

Apple 家庭目前只完成[接入设计](docs/Apple-Home接入方案.md)，网页明确标为“待实现”，没有假二维码或配对成功提示。你目前没有家庭中枢；完整 HomeSpan 直连方案按准备 HomePod / Apple TV 后实施。文档另外提供无需中枢的 Siri 快捷指令 / 现有 HTTP API 方案，它不会在家庭 App 生成原生配件。本次没有安装 HomeSpan、改变网络 / 配对代码或执行编译上传。

检查：`node tools/check_dashboard_ui.js` 验证概览状态；`node tools/check_dashboard_browser.js` 在本机模拟接口上检查桌面 / 手机布局、八个分类、开关与旋钮 / 网页亮度交互，需要 Playwright 和 Edge；原有轮播与预报检查仍保留。先用 `python tools/preview_server.py` 启动仅绑定 127.0.0.1 的模拟服务，预览数据不是设备实测。

## 独立主题分支：feature/miku-cyan-theme

`main` 保存未加入主题的基线版本；青蓝主题仅在 `feature/miku-cyan-theme` 实现，未合并到 main。可用 `git switch main` 返回无主题源码，或用 `git switch feature/miku-cyan-theme` 返回本版。切换源码后需要自行重新编译上传，Git 切换不会改变设备内已经运行的程序。

本版按最终 V6 示意图实现：无白边、无腮红、脸部下缘平直的 12×8 初音头像，浅青刘海、天蓝双马尾、红色发饰，带眨眼和发梢轻摆。时钟使用浅青小时、奶白分钟、天蓝秒数、珊瑚红冒号；头像时钟 HH:MM 与完整时钟 HH:MM:SS 是两个独立轮播项目。数据区底部有低亮度青蓝 / 珊瑚红点缀与流动光点，完整时钟带边缘节拍。

上传本分支后，在网页“显示 → 显示主题”点击 **应用初音示例轮播**，启用：头像时钟 → 完整时钟 → 当前温度 → 湿度 → 中国 AQI → 明日预报。可继续自定义勾选与顺序；仅切换主题、不改轮播列表时使用“保存主题”。已有 Wi-Fi、空气凭据、图案及定时不改变。默认启用青蓝主题，网页可选经典风格；小于 32×8 的面板自动使用经典布局。新主题不增加 API 调用。

天气采用头像 + 5×5 动态天气图标 + 奶白数值 / 浅青单位；湿度为浅青数值 / 天蓝百分号，AQI 的 A 前缀为蓝色，数字保留中国 AQI 等级颜色。负温度、100% 湿度和较长空气等级标签会使用整个右侧区域并隐藏小图标，头像保持可见。高低温用 L / H 区分，今日青色、明日金色的中文标题、下划线及 22:00 切换规则保留。

主题绘制使用只读像素常量，不额外申请动画画布或帧缓冲。运行 `python tools/check_miku_theme.py` 可检查头像 / 配色与 V6 参考一致性、动画范围和长数字排版；网页交互检查沿用 Node 脚本。本次没有编译、上传、擦除设备或执行文件系统上传。

本分支源码包单独导出，避免覆盖无主题包：

```sh
python tools/package_project.py --output PixelDesk-PlatformIO-GPIO5-Miku.zip
```

下面原有图标位置与时钟颜色说明适用于经典风格；青蓝主题以上述规则为准。

ESP32-C3 SuperMini（4 MB Flash、原生 USB-Serial/JTAG）+ 5V WS2812B 32×8 灯板，数据脚 **GPIO5**。功能包括网页控制、天气、空气湿度、空气质量、时钟、每日定时亮灭、滚动文字、中文点阵及像素画。

跨界面轮播采用 400ms 上下滑动切换；32×8 屏的动态图标向内移动 2 列，放在第 3～10 列；同一环境页内仅右侧第 12 列起的数据区域参与切换，左侧 8×8 动画图标保持原位持续播放，图标种类改变时原位更新。时钟按参考图采用居中的 **HH:MM:SS** 像素数字：32×8 面板上占 27×5 像素，左右各留 2 / 3 列，默认白色，可独立设置时钟颜色；每秒只让变化的数字翻动，冒号与其余数字保持原位。新增三脚模拟电位器亮度控制：两端接 ESP32 **3V3 / GND**，中间滑动端接 **GPIO34（ADC1）**，不可接 5V；模块接 VCC→3V3、GND→GND、OUT→GPIO34。默认启用旋钮，范围 0～128 / 255，最小位置熄灯；网页可关闭旋钮并切回亮度滑块。未接旋钮时应关闭该选项并保存。详见中文说明的电位器接线表。

天气使用独立绘制的彩色 8×8 动画图标，覆盖晴、少云、阴、雾、毛毛雨、雨、雪、雷暴、雷暴伴冰雹。固定信息卡每 3 秒向上切换：当前温度 → 今日天气 → 蓝色向下箭头最低温 → 橙色向上箭头最高温 → 湿度 → 中国 AQI 数值 → 空气等级 → PM2.5。默认包含八张环境卡片，各停留 3 秒；现在可在轮播列表中逐项取消或排序，也能与时钟、日期、文字、图案和彩虹任意穿插。天气和环境内容不使用横向字幕，3×5 字体适配 32×8 屏和负温度。

网页“显示 → 轮播内容与顺序”提供统一的 15 项列表：时钟、日期、当前温度、今日天气、最低温、最高温、湿度、中国 AQI、空气等级、PM2.5、英文文字、自定义图案 / 中文、彩虹、明日预报、完整时钟。勾选决定内容，上移 / 下移决定顺序；例如“湿度 → 时钟 → AQI”可直接保存。至少保留一项；“保存并启用轮播”会持久保存到 NVS 并切为自动模式，“恢复默认列表”需再保存才生效。普通环境项每张 3 秒；明日预报一组 9 秒，依次显示天气 / 最低 / 最高，各 3 秒；其余项使用每页停留时间。固定天气模式按列表中的环境项播放，无环境项时显示温度。只选湿度 / 空气也会自动获取数据；取消全部空气项后停止自动调用空气 API（已开始的请求除外）。旧配置会按原勾选内容生成默认顺序，Wi-Fi、Key、图案与定时保留；后续普通设置保存不重置顺序。

新增“明日预报”轮播项（默认不勾选，旧顺序保留），全天可查看明天的天气 / 最低温 / 最高温。原有天气预报、最低温、最高温项按设备当地时间在 **22:00 起切换为明日**，午夜后恢复为新日期的今日预报。每张日预报先用原创 7×7 中文字显示“今日”或“明日”约 0.8 秒，再显示天气 / 数值；今日标题和底部下划线为青色，明日为金色，动态图标保持原位。当前温度、湿度、中国 AQI 和 PM2.5 仍为实时数据，不会冒充次日预报。网页分开显示实时数据和带 YYYY-MM-DD 的今日 / 明日预报。

天气请求 `forecast_days=3`，缓存三天的日天气代码、高低温与真实日期，按日期键查询，不把固定数组位置当成“明天”。22:00 与跨午夜时自动排队刷新，缺少所选日期数据时显示 WAIT，超过两小时用 OLD；未校时时显示 TIME。跨月、跨年、闰日与缓存跨午夜的日期选择加入 `ForecastLogic.h` 编译期断言（随用户构建验证）。增加次日天气不需要新的 API Key，使用现有 Open-Meteo 接口；空气接口仍只提供实时中国 AQI。

新增闪动水滴、叶片与流动风、漂移粒子动画。AQI 按六个等级使用绿、黄、橙、红、紫、褐红配色。灯板 `65%` 为湿度，`A42` 为中国 AQI 42，`P12.3` 为 PM2.5 12.3 μg/m³；网页另外显示 PM10、完整中文等级、获取时刻与错误。缺失数值用 `--` / `WAIT`，不会把缺失数据当作 0 或“空气良好”；过期数据标为 `OLD`，天气与空气质量分别保留缓存。

天气和湿度继续使用 [Open-Meteo 天气 API](https://open-meteo.com/en/docs)（`relative_humidity_2m`），个人非商业用途无需 Key。空气质量改用 [和风实时空气质量 API](https://dev.qweather.com/docs/api/air-quality/air-current/)，只选择 `indexes` 中 `code=cn-mee` 的中国 AQI，不采用数组第一项或美国指数。和风的[中国空气质量说明](https://dev.qweather.com/docs/api/air-quality/china-aqi/)明确采用 HJ 633—2026；接口未返回中国 AQI 时提示无数据。等级为：优、良、轻度污染、中度污染、重度污染、严重污染；灯板短名为 EXCEL、GOOD、LIGHT、MODER、HEAVY、SEVRE。

**空气质量需要你的和风 API Host 和 API Key**：在和风控制台创建项目、添加 API KEY 凭据，从“设置”复制专属 Host，在设备“天气与空气”页保存；Host 只填域名，不加 https:// 或路径。Key 留空保留原值，勾选清除可删除；配置读取接口只返回 hasAirKey，不返回 Key。密钥放在 ESP32 的 NVS 配置中，通过 HTTPS 请求头发送。未配置时灯板显示 KEY，天气 / 湿度仍继续运行。和风的请求额度与收费以你的账户套餐为准；代码不会替你注册或购买服务。配置步骤见[使用说明](烧录与使用说明.md)。

默认每 30 分钟更新一轮，天气与空气接口串行访问，失败后 60 秒重试并保留各自缓存。关闭空气质量后不再发起空气请求（已开始的请求除外）。和风响应支持限长的 Gzip 解压和校验，无需新增第三方解压库。网页同步显示接口返回的数据归因；这些是城市室外参考数据，室内实测需要另接传感器。当前接口不提供观测时刻，网页明确显示“获取时刻”，缓存超过两小时标 OLD。

开机自动连接已保存的 Wi-Fi，联网时启动 NTP；校时完成后立即获取环境数据，不再把“等待时间同步”算成一次失败请求而延迟 60 秒。未校时时每 60 秒重启一次后台 NTP 尝试。打开网页后，若设备仍未校时，会自动从浏览器补时；已同步设备不会被自动补时覆盖。保存城市、空气凭据、重新启用天气或恢复 Wi-Fi 后自动排队刷新；普通亮度 / 文字设置不会重新启动 NTP。完全断电且没有互联网或浏览器时，ESP32 无法获知准确时间，需恢复网络或打开网页，过程无需再按校时按钮。

天气和空气 HTTPS 均使用该 ESP32 框架自带的完整证书信任库，保留证书与主机名校验；天气不再依赖少量固定 PEM 根证书。错误状态区分 Host 的 DNS 失败、TLS 错误码 / 描述和 TCP / 超时；网页同时显示启动以来最低剩余堆内存。`X509 - Certificate verification failed` 需要核对设备日期和证书链，不能据此判断内存不足。

空气请求按和风文档接收 Gzip，HTTPClient 先去除分块传输格式，再检查响应长度。完整接收后先释放 TLS 缓冲，再解压，减少峰值内存重叠；解压后的压缩缓冲也会在 JSON 解析前释放。Gzip 使用标准 CRC-32 校验，给 DEFLATE 结束符保留一个字节输出余量，保留 12KB 压缩 / 32KB JSON 上限。失败时分别显示 body incomplete、header invalid、allocation failed、DEFLATE 状态、length mismatch 或 CRC mismatch，不再统一显示 gzip / checksum invalid。CRC 或长度不符的数据不会展示；当前设备故障是否恢复仍需重新上传验证，不能仅凭源码修改认定成功。

针对设备已收到空气响应、但出现 `Air gzip allocation failed: JSON=1393 state=10992` 的情况：约 11KB 解压状态区改为启动时即保留的静态 RAM，由唯一的天气任务重复使用，不再在 TLS / 网页运行后临时申请大块连续堆内存，也不占任务栈。接收缓冲在已知响应长度时按长度分配，未知长度从 1KB 开始按需增长，最大仍为 12KB；不再为每次小响应固定申请 12KB。输出 JSON 仍按实际解压长度申请，分配失败会分别给出需要字节数、空闲总量和最大连续块；网页也新增最大连续空间。静态状态区仍占约 11KB RAM，这项修改解决分配时机与碎片问题，不代表这部分内存消耗消失。

## 打开与上传

1. 在 VS Code 安装 **PlatformIO IDE**，用“打开文件夹”打开当前项目根目录（能看到 `platformio.ini`），不要单独打开 `src`。
2. 默认环境为 `esp32c3`，对应 ESP32-C3 SuperMini（4 MB Flash、USB CDC）。Arduino 框架及所需库会由 PlatformIO 首次构建时下载，无需在 Arduino IDE 里安装库。
3. 点击 PlatformIO 的 **Build**；完成后点击 **Upload**，串口监视器速度已配置为 **115200**。
4. 如果自动选错串口，在 `platformio.ini` 取消 `upload_port` / `monitor_port` 的注释，将 `COM4` 改成自己的端口（本项目当前端口就是 COM4）。
5. 上传后打开 **Monitor**，按开发板 EN/RESET，读取热点名和密码。手机连接热点后访问 **http://192.168.4.1**，用户名 `admin`，密码与热点密码一致。

当前上传速度为 **460800**（USB-Serial/JTAG 实际不受波特率限制）；此前 WROOM 板曾降到 57600 排查写入中途 `The chip stopped responding` 的问题；Monitor 仍为 **115200**。若出现该错误，先断电并断开灯板与 ESP32 的连线，仅通过可靠 USB 数据线把开发板直连电脑，关闭其他占用串口的软件，再重新 Upload。写入期间不要按 EN/RESET。若卡在 Connecting，可按住 BOOT 开始上传，出现 Writing 后松开。上传成功且完成校验后，再断电恢复灯板连接。

设备日志已将本次循环复位定位到 `[BOOT] 30`：Arduino 的 LittleFS 挂载启用自动扩容，旧文件系统的记录容量大于当前分区时，`lfs_fs_grow_` 触发断言。当前代码改为只读探测并核对容量，挂载全程关闭自动扩容和自动格式化；不兼容时关闭图案存储并继续启动网页、时钟和天气。这个修复尚待你上传后验证。启动诊断日志继续保留，正常进入主循环后到 `[BOOT] 92`。

重新上传 **esp32c3** 环境后，若网页提示图案存储不可用，在“自定义”点击 **初始化图案存储**，阅读提示并确认。**初始化会删除该分区中的旧文件 / 图案，Wi-Fi、登录密码和显示设置保存在独立 NVS 中，不受此操作影响。** 未确认前不会格式化。空白的新设备也需要这一步来创建图案存储。初始化完成后可重新上传图案。

### 最小启动诊断环境

如果完整固件仍在启动阶段循环复位，可单独上传 `boot_probe` 环境。先断电断开灯板，仅保留开发板 USB。这个环境只编译 `src/boot_probe.cpp`，不包含主程序、NeoPixel、Wi-Fi、Preferences 或 LittleFS 操作。

```powershell
& "D:\PixelDesk-C3\.venv\Scripts\platformio.exe" run -e boot_probe -t upload --upload-port COM4
& "D:\PixelDesk-C3\.venv\Scripts\platformio.exe" device monitor -p COM4 -b 115200
```

上传会临时替换当前应用。诊断程序本身不清除设置或图案，分区表沿用原布局。正常串口输出为一条 `BOOT_PROBE_OK`，之后每秒一条 `BOOT_PROBE_ALIVE`，`uptime_ms` 应持续增长。

- 探针也循环复位：仍需检查完整启动日志、上传校验、USB / 供电、板卡与框架的基础启动兼容性；不能归因于灯板或网页业务。
- 探针稳定、完整程序不稳定：排查范围缩小到完整应用及其依赖初始化，再结合 `[BOOT]` 标记定位。

完整程序同时将 NeoPixel 实例延迟到 `setup()` 的灯板步骤创建，避免在打印启动日志之前创建其 FreeRTOS 互斥量。本次设备日志已定位到 LittleFS，最小诊断环境保留作其他启动问题排查使用，本次修复无需上传它。

恢复完整固件时用 `run -e esp32c3 -t upload --upload-port COM4`。默认环境为 `esp32c3`；诊断程序不会点亮灯板或提供热点。两个环境的主程序源文件通过 `build_src_filter` 分开，不能一起编译。

终端命令（在项目根目录执行）：

```sh
pio run -e esp32c3
pio run -e esp32c3 -t upload
pio device monitor -b 115200
```

这次迁移没有执行编译或上传。原 Arduino 版本打包在 `PixelDesk-Arduino-GPIO5.zip`，后续开发请编辑当前 `src` / `include` / `web`。

## 文件位置

| 文件 | 用途 |
| --- | --- |
| `platformio.ini` | 开发板、平台版本、依赖、串口及构建脚本 |
| `src/main.cpp` | 固件入口，包含 `setup()` / `loop()` |
| `include/Logic.h` | 灯板排布、定时与电流估算 |
| `include/LogicChecks.h` | 随固件编译的静态检查 |
| `include/SafeArtStorage.h` | LittleFS 尺寸检查、安全挂载及用户确认后的初始化 |
| `include/WeatherCA.h` | 旧版 PEM 证书存档；当前固件使用框架证书库 |
| `include/WeatherSprites.h` | 原创彩色天气像素动画、WMO 天气代码映射 |
| `include/MikuTheme.h` | V6 平脸无腮红头像、青蓝主题配色与紧凑图标 / 光点动画 |
| `include/ClockFace.h` | 居中的六位像素时钟与单数字翻动 |
| `include/Rotation.h` | 统一轮播项目 ID、停留时长与图标内移位置 |
| `include/ForecastLogic.h` | 22:00 切换、日历运算与按日期匹配缓存，包含编译期检查 |
| `include/ForecastText.h` | 今日 / 明日原创 7×7 中文点阵标题 |
| `include/WeatherText.h` | 天气 / 环境固定卡片的紧凑 3×5 字体 |
| `include/EnvironmentSprites.h` | 水滴、空气等级及 PM2.5 原创像素动画 |
| `include/AirQuality.h` | 中国 AQI 等级、中文名称和配色 |
| `include/AirResponse.h` | 和风限长响应接收、Gzip 解压及 CRC 校验 |
| `include/WebUI.h` | 自动生成的内嵌网页 |
| `web/index.html` | 网页源文件，修改这里即可 |
| `tools/pio_prepare.py` | 构建前自动生成网页头文件 |
| `tools/check_rotation_ui.js` | 用 Node 执行真实网页轮播函数的交互回归检查，不连接设备 |
| `tools/check_forecast_ui.js` | 实时与日预报日期、缺失预报、缓存状态的网页检查 |
| `tools/forecast_preview.py` | 今日 / 明日标识与预报动画的桌面预览 |
| `partitions.csv` | 4MB Flash 分区，与之前 Huge APP 布局一致 |

构建前会自动将 `web/index.html` 嵌入固件，**无需执行 Upload Filesystem Image / uploadfs**。图案通过设备网页上传并保存到 LittleFS。

## 平台与现有数据

为了沿用原工程的 Arduino ESP32 **3.3.11**，配置固定使用社区维护的 **pioarduino 55.03.311** 平台。它的发布清单指向 Espressif 的 3.3.11 框架包。版本与库依赖均已固定，不使用滚动的 `stable` 地址。首次构建需要能访问 GitHub 与 PlatformIO 库注册表。

依赖扫描使用 `lib_ldf_mode = chain`，并在入口显式引用 Arduino 3.x 自带的 `Network.h`。若旧版本配置使用 `chain+`，即使框架已安装，也可能在编译 WiFi 时遗漏 Network 头文件路径；请使用当前配置后重新 Build，无需另外安装第三方 Network 库。

项目沿用原先 NVS / LittleFS 的分区偏移、Preferences 命名空间与图案格式。如果你此前使用了说明中的 Huge APP 分区，正常 Upload 预期可保留 Wi-Fi、密码和图案；不要执行 **Erase Flash** 或 **uploadfs**。若此前实际使用其他分区方案，请先保存自己的配置和图案再迁移，不能保证保留。

Windows 下的链接器曾在中文输出路径报错，随后安装日志又出现 C 盘空间不足（`[Errno 28] No space left on device`）。当前配置将本项目工具和缓存统一放到英文路径 **`D:/PixelDesk-C3/.platformio`**：工具包在 `packages`、下载与解压缓存在 `cache`、库在 `libdeps/PixelDeskC3`、构建输出在 `build/PixelDeskC3`。最终固件位于 `D:/PixelDesk-C3/.platformio/build/PixelDeskC3/esp32c3/firmware.bin`。

保存配置后关闭再打开 VS Code，等待 PlatformIO 重新初始化；首次会在 D 盘重新下载依赖。此目录由 PlatformIO 下次初始化 / 构建时创建，迁移脚本没有移动或删除 C 盘原有文件。旧目录中安装不完整的包不会被当前项目继续使用。此前的 GitHub `ConnectionResetError(10054)` 属于另一项网络问题，若重现仍需要稳定的下载连接。

若换用其他电脑、Linux 或 macOS，请按自己的磁盘修改 `[platformio]` 下的 `core_dir`；其余目录通过插值自动跟随。也可删除这些自定义目录选项并恢复 PlatformIO 默认值。

当前副本按 ESP32-C3 SuperMini（4 MB Flash、USB-Serial/JTAG）配置，GPIO5 和现有显示逻辑保持一致。完整接线、配网、天气与自定义功能见 [烧录与使用说明](烧录与使用说明.md)。

官方及维护者资料：[ESP32 Dev Module 的 PlatformIO 板卡配置](https://docs.platformio.org/en/stable/boards/espressif32/esp32dev.html)、[pioarduino 55.03.311 发布](https://github.com/pioarduino/platform-espressif32/releases/tag/55.03.311)、[对应框架包清单](https://github.com/pioarduino/platform-espressif32/blob/55.03.311/platform.json)、[PlatformIO 依赖管理](https://docs.platformio.org/en/latest/projectconf/sections/env/options/library/lib_deps.html)。
