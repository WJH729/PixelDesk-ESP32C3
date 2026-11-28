# PixelDesk 接入 Apple 家庭方案

设计日期：2026-10-18。硬件：ESP32-WROOM-32D、4MB Flash、无已确认 PSRAM、GPIO5 WS2812B 32×8、GPIO34 亮度旋钮。当前固件：Arduino-ESP32 3.3.11 / PlatformIO，3MB APP，已有网页、定时、天气与空气质量、青蓝主题。

**当前交付范围：控制台网页已经改版；本文件为 HomeKit 接入设计，尚未安装 HomeSpan、生成配对码或实现 HomeKit 服务。你目前没有 HomePod / Apple TV 家庭中枢。**

## 1. 推荐路线与当前条件

推荐在 ESP32 固件中加入 **HomeSpan / HomeKit over Wi-Fi**，让 iPhone 的“家庭”App 直接发现和控制 PixelDesk。不需要另外运行 Home Assistant、Homebridge 或树莓派服务器；本次网页只是借鉴 Home Assistant 的控制台布局，本身并不是 Home Assistant。

“ESP32 直连”指 ESP32 自身提供 HomeKit 配件协议，没有额外的协议桥接服务器；它并不意味着家庭中枢的功能可以省掉。

HomeSpan 当前 README 列出 HomePod / Apple TV 中枢要求；FAQ 进一步说明，设备有本地控制或需要传感器状态通知时需要中枢，仅由家庭 App 操作且完全没有主动通知的简单配件可能不需要。本项目有旋钮、网页、定时与天气通知，因此**完整接入方案按有中枢设计**，不承诺“只有 iPhone 就能完成全部功能”。[HomeSpan 项目要求](https://github.com/HomeSpan/HomeSpan)、[HomeSpan FAQ](https://github.com/HomeSpan/HomeSpan/blob/master/docs/FAQ.md)

Apple 官方说明中枢用于远程控制、家庭共享和自动化；HomePod / HomePod mini 与符合条件的 Apple TV 可作为中枢。暂不必为了网页改版购买新硬件，确定要实施完整接入时再确认具体设备型号及软件条件。[Apple 家庭中枢说明](https://support.apple.com/en-us/102557)

```mermaid
flowchart LR
    Phone[iPhone 家庭 / Siri] <-->|HomeKit over Wi-Fi| ESP[ESP32 / HomeSpan]
    Hub[HomePod 或 Apple TV] <-->|订阅状态 / 家庭自动化| ESP
    Browser[PixelDesk 网页控制台] <-->|本地 HTTP| State[统一设备状态]
    ESP <--> State
    Knob[GPIO34 电位器] --> State
    Schedule[设备定时计划] --> State
    State --> Render[像素渲染 / 电流预算]
    Render --> LED[GPIO5 / WS2812B]
    Weather[现有天气 / 空气任务] --> Cache[有效缓存 + 时间戳]
    Cache --> ESP
    Cache --> Browser
```

## 2. 没有中枢时，现在可以做什么

先继续使用新网页。也可手动创建 iPhone **快捷指令**，调用已有局域网 HTTP API，实现桌面小组件或 Siri 命名指令。这不增加 HomeKit 依赖，但**不会在“家庭”App 内出现原生灯具磁贴**，手机也需要能访问设备所在局域网。

例如快捷指令“打开桌面灯板”：

1. URL 填设备当前局域网 IP 加 `/api/power`。建议在路由器为设备保留 DHCP 地址；不把示例 IP 当成实际地址。
2. 添加“获取 URL 内容”，方法选择 POST，正文类型 JSON，字段 `state` 为 `on`。
3. 请求头包含 `Content-Type: application/json`、`X-PixelDesk: 1`、`Authorization: Basic <凭据>`。凭据是在手机本地将 `admin:设备网页密码` 进行 Base64 编码；Base64 不是加密，不把密码写进 Git、公共链接或截图。
4. 将快捷指令命名为“打开桌面灯板”，在手机上运行验证，再用 Siri 说出这个名字。

关闭与恢复定时分别改为 `{"state":"off"}`、`{"state":"auto"}`。现有 API 通过本地 HTTP 工作，凭据与设备网页使用同一套；只在可信局域网使用。手机系统对本地网络权限、锁屏运行和语音操作的实际限制需按你的 iOS 验证。

这些是接入既有 API 的手动配置步骤；本次没有替你创建快捷指令、传输密码或操作手机。[Apple：快捷指令请求 API](https://support.apple.com/guide/shortcuts/request-your-first-api-apd58d46713f/ios)、[Apple：用 Siri 运行快捷指令](https://support.apple.com/guide/shortcuts/apd07c25bb38/ios)

## 3. 家庭 App 中的配件映射

第一期只暴露灯板控制，第二期再增加可选传感器，避免在尚未测量内存余量时一次加入全部功能。

| 对象 | HomeKit 服务 / 特征 | 计划行为 |
| --- | --- | --- |
| PixelDesk 灯板 | LightBulb：On、Brightness | 开关、0～100% 请求亮度；实际输出继续受旋钮规则与电流预算保护 |
| 恢复设备计划（可选） | Switch：On | 打开表示结束手动覆盖、恢复现有每日计划；关闭时冻结当前亮灭状态，不删除计划 |
| 室外温度（第二期） | TemperatureSensor：CurrentTemperature | 读取已成功获取的当前天气温度；不把明日最低温当成当前温度 |
| 室外湿度（第二期） | HumiditySensor：CurrentRelativeHumidity | 读取当前室外相对湿度 |
| 室外空气质量（第二期） | AirQualitySensor：AirQuality、PM25Density、PM10Density | 用现有 cn-mee 数据转换等级，颗粒物保留 μg/m³ 单位 |

服务 / 特征名称、数值范围及支持情况以 [HomeSpan 服务列表](https://github.com/HomeSpan/HomeSpan/blob/master/docs/ServiceList.md) 为准。设备名明确加“室外”，避免把 API 数据误认为板子具有室内传感器。

主题选择、轮播顺序、中文点阵、像素画布、完整中国 AQI 数字以及今日 / 明日预报仍在网页处理。第一期不伪装电视 / 摄像头服务，不把静态像素图当视频流，也不在 Apple 家庭里承诺展示自定义复杂页面。

HomeKit 没有对应本项目中国 AQI 数字的标准数值特征。其空气质量枚举是未知及五档，与中国六档不同。建议明确采用下表作为**本项目的显示映射**，不是重新计算 AQI，也不改变网页上的中国标准等级：

| 当前中国等级 | 家庭 App 的目标枚举 |
| --- | --- |
| 无数据 / 过期 | UNKNOWN = 0 |
| 优 | EXCELLENT = 1 |
| 良 | GOOD = 2 |
| 轻度污染 | FAIR = 3 |
| 中度污染 | INFERIOR = 4 |
| 重度污染 / 严重污染 | POOR = 5 |

HomeKit 的 PM2.5 / PM10 默认范围到 1000 μg/m³，现有 API 校验允许更大数值。超范围时不能静默截成 1000：网页显示真实值，HomeKit 进入不可用 / 故障策略，或在确认 Apple 客户端可接受自定义范围后再扩展。温度负值也必须明确设置范围并实机验证，不能简单截成 0°C。

## 4. 控制优先级，避免“家庭显示打开但灯没亮”

建议建立一个统一的 `DeviceState` / 命令处理层，网页、HomeKit、旋钮、定时统一调用，不能分别直接写灯珠。

- Apple 家庭的 On / Off 与当前网页手动开关一致：临时覆盖计划；到下一次计划边界恢复自动。设备重启也恢复原有自动规则。
- 家庭 App 写入亮度时切到“远程 / 网页控制”，避免旋钮每 40ms 立即把它覆盖。旋钮需通过网页“改用旋钮控制”或后续可选开关重新启用，不能因为 ADC 抖动抢回控制权。
- 0% 亮度作为熄屏处理，并保留上次非零亮度。1～100% 映射到项目允许的 1～128 原始亮度；电流预算仍可能进一步限制输出。家庭 App 显示请求亮度，网页同时显示电流限制后的实际亮度。
- On 写入时若此前旋钮在 0 或请求亮度为 0，应切换到远程控制并恢复上次非零亮度，否则虽然逻辑开启，灯板仍然全黑。
- 网页、旋钮与计划导致的状态变化需要向 HomeKit 回传。只在值变化时通知，旋钮去抖并合并高频更新，不每帧广播。
- 亮度拖动在 RAM 内立即生效，停止拖动后延迟合并保存；旋钮采样永不逐次写 NVS。

## 5. 固件接入点与网络冲突

当前为 Arduino-ESP32 3.3.11 / 3MB APP。HomeSpan 当前生产版本为 2.1.8，要求 Core 至少 3.3.0、APP 至少 1.9MB，README 列出的完整测试 Core 为 3.3.8。因此项目满足文档最低版本 / 分区要求，但 **3.3.11 + PlatformIO + 当前所有库的组合仍需要实际构建和设备测试**，不能仅凭版本号保证可用。HomeSpan FAQ 也说明 PlatformIO 不是其明确支持的主要开发环境。[HomeSpan README](https://github.com/HomeSpan/HomeSpan)、[FAQ](https://github.com/HomeSpan/HomeSpan/blob/master/docs/FAQ.md)

实施时另建 `feature/apple-home` 分支，从确认的网页 / 主题版本开始，先添加可关闭的构建选项，不改 main。

| 位置 | 计划改动 |
| --- | --- |
| platformio.ini | 添加并固定 HomeSpan 版本；普通版与 HomeKit 版使用不同环境 / 宏，保留原分区 |
| include/HomeKitAdapter.h | HomeKit 服务、状态映射、队列 / 回调、数据有效性管理 |
| src/main.cpp | 统一亮度 / 开关控制入口，调度 HomeSpan，合并网络管理 |
| /api/status | 增加 compiled / enabled / paired / controllerConnected 等真实状态，彼此区分 |
| 网页 Apple 家庭页 | 将当前静态方案页替换成真实状态、显示专属配对码 / 二维码及独立解绑操作 |

需要优先处理的冲突：

1. **端口**：现有 WebServer 用 80；HomeSpan 的 HAP 端口默认也是 80。拟在 `begin()` 前调用 `setPortNum(1201)`，网页继续用 80，实际局域网防火墙与 mDNS 服务记录需验证。
2. **mDNS**：当前代码会启动 `MDNS.begin("pixeldesk")`。接入后统一由一个组件管理 responder，再注册 http 与 hap 服务；不要分别反复 begin / end 导致发现记录消失。
3. **Wi-Fi**：不让现有 reconnect 循环和 HomeSpan 同时竞争 WiFi.begin。建议 HomeSpan 管理 STA 连接；已有网页配网通过 `setWifiCredentials()` 等官方接口更新，保留配置入口，凭据只在变更时写入。当前常驻 AP 与 HomeSpan 设置 AP 的所有权、恢复入口需要统一。
4. **串口**：当前 RESET 命令与 HomeSpan 自带串口命令可能争抢同一个输入流。正式版使用一个分发入口，不让两个解析器同时读 Serial，也不让不明串口指令擦除配置。
5. **线程**：第一期优先主循环 `poll()` 与短任务；若网页上传阻塞影响连接，再评估 `autoPoll()`，届时用命令队列传递状态，按文档同步特征更新，不能跨任务无保护地改 String / Preferences。不能同时调用 poll 与 autoPoll。

上面涉及的端口、Wi-Fi、调度与配对 API 均需按 [HomeSpan API 文档](https://github.com/HomeSpan/HomeSpan/blob/master/docs/Reference.md) 实施和验证。

## 6. 内存、缓存和配对数据

当前固件已包含图案缓冲、LittleFS 保护、独立天气任务、TLS 与静态 Gzip 状态区；你此前也遇到连续内存分配失败。因此不承诺“加 HomeKit 后内存一定够”。

第一期只加一个可调光灯服务，记录启动、首次配对、网页打开、天气 TLS、空气解压、网页上传图案等情景下的 free / min / largest contiguous heap，并测配对和温度任务的峰值。配对期间可暂停发起新的天气请求，等待当前请求结束再进入配对；配对结束后刷新缓存。若仍不足，再评估关闭非必需功能或减小图案缓存上限，并保持原图案读取校验一致。

第二期传感器只使用已有缓存，不为 HomeKit 再请求一次天气 API。传感器没有有效数据时不能报告伪造的 0、0% 或“优”。空气等级可以 UNKNOWN；温湿度需要设计并验证有效性 / 读取错误策略。`StatusFault` 并不能保证 Apple 家庭展示故障，HomeSpan 服务文档明确部分状态仅在 Eve 等客户端显示，因此网页必须继续标出缓存时间与错误，不能只加故障标志就声称过期数据已隐藏。

每台设备生成自己的配对码 / Setup ID，使用 HomeSpan 的配对流程，不在源码写死通用 111-22-333，不把真实配对数据提交 Git。配对码只在本机已认证网页或受控串口流程显示；二维码本地生成，不把含配对信息的内容提交在线二维码服务。[HomeSpan 配对二维码说明](https://github.com/HomeSpan/HomeSpan/blob/master/docs/QRCodes.md)

HomeKit 配对存储与 `pixeldesk` 的 Wi-Fi / 天气配置、LittleFS 图案分开。未来“解除 HomeKit 配对”只删除配对关系，普通升级不清 NVS，不擦 Flash，不格式化图案分区。测试环境固定 accessory / service ID，避免升级后家庭自动化引用变化。

## 7. 为什么本方案暂不首选 Matter

当前官方 Arduino Matter 文档已列出原 ESP32 的 Matter-over-Wi-Fi / on-network 能力，不能说 ESP32-32D 完全不支持 Matter。但它没有 Thread 无线能力，不能当成 ESP32-C6 的 Thread 配件直接使用；当前项目固定的 Core / 预编译库能力与内存占用也需要单独验证。

换 Matter 也没有解决“没有 Apple 家庭中枢”的条件：Apple 官方要求添加 Matter 配件时设置家庭中枢。本方案因此先走适配现有 Arduino 结构的 HomeSpan 路线，未来如要跨 Apple / Google / Alexa 生态，再另做 Matter 可行性验证。[Espressif Arduino Matter 文档](https://docs.espressif.com/projects/arduino-esp32/en/latest/matter/matter.html)、[Apple 中枢与 Matter 说明](https://support.apple.com/en-us/102557)

## 8. 实施与验收顺序

1. 准备并确认家庭中枢，iPhone、中枢与 ESP32 在可互通的家庭网络；ESP32 用 2.4GHz，iPhone 不必固定在同一频段，但局域网组播与设备发现必须互通。
2. 第一版仅测灯板开关、亮度、手动覆盖与计划边界；不接入传感器。
3. 测网页 / 旋钮 / 家庭 App 的双向同步、0% 恢复、功率限制、断电重启、Wi-Fi 断开与重连，检查 main 无主题版仍可回退且保留普通设置。
4. 确认峰值内存后，第二版加入室外传感器，验证负温度、AQI 0、缺数据、缓存过期、空气接口失败、超出 HomeKit 范围以及 22:00 / 午夜。
5. 连续运行至少 48 小时，再测多次解绑 / 重新配对、固件升级及图案上传，确认无需擦 Flash。

没有完成上述原型和设备验证之前，网页只展示“方案 / 待实现”，不展示假配对成功状态或可扫描的假二维码。
