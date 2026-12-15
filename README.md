# unifying-nrf52-demo

用 nRF52840 / nRF52833 模拟一个罗技 Unifying 无线键盘：与 Unifying 接收器（USB dongle）配对后，在 Logitech Unifying 软件里显示为一个正常设备，并周期性注入按键。

## 当前功能

- 完整走通 Unifying 配对流程，设备名显示为 `NRF52 KB`
- Unifying 软件中状态为“活动”，电池可读、固件版本可读（`001.000.00001`）
- 连接建立后每 5 秒发送一次 Left Ctrl 按下/释放
- 配对信息（地址、AES 密钥、计数器）掉电保存，复位后自动重连
- 通过 RTT 发送 `PAIR` 可强制重新配对；nRF52840 上还支持 USB 串口

## 硬件与依赖

| 项目 | nRF52840 | nRF52833 |
|---|---|---|
| 主控 | Adafruit Feather nRF52840 | Adafruit Feather nRF52833 Express |
| Flash / RAM | 1 MB / 256 KB | 512 KB / 128 KB |
| SoftDevice | S140 v6.1.1 | S140 v7.2.0（SDK 自带） |
| 日志与命令 | RTT + USB CDC | 仅 RTT（无 USB CDC） |
| 配对 journal 基址 | `0xEB000` | `0x6B000` |
| ESB SDK config | `pca10056` | `pca10100` |

| 通用项 | 值 |
|---|---|
| 框架 | Arduino（adafruit nRF52 BSP） |
| SDK | nRF5 SDK 17.1.0，仅使用 `proprietary_rf/esb`、`libraries/util`、`libraries/delay` |
| 射频 | Nordic Enhanced ShockBurst（ESB），PTX 模式 |

**配置用 `src/config_unify.h`，每个芯片一个文件、不做条件判断**：
- `src/config_unify.h` —— 当前是 nRF52833 配置
- `src/config_unify_840.h` —— nRF52840 配置

切换芯片只需把对应文件覆盖成 `config_unify.h`：
```bash
cp src/config_unify_840.h src/config_unify.h   # 切到 52840
cp src/config_unify_833.h src/config_unify.h   # 切回 52833（见下）
```
为方便切回 52833，建议把当前 52833 配置另存一份 `src/config_unify_833.h`（与 `config_unify.h` 内容相同）。`run.sh` 会读取 `config_unify.h` 里的 `UNIFY_CHIP` 来选择编译宏、linker、协议栈和烧录参数；源码也通过它得到 journal 基址与 USB 日志开关。不需要改编译命令，也不依赖 PlatformIO。两个芯片的 linker 脚本副本在 `boards/` 下，均已预留两页给 journal。

52833 的 `full` 模式直接烧录 SDK 自带的 `s140_nrf52_7.2.0_softdevice.hex`（`components/softdevice/s140/hex/`），而不是从 Feather bootloader（内置 7.3.0）里提取，保证协议栈是 7.2.0。编译期 BSP core 用的 SoftDevice API 头仍是 7.3.0（API 向后兼容，仅头文件，不影响烧录的协议栈版本）。

52833 构建不使用 TinyUSB：BSP 的 `SPI.cpp` 无条件 include `Adafruit_TinyUSB.h`、`Uart.cpp` 无条件引用 `Serial`，所以 `boards/stub/` 提供了 TinyUSB 空头和一个空的 `Serial` 占位对象（注入声明头 + `src/uart_bridge.cpp` 定义），让 BSP core 在不启用 USB/UART 的情况下也能编译链接。实际日志与 PAIR 命令全部走 RTT。

构建只用 `run.sh`（及 52833 快捷入口 `run833.sh`），芯片型号由 `src/config_unify.h` 里的 `UNIFY_CHIP` 决定。需要把 SDK / BSP 路径指向本机实际位置：脚本顶部用环境变量 `NRF5_SDK`、`BSP_DIR`、`CMSIS_DIR`、`PACKAGES_DIR` 覆盖默认值。

## 目录结构

```
src/
  config_unify.h        当前生效的配置（由 833/840 配置文件覆盖而来）
  config_unify_833.h    nRF52833 配置备份
  config_unify_840.h    nRF52840 配置
  main.cpp              应用状态机：启动、配对恢复、连接、按键注入
  esb/                  ESB 射频层
    glue.cpp            协议栈与 ESB 之间的适配层（收发、地址、信道、时间）
    esb_driver.c        Nordic ESB 驱动实例，含 RADIO/SWI 中断处理
  uart_bridge.cpp       52833 上的 Serial 占位（仅满足 BSP core 编译）
  demo_log.h            RTT / 串口日志封装
  pair/                 配对信息持久化
    pair_store.h        Flash 记录结构与 journal（含 CRC）
    pair_flash.h        记录/页布局到 Flash 层的薄适配
  flash/                可替换的 Flash 硬件层
    flash.h             nRF NVMC 读写/擦除原语（集成时替换这里）
  aes/                  加密解密
    aes.c/.h/.hpp       软件 AES-128（tiny-AES-c，支持 ECB/CBC/CTR）
    unifying_aes.c/.h   Unifying 专用：密钥反混淆、nonce/IV、明文打包
  unifying/
    unifying.h/.c       高层流程：配对、连接、接收、tick/loop 调度
    unify-send.h/.c     发送侧：底层发送、配对请求、保活、HID++ 应答、按键/鼠标
    unifying_state.*    运行状态、缓冲区、地址/信道设置
    unifying_data.*     各协议报文的结构定义与打包/解包
    unifying_const.*    协议常量、信道表、配对地址
    unifying_utils.*    校验和、大小端转换、跳频计算
    unifying_buffer.*   静态环形缓冲区
    unifying_error.*    错误码
```

## 设计说明

### 1. 协议分层

协议栈和硬件之间用一组回调解耦。`unifying_interface_init()` 注册 7 个函数：

```
transmit_payload / receive_payload / payload_available / payload_size
set_address / set_channel / time
```

这样 `src/unifying/` 里的协议代码完全不依赖 Nordic SDK，替换无线芯片时只需要重写 `src/esb/glue.cpp`。时间也抽象成回调，便于移植和模拟测试。

发送和接收各有一个**静态环形缓冲区**（容量 8）。协议层把待发包 push 到 TX 缓冲区，把收到的包 push 到 RX 缓冲区，主循环里的 `unifying_tick()` 负责调度发送和应答。这样 PAIR/连接这类需要多轮往返的流程可以用 `unifying_loop()` 同步跑完，而正常运行时的保活和按键注入又不阻塞主循环。

### 2. 射频参数与跳频

ESB 配置在 `src/esb/esb_driver.c`：

- 2 Mbps、CRC16、5 字节地址、PTX 模式
- 重传 15 次、间隔 1 ms（默认值是 3 次 / 250 μs，改大是为了接收器扫描信道时能可靠收到）

地址处理有个细节：Unifying 的地址是 5 字节，前 4 字节在 nRF 里需要反转后再写入 `BASE0`（因为 Nordic 的 `addr_conv` 会反转），第 5 字节作为 pipe prefix。这个转换在 `glue_set_address()` 里完成。

Unifying 的信道是 25 个频点（2405 + 3n MHz，n=0..24）。本项目**不是持续跳频**，而是“失败才跳”：`unifying_transmit()` 发送失败时调用 `unifying_next_channel()` 切到下一个频点重试；成功后停留在当前信道。连接阶段 `unifying_connect()` 会遍历全部 25 个信道发短唤醒包，直到收到 ACK。

协议里还定义了 11 个“配对专用信道”（`unifying_pairing_channels`），但当前实现没有使用它们，配对时走的是同一套 25 信道顺序跳。实测配对可以成功，只是效率略低。

### 3. 配对与加密

`unifying_pair()` 实现四步配对：

1. 请求 1：上报产品 ID、设备类型、随机数、名称等
2. 请求 2：上报 crypto / serial / capabilities
3. 请求 3：上报设备名（`NRF52 KB`）
4. 请求 4：pair complete，之后从接收器下发的 material 中解出 AES 密钥

密钥通过 `unifying_deobfuscate_aes_key()` 反混淆得到，之后所有按键包用 AES-128 CTR 加密。计数器 `aes_counter` 必须单调递增且与接收器同步，否则接收器会丢包。

### 4. 配对信息持久化

`src/pair/pair_store.h` 用 Flash 的一页保存地址、密钥和下一计数器，并带 CRC 校验；`src/pair/pair_flash.h` 只负责把记录/页布局映射到 Flash 地址，真正的 NVMC 读写在 `src/flash/flash.h`。**集成到别的平台时只需替换 `src/flash/flash.h`**（提供 `read/erase/write` 三个原语），`pair/` 和 `unifying/` 不用动。每次发按键前会检查计数器余量，不足时预留新的一段。两个芯片的 linker 脚本副本在 `boards/` 下，已把文件系统起点下移两页给 journal，避免和 BSP 的 LittleFS 冲突（52840 到 `0xEB000`，52833 到 `0x6B000`）。

每次上电 `startConnection(false)` 会扫描 Flash：有有效记录就恢复地址/密钥/计数器并直接重连；没有才进入配对流程。

### 5. HID++ 1.0 应答

接收器会把主机侧发来的 HID++ 查询通过 ACK payload 转发给设备。`unifying_tick()` 发现 RX 缓冲区非空时调用 `unifying_hidpp_1_0()` 生成响应。

原实现对所有查询都回 `Invalid SubID`，导致 Unifying 软件显示“电池未知 / 固件 000.000.00000”，甚至判定设备非活动。现在实现了：

| 子 ID | 寄存器 | 响应 |
|---|---|---|
| `0x81` GET_REGISTER | `0x07` | 电池状态：满电、放电中 |
| `0x81` GET_REGISTER | `0x0D` | 电池百分比：100% |
| `0x81` GET_REGISTER | `0xF1` | 固件版本，按 `params[1]` 分段返回，显示为 `001.000.00001` |
| `0x81` GET_REGISTER | 其它 | 回显寄存器地址 + 全 0，保持确认 |
| `0x80` SET_REGISTER | — | 回显写入的参数 |
| 其它子 ID | — | 错误响应 |

响应报文用 `unifying_hidpp_1_0_short_init()` 打包，但设备到接收器方向的 report ID 是 `0x50`（不是请求方向的 `0x10`）。修改 report 后必须重新计算校验和：`unifying_checksum()` 是“对所有字节取负和”，结果放在最后一字节。原代码漏掉了这一步，可能导致响应被接收器丢弃。

### 6. 保活与按键注入

`unifying_tick()` 在 TX 缓冲区为空时自动排入一个 keep-alive 包（5 字节，帧类型 `0x40`），间隔为 `timeout × 0.875`。键盘默认 timeout 是 20，所以约每 17.5 ms 发一次，接收器据此判断链路在线。

主循环里每 5 秒通过 `unifying_encrypted_keystroke()` 发送一次 Left Ctrl 按下，然后释放。计数器在每次发送前预留，避免 ACK 丢失导致计数器不同步。

## 构建与烧录

先用 `cp` 把需要的芯片配置覆盖成 `src/config_unify.h`（当前为 `52833`，切 52840 用 `cp src/config_unify_840.h src/config_unify.h`），然后：

```bash
./run.sh build   # 编译，产物在 build/<芯片>/firmware.hex
./run.sh flash   # 编译并用 J-Link 烧录 application
./run.sh full    # 合并 MBR + SoftDevice + application 后烧录
                 #  52833 合并的是 S140 7.2.0
./run833.sh build|flash|full   # 同 run.sh（快捷入口，芯片仍由 config_unify.h 决定）
```

`run.sh` 会读取 `config_unify.h` 选择芯片，并检查 SDK 路径和 linker 脚本，失败时直接报错退出。J-Link 路径可用 `JLINK_EXE` 环境变量覆盖。

## 使用与调试

- 上电后打开 RTT 或串口（115200），看到 `Connect OK` 表示链路建立
- 要重新配对，在 RTT/串口输入 `PAIR`（或 `P`），设备会清空连接并进入配对流程；此时需要在 Unifying 软件里点击“配对新设备”
- 配对阶段的统计通过 `report_pairing_tx()` 打印，关键字段：
  - `ack` / `noAck` / `timeout`：射频收发是否健康
  - `channelSets`：切信道次数，持续上涨说明一直在跳却拿不到 ACK
  - `replies`：收到的应答包数量
- 正常运行每 5 秒打印一次 `Left Ctrl released`，配合 RTT 时间戳可以观察链路是否稳定

## 已知限制

- 只模拟键盘，没有实现鼠标、多媒体键等其它 HID 报告
- 不支持 HID++ 2.0；Unifying 软件中部分高级设置功能不可用
- 跳频是顺序遍历而非伪随机，强干扰环境下抗干扰能力不如原装设备
- 配对专用信道表定义了但未启用
- 发射功率使用 ESB 默认值 `0 dBm`，未针对功耗做优化
