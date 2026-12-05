# PvZ-Portable

<div align="center">
  <img src="icon-readme.png" alt="PvZ-Portable" width="450">
  <br>
  <a href="https://deepwiki.com/wszqkzqk/PvZ-Portable"><img src="https://deepwiki.com/badge.svg" alt="Ask DeepWiki"></a>
</div>

[English](README.en.md) | **简体中文**

**PvZ-Portable** 是《植物大战僵尸：年度版》的跨平台 C++20 重写版，由社区驱动开发，目标是在现代桌面、移动、主机和网页平台上还原这款经典游戏。

📦 **原生构建：** Windows、Linux、macOS、Android、iOS 和 Nintendo Switch 的预编译包见 [Releases](https://github.com/YuleBest/PvZ-Portable/releases) 页面。

🌐 **不想安装？** [直接在浏览器里试玩 WebAssembly 版](https://wszqkzqk.github.io/PvZ-Portable/pvz-portable.html)（仍需自备游戏数据文件）。

> **重要提示**
> - **需要游戏素材：** 本仓库不含 PopCap Games 或 Electronic Arts 拥有版权的任何素材（图形、音频、字体）。要运行游戏，你必须提供合法购买的《植物大战僵尸：年度版》中的 `main.pak` 和 `properties/` 文件夹（[Steam](https://store.steampowered.com/app/3590/Plants_vs_Zombies_GOTY_Edition/) / [EA](https://www.ea.com/games/plants-vs-zombies/plants-vs-zombies)）。
> - **净室实现：** 代码库是基于公开的社区研究资料（[植物大战僵尸吧](https://tieba.baidu.com/f?ie=utf-8&kw=%E6%A4%8D%E7%89%A9%E5%A4%A7%E6%88%98%E5%83%B5%E5%B0%B8)、[PvZ Wiki](https://wiki.pvz1.com/doku.php?id=home)、[PvZ Tools](https://pvz.tools/memory/)）手工重写的。原作者（`wszqkzqk`）从未对原始二进制做过逆向工程，也不接受直接来自逆向工程的代码。
> - **非商业与教育用途：** 本项目出于教育目的开发，聚焦跨平台移植、引擎现代化和多架构兼容。它与 PopCap Games 和 Electronic Arts 没有任何关联，也未获其授权或认可。

---

## 特性一览

### 图形、音频与玩法
- **SDL3 + OpenGL ES 2.0 后端：** 使用 OpenGL ES 2.0，并自动回退到桌面 OpenGL 2.1+。由于 GLES 2.0 是桌面 GPU 驱动、移动芯片、WebGL 和主机都原生支持的公共子集，渲染器无需额外包装依赖即可在任何平台运行（如需要，仍可用 [ANGLE](https://chromium.googlesource.com/angle/angle) 把调用转译到 DirectX、Metal 或 Vulkan）。
- **可缩放窗口：** 支持自由调整窗口大小和全屏缩放，摆脱原版的固定分辨率限制。
- **原汁原味的 MO3 音乐与音效：** 由 `SDL3_mixer` 和 `libopenmpt` 驱动，精确播放原版的 `.mo3` 追踪器模块音轨和音效。
- **可解锁的隐藏页面：** 恢复了原版中隐藏的小游戏页面。解锁方法：打开小游戏、解谜或生存模式的选择界面，快速连续点击空白区域 5 次。
- **确定性回放系统：** 把游玩过程录制成紧凑的 `.dmo` 文件，并可确定性地回放，用于调试或回归测试。

### 可移植性与架构支持
- **32 位与 64 位多架构：** 在 `i686`、`x86_64`、`aarch64`、`riscv64`、`loongarch64` 等架构上原生运行。
- **字节序无关设计：** 同时支持小端和大端系统，包括跨字节序的存档兼容（大端支持按设计实现，但未在实体硬件上测试）。
- **现代 C++20 基础：** 使用 `std::thread`、`std::filesystem`、统一的内部 UTF-8 字符串处理，并在所有操作系统上完整支持 Unicode 文件路径。
- **低内存模式：** 可选的 `LOW_MEMORY` 构建模式会关闭资源预缓存，面向内存受限的主机目标。

### 存档与素材兼容
- **原版存档兼容：** 直接读写原版 PC 年度版的全局存档文件（`users.dat`、`user*.dat`，涵盖冒险进度、金币、禅境花园、成就等），同时以向后兼容的方式修复了 2038 年时间戳溢出问题。
- **跨平台关卡中途存档（`.v4`）：** 用结构化的 TLV 存档格式替代原版脆弱的原始内存 `.dat` 转储，可在操作系统、编译器和 32/64 位 CPU 架构之间自由转移，并附带 YAML 导出/导入工具。
- **多语言素材支持：** 可使用英文、中文、德文、西班牙文、法文和意大利文的官方年度版素材包。

---

## 作弊器与辅助功能

本分支在上游基础上加入了一套**作弊器与信息显示功能**。所有功能都无需 `-cheat` 参数或 `PVZ_DEBUG` 编译选项，在正式构建中即可使用。

功能可通过两种方式控制：**键盘快捷键**和**网页控制面板**（见下文）。

### 网页控制面板

**网页面板默认开启**，启动游戏后用浏览器打开 `http://127.0.0.1:8730` 即可。这样安卓等无法传递启动参数的平台也能直接使用。

```bash
./pvz-portable                      # 默认：监听 127.0.0.1:8730
./pvz-portable -listen 0.0.0.0      # 允许局域网设备（如另一台电脑）访问
./pvz-portable -webport 9000        # 自定义端口
./pvz-portable -noweb               # 关闭网页面板（例如端口被占用时）
```

面板分为六组：

| 分组 | 内容 |
| :--- | :--- |
| **本局阵容** | 关卡信息、可选植物（阳光消耗 / 理论 DPS）、僵尸阵容（数量 / 血量 / 速度） |
| **辅助显示** | 血条与数值、子弹伤害值、伤害飘字、植物倒计时、出怪预测、显示名称、僵尸移速、DPS 与阳光效率 |
| **资源与种植** | 自动捡阳光、自动捡金币、无限阳光、种植不消耗阳光、种植无冷却、显示种植冷却 |
| **战斗** | 植物无敌、暂停刷怪、游戏倍速（1-32x） |
| **立即动作** | +1000 金币、清场、清墓碑、直接通关 |
| **AI 推荐阵容** | 填入 OpenAI 兼容 API 后，让大模型根据本局数据推荐植物 |
| **存档同步** | WebDAV 双向同步存档 |

面板同时实时显示游戏状态：阳光、关卡、波次、僵尸数、植物数、金币、当前场景。

配置（开关状态、倍速、AI 与 WebDAV 设置）会自动保存到存档目录下的 `cheats.cfg`，下次启动自动恢复。

> **安全说明：** HTTP 线程只读写 `std::atomic` 变量，不跨线程触碰游戏对象；所有游戏状态变更都在主线程执行。默认只监听本机；开启局域网监听时请注意同网段设备都能访问。AI 的 API Key 与 WebDAV 密码会以明文保存在 `cheats.cfg`，如有顾虑可用 `-noweb` 并在共用机器上避免使用。

> **安全说明：** HTTP 线程只读写 `std::atomic` 变量，不跨线程触碰游戏对象；所有游戏状态变更都在主线程执行。默认只监听本机，开启局域网监听时请注意同网段设备都能访问。

### 键盘快捷键

| 按键 | 功能 | 说明 |
| :--- | :--- | :--- |
| `F1` | 自动捡阳光 | 阳光一出现就收集，不等落地 |
| `F2` | 显示血条与数值 | 僵尸和植物头顶显示血条与「当前/最大」数值 |
| `F3` | 游戏倍速 | 循环 1x → 2x → 4x → 8x → 16x → 32x |
| `F4` | 子弹伤害值 | 飞行中的子弹上方显示伤害 |
| `F5` | 伤害飘字 | 命中时飘出 `-20` 这样的实际伤害数字 |
| `F6` | 显示种植冷却 | 种子卡片上显示剩余冷却，精确到 0.1 秒 |
| `F7` | 无限阳光 | 每帧补满到 9990；老虎机与水族馆关卡自动停用 |
| `F8` | 种植无冷却 | 卡片种下后立即可用 |
| `F9` | 种植不消耗阳光 | 独立开关，小游戏关也可用 |
| `F10` | 植物倒计时 | 土豆地雷武装、大嘴花咀嚼、玉米炮装填、磁力菇充能、一次性植物引信、向日葵产出、射手攻击间隔 |
| `F11` | 出怪预测 | 显示下一波的僵尸类型与数量 |
| `F12` | 植物无敌 | 每帧回满血量 |

### 功能说明与限制

**信息显示**
- **血条与数值：** 僵尸血量按「本体 + 头盔 + 护盾」合计。Boss 血量已由游戏顶部进度条显示，不重复画。
- **伤害飘字：** 显示的是**实际造成的伤害**（命中前后总血量差），不是子弹的名义伤害，因此护盾和头盔的吸收都计入。
- **植物倒计时：** `mStateCountdown` 是多植物共用字段，必须按植物类型与状态分支判断，不能只看字段值。
- **出怪预测：** 僵尸**类型**在关卡初始化时就固化，可准确预测；**行号**是刷怪瞬间用全局随机数抽取的，无法提前得知，因此只显示类型与数量。
- **僵尸移速：** 单位「格/s」，公式 `|mVelX| × 1.25`（1 格 80 像素、1 tick 10 毫秒）。读报僵尸暴走、雪橇车连续减速等变速情况自动反映。进食或被定身时显示 0，冰冻时乘 0.4。
- **DPS 与阳光效率：** 采用 500 tick（5 游戏秒）滑动窗口，用游戏时间而非真实时间，因此 32 倍速下数值仍有可比性。阳光单位为「阳光/min」。
  - 秒杀路径（樱桃炸弹、毁灭菇、火爆辣椒对普通僵尸，以及大嘴花、缠绕水草、割草机）走 `DieWithLoot()` 不经 `TakeDamage`，**不计入 DPS**。

**作弊功能**
- **无限阳光：** 老虎机与水族馆把阳光当分数用，强制补满会立即触发通关奖励，因此这两关自动停用。网页面板会显示「本关已自动停用」。副作用：会触发 SunnyDays 成就、9990 会写入存档。
- **清场：** 使用 `RemoveAllZombies()`，对 Boss、蹦极、雪橇车均有效。注意末波清场会自动判胜。
- **清墓碑：** 移除所有墓碑与弹坑。副作用：会减少墓碑冒出僵尸的数量（等于降低难度）；Whack-a-Zombie、Grave Danger、生存夜间模式会重新生成墓碑，因此清除不是永久的。
- **直接通关：** 禅境花园、智慧树、生存无尽没有通关概念，会被拒绝。

**字体限制**
所有内置字体的字形表都**没有「秒」和「钟」字**，因此速度单位用「格/s」、阳光效率用「阳光/min」。

### AI 推荐阵容

在网页面板填入 **OpenAI 兼容**接口的地址、Key 与模型名，点击「生成推荐」，程序会把本局数据发给大模型，返回推荐的植物组合与理由。

- 发送的数据：关卡信息（关卡号、昼夜/泳池/雾/屋顶/墓碑、行数、波数、槽位数）、可选植物（阳光消耗、冷却、生命值、伤害、理论 DPS、夜行/水生标记）、僵尸阵容（类型、数量、本体/头盔/护盾/飞行血量、速度区间、随机权重）
- 返回内容：每株推荐植物及理由、整体策略说明，可展开查看模型的思考过程
- 支持 `https://`（TLS 用 OpenSSL 静态链接，证书链与主机名都校验）与 `http://`
- 可选「思考强度」参数（`low` / `medium` / `high`），取决于接口是否支持
- 推荐结果按植物 **id** 匹配游戏内名称，避免模型返回的名称与游戏不一致
- 请求在独立线程执行，不会卡住游戏或网页面板

**限制：** Windows 与 WebAssembly 构建不支持（缺少 POSIX socket，网页面板本身也不可用）。

### 存档同步（WebDAV）

在网页面板填入 WebDAV 地址、用户名与密码，点击「同步存档」，即可在多台设备之间同步存档。

同步规则：
- **本地较新** → 上传到云端
- **云端较新** → 拉取到本地
- **只在一边存在** → 传输到另一边
- 两边时间在 2 秒容差内视为相同，跳过（HTTP 时间是秒级精度）

同步内容为存档目录下的 `userdata/`（`user1.dat`、`users.dat`、`game1_0.v4` 等）；勾选「同时同步作弊器配置」会把 `cheats.cfg` 也一并同步。云端目录不存在时会自动创建（默认 `PvZPortable`）。

面板会显示本地存档摘要（关卡、金币、通关次数），同步完成后列出每个文件的处理结果。

**注意事项：**
- 游戏在**关卡进行中**时会拒绝同步，避免与游戏自己的存档写入冲突。请先回到主菜单再同步。
- 同步是整文件覆盖，不做合并。两台设备都改过同一存档时，以时间较新的一方为准。
- 首次同步会把本地存档全部上传，请确认云端目录使用正确。

---

## 支持的平台

| 平台 | 资源与数据位置 | 状态 |
| :--- | :--- | :--- |
| **Linux** | 可执行文件目录（资源）；用户应用数据目录（存档/缓存） | 完全支持 |
| **Windows** | 可执行文件目录（资源）；用户应用数据目录（存档/缓存） | 完全支持 |
| **macOS** | 可执行文件目录（资源）；用户应用数据目录（存档/缓存） | 完全支持 |
| **BSD 家族** | 可执行文件目录（资源）；用户应用数据目录（存档/缓存） | 支持（已在 FreeBSD 上验证） |
| **Haiku** | 可执行文件目录（资源）；用户应用数据目录（存档/缓存） | 部分可用（无音乐） |
| **Android** | `Android/data/io.github.wszqkzqk.pvzportable/files/` | 完全支持 |
| **iOS / iPadOS** | 应用 Documents 目录（通过 iOS 文件 App / Finder） | 支持（需侧载未签名 IPA） |
| **Web (WASM)** | 浏览器 IndexedDB（存档）；资源在运行时本地加载 | 完全支持（需要 HTTP 服务器） |
| **Nintendo Switch** | `sdmc:/switch/PvZPortable` | 实体机可用（Kenji-NX 启动即崩） |

---

## 开始使用

### 游戏素材与版本兼容

你需要合法购买的《植物大战僵尸：年度版》中的 `main.pak` 和 `properties/` 文件夹（也可以用解包后的资源文件替代 `main.pak`）。

PvZ-Portable 主要针对 **年度版 1.2.0.1073（英文，PopCap 独立发行版）** 设计和测试，推荐使用这个版本以获得最佳的开箱体验。

其他官方版本，包括 **Steam 年度版 1.2.0.1096** 和**非英文年度版**（`1.2.0.1093` 德/西/法/意，或基于 1.2.0.1073 的 `1.1.0.1056` 中文版），也完全可玩，玩法机制完全相同。由于这些版本重命名了少量 XML 字符串键，你可能会注意到轻微的界面文字差异，除非生成兼容覆盖文件：

```bash
python3 scripts/make-compat-overrides.py "/path/to/main.pak"
```

该脚本会在 `main.pak` 旁边的 `properties/` 目录内生成 `pvz-portable.xml`（用 `-o` 指定自定义输出路径，或用 `--force` 覆盖已有文件）。

<details>
<summary>非 1.2.0.1073 英文素材在无覆盖文件时的已知文字差异（点击展开）</summary>

| 问题（仅非 1.2.0.1073 英文） | 原因 |
| :--- | :--- |
| **图鉴蓝色描述文字缺失** | 在 1.2.0.1096 中，介绍段落从 `[XXX_DESCRIPTION]` 拆分成了 `[XXX_DESCRIPTION_HEADER]`，而 1.2.0.1073 引擎不读取后者。 |
| **「重新开始」按钮文字缺失** | `[RESTART_LEVEL]` 在 1.2.0.1096 中被重命名为 `[RESTART_LEVEL_BUTTON]`。 |
| **未遇到的僵尸显示 `???`** 而非「（尚未遇到）」 | `[NOT_ENCOUNTERED_YET]` 在 1.2.0.1096 中被改成了 `???`，旧文本移到了 `[NOT_ENCOUNTERED_YET_DESCRIPTION]`。 |
| **疯狂戴夫出售植物的价格显示为实际值的 1/10** | 在 1.2.0.1073 中，`[CRAZY_DAVE_1700]` 在 `{SELL_PRICE}` 后附加了一个字面量 `0`（`${SELL_PRICE}0`），因为引擎传入的是 `price / 10`。在 1.2.0.1096 中这个尾随的 `0` 被移除了。 |
</details>

### 桌面（Linux、Windows、macOS、BSD 等）

把 `main.pak` 和 `properties/` 文件夹放在与 `pvz-portable` 可执行文件相同的目录中。默认情况下，游戏按可执行文件所在目录解析只读资源，因此你可以在任意工作目录下启动它。

每个用户的可写文件单独存放在操作系统的标准应用数据目录下的 `io.github.wszqkzqk/PvZPortable` 中：
- **Linux：** `~/.local/share/io.github.wszqkzqk/PvZPortable/`
- **Windows：** `%APPDATA%\io.github.wszqkzqk\PvZPortable\`
- **macOS：** `~/Library/Application Support/io.github.wszqkzqk/PvZPortable/`

在该目录中，游戏维护：
- `userdata/`：玩家存档与关卡中途存档文件。
- `cache64/`（64 位构建）或 `cache32/`（32 位构建）：编译后的动画与定义数据的本地启动缓存。它们使用原生内存布局，不应跨机器共享；如果缓存或模式检查失败，游戏会自动从源素材重新编译。
- `registry.regemu`：持久化的游戏设置。

### Android

从 [Releases](https://github.com/YuleBest/PvZ-Portable/releases) 下载预编译的 `arm64-v8a` APK（或为其他 ABI 从源码构建）。需要 Android 7.0+。

1. **首次启动：** 安装并打开 APK。未检测到素材时，会自动打开资源导入界面。
2. **导入素材：** 选择以下之一：
   - 包含 `main.pak` 和 `properties/` 的 ZIP 压缩包（位于压缩包根目录，或在单个顶层文件夹内如 `PvZ/main.pak`），或
   - 包含 `main.pak` 和 `properties/` 的目录。
3. 导入完成后点击 **Start Game**。
4. **之后管理数据：** 长按启动器中的应用图标并选择 **Manage Data**，可重新导入资源或导入/导出存档文件。

*说明：*
- 所有文件都存放在 `Android/data/io.github.wszqkzqk.pvzportable/files/` 下。导入导出使用 Android 存储访问框架（SAF），因此不需要广泛的存储权限。
- Android 构建通过 SDL3 的触摸转鼠标映射保留了桌面版的 4:3 宽高比和鼠标驱动的交互模型，没有针对移动端重新设计界面。

### iOS / iPadOS

从 [Releases](https://github.com/YuleBest/PvZ-Portable/releases) 下载未签名的 IPA，或通过 `ios/build-ios.sh` 构建。需要 iOS 16.4+（`arm64`）。

1. **侧载 IPA：** 使用 [AltStore](https://altstore.io/)、[TrollStore](https://github.com/opa334/TrollStore) 或 Xcode 配合免费 Apple ID 安装（注意免费 Apple ID 的签名 7 天后过期，而 TrollStore 安装是永久的）。
2. **复制游戏素材：** 打开 iOS **文件** App（或桌面上的 Finder / iTunes 文件共享），把 `main.pak` 和 `properties/` 文件夹复制到 **PvZ Portable** 的 Documents 目录。

### 网页（浏览器 / WebAssembly）

1. 打开[在线 WebAssembly 播放器](https://wszqkzqk.github.io/PvZ-Portable/pvz-portable.html)。
2. 从 ZIP 压缩包或包含 `main.pak` 和 `properties/` 的文件夹加载游戏素材，然后点击 **Start Game**。
   - 所有素材都在你的浏览器本地处理，绝不会上传到任何服务器。
   - 存档存放在浏览器 IndexedDB 中，可用界面上的控件以 ZIP 压缩包形式导出或导入。

要自托管 WebAssembly 构建，从 [Releases](https://github.com/YuleBest/PvZ-Portable/releases) 下载 WASM 压缩包并通过 HTTP 提供服务（例如 `python3 -m http.server`）。由于浏览器安全限制，直接用 `file://` 打开 `.html` 文件无法工作。

---

## 存档数据与转换工具

PvZ-Portable 在 `userdata/` 内使用两类存档文件：

1. **全局用户数据（`users.dat`、`user1.dat` 等）**
   - 存储玩家档案、冒险进度、金币、禅境花园植物和商店购买记录。
   - 使用显式字段序列化，在所有平台上都与原版 PC 年度版直接兼容。

2. **关卡中途存档（`game1_0.v4` 等）**
   - 在关卡中选择「保存并退出」时创建。
   - **`.v4`（默认，可移植）：** 使用类型-长度-值（TLV）标签逐字段序列化游戏对象。你可以在 Windows、Linux、macOS、Android、iOS、Web 和 Switch 之间自由复制 `.v4` 文件，跨 32/64 位和不同 CPU 架构均可。
   - **`.dat`（旧版）：** 原版的关卡中途存档格式直接把原始 C++ 结构体转储到磁盘，在不同架构、指针大小或编译器之间会损坏。PvZ-Portable 仍会作为回退加载旧版 `.dat` 存档，并自动迁移到 `.v4`。

### 查看与编辑 `.v4` 存档

仓库包含 `scripts/pvzp-v4-converter.py`，用于查看关卡中途存档或在它与可读的 YAML 之间转换：

```bash
# 查看基本关卡统计（波次、阳光、植物/僵尸数量等）
python3 scripts/pvzp-v4-converter.py info ~/.local/share/io.github.wszqkzqk/PvZPortable/userdata/game1_13.v4

# 把二进制 .v4 存档导出为 YAML 以便查看或编辑
python3 scripts/pvzp-v4-converter.py export ~/.local/share/io.github.wszqkzqk/PvZPortable/userdata/game1_13.v4 level.yaml

# 把修改后的 YAML 重新导入为 .v4 存档（请先备份原文件！）
cp ~/.local/share/io.github.wszqkzqk/PvZPortable/userdata/game1_13.v4 ~/.local/share/io.github.wszqkzqk/PvZPortable/userdata/game1_13.v4.bak
python3 scripts/pvzp-v4-converter.py import level.yaml ~/.local/share/io.github.wszqkzqk/PvZPortable/userdata/game1_13.v4
```

---

## 命令行参数

`-flag <value>` 和 `-flag=<value>` 两种语法都支持：

### 路径覆盖
- `-resdir <路径>`：设置只读游戏素材（`main.pak` 和 `properties/`）所在目录。
- `-savedir <路径>`：覆盖可写数据（存档、缓存、设置、截图）所用目录。

### 网页控制面板
面板默认开启，以下参数用于覆盖默认行为：
- `-web`：显式开启（与默认行为相同，保留用于兼容旧脚本）。
- `-noweb`：关闭网页面板。
- `-listen <地址>`：绑定地址，默认 `127.0.0.1`；设为 `0.0.0.0` 可让局域网设备访问。
- `-webport <端口>`：覆盖默认端口 `8730`。

### 录制与回放游玩过程
演示文件（`.dmo`）记录确定性的输入和随机数状态，用于调试和回归测试。自动命名的录制文件会写到当前工作目录：
- `-record [<路径>]`：把本次游玩录制为 `pvzp-YYYYMMDD-HHMMSS[-N].dmo`，或录制到指定的 `<路径>`。
- `-recnum <N>`：录制新的一次游玩，并只保留最近 `N` 个自动命名的 `pvzp-*.dmo` 文件（自定义命名的文件不受影响）。
- `-play [<路径>]`：回放最近的 `pvzp-*.dmo` 文件，或指定的 `<路径>`。
- `-playnum <N>`：回放第 `N` 个最近的自动命名 `pvzp-*.dmo` 录制（`1` 表示最新）。

---

## 从源码构建

### 依赖

- **构建系统：** `CMake`（>= 3.12）、`Ninja`
- **编译器：** 支持 C++20 的编译器和标准库（`GCC`、`Clang` 或 `MSVC`）
- **库：** `SDL3`（>= 3.2.12）、`SDL3_mixer`、`libopenmpt`、`libpng`、`libjpeg-turbo`、`zlib`
- **图形 API：** `OpenGL ES 2.0` 或 `OpenGL 2.1+` 头文件/驱动

按平台安装依赖：

- **Arch Linux：**
  ```bash
  sudo pacman -S --needed base-devel cmake libjpeg-turbo libopenmpt libpng ninja sdl3 sdl3_mixer
  ```
- **Debian / Ubuntu：**
  ```bash
  sudo apt install cmake ninja-build libjpeg-dev libopenmpt-dev libpng-dev libsdl3-dev libsdl3-mixer-dev
  ```
- **Windows (MSYS2 UCRT64)：**
  ```bash
  pacman -S --needed base-devel mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-libjpeg-turbo mingw-w64-ucrt-x86_64-libopenmpt mingw-w64-ucrt-x86_64-libpng mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-sdl3 mingw-w64-ucrt-x86_64-sdl3-mixer
  ```
- **macOS (Homebrew)：**
  ```bash
  brew install cmake dylibbundler jpeg-turbo libopenmpt libpng ninja sdl3 sdl3_mixer
  ```

### 编译

在仓库根目录配置并构建：

```bash
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

对于本地原生构建，也可以通过编译器参数启用 CPU 特定指令集：

```bash
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS="-march=native" -DCMAKE_CXX_FLAGS="-march=native"
```

### CMake 配置选项

在 `cmake -B build` 步骤中传入 `-D<选项>=ON/OFF` 来自定义构建：

| 选项 | 默认值 | 说明 |
| :--- | :--- | :--- |
| `PVZ_DEBUG` | `OFF`（`Debug` 构建中为 `ON`） | 启用游戏内作弊键、调试浮层和诊断功能。 |
| `DO_FIX_BUGS` | `OFF` | 应用可选的社区修复，修正原版 1.2.0.1073 的玩法怪癖与缺陷。[^1] 默认关闭，因为许多玩家认为原版行为是经典玩法的一部分。 |
| `LOW_MEMORY` | `OFF` | 通过关闭资源预缓存降低内存占用（面向内存受限的主机）。 |
| `CONSOLE` | `OFF`（`Debug` 构建中为 `ON`） | 在 Windows 上附加 stdout/stderr 控制台窗口。 |
| `BUILD_STATIC` | `OFF` | 在 Windows（MinGW）和基于 glibc 的 Linux 上静态链接依赖。对于 MSVC，请改用 vcpkg 的 `-static` 三元组。 |

[^1]: `DO_FIX_BUGS` 目前包含以下调整：
    - 修复《我是僵尸》模式中蹦极僵尸重复掉落阳光/物品的问题。
    - 让被魅惑的巨人僵尸砸敌方僵尸而非植物、在《恐怖 Potter》模式中砸花瓶，并投掷被魅惑的小鬼（修正缩放、血量和方向）。
    - 让被魅惑的豌豆/机枪头僵尸向前射击敌方僵尸而非向后。
    - 让被魅惑的火爆辣椒和窝瓜僵尸瞄准并伤害敌方僵尸而非植物（含窝瓜追踪的坐标修正）。
    - 允许被魅惑的火爆辣椒僵尸正确清除僵王的冰/火球和梯子。
    - 同步伴舞僵尸与舞者僵尸的动画（修复「女仆」位移故障）。
    - 修复梯子僵尸恢复手臂时的视觉故障。

例如，要构建启用作弊键的优化 Release 二进制：

```bash
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Release -DPVZ_DEBUG=ON
```

> **注意：** 本分支的作弊器功能（见上文）**不需要** `PVZ_DEBUG`。`PVZ_DEBUG` 只影响原有的调试键和诊断功能。

---

## 贡献

欢迎贡献！如果你遇到构建或玩法问题，请附上平台和复现步骤提交 issue。

### 开发者注意事项

- **格式 v4 存档兼容：**
  - 引入新的序列化字段时，务必分配新的 TLV ID；绝不要复用已有 ID。
  - 加载缺少新字段的旧 `.v4` 存档时，提供合理的默认值。
  - 绝不要为布局相关的类型转储原始 C++ 结构体；使用定宽基础类型显式序列化字段。

- **Board 成员与存档兼容：**
  - `SaveGame` 的 legacy 原始字节同步区间是 `[&mPaused, Board 末尾]`。在 `mPaused` **之后**添加成员会改变该区间大小，导致老存档读取失败。
  - 在 `mPaused` **之前**添加成员是安全的（v4 存档用显式字段表，不同步新字段）。
  - 新增的作弊器开关统一放在 `LawnApp`，不参与任何原始字节同步。

<details>
<summary>SexyAppFramework 编码约定（点击展开）</summary>

来自原始 SexyAppFramework 文档：

> 该框架与许多其他 API 不同之处在于，某些类属性并没有包装在访问器方法中，而是可以直接通过公有成员数据访问。例如，你的应用窗口标题是在创建窗口前通过给应用对象中的 `std::string mTitle` 赋值来设置的。我们认为在许多情况下这减少了实现一个类所需的代码量。另一个值得注意的是变量使用的前缀记法：`m` 表示类成员，`the` 表示传给方法或函数的参数，`a` 表示局部变量。
</details>

---

## 许可证与致谢

**Copyright (C) 2026 Zhou Qiankang `<wszqkzqk@qq.com>`**

本项目代码采用 [**GNU 宽通用公共许可证 v3.0 或更高版本**](https://www.gnu.org/licenses/lgpl-3.0.html)（`LGPL-3.0-or-later`）授权。完整许可证文本见仓库根目录的 `LICENSE`（LGPL-3.0）和 `COPYING`（GPL-3.0）。代码按「现状」提供，不附带任何形式的担保。

- **知识产权：**《植物大战僵尸》及所有原始游戏素材归 PopCap Games 和 Electronic Arts 所有。LGPL-3.0-or-later 许可证仅适用于本仓库中的源代码。项目图标和平台标志由 `wszqkzqk` 借助 AI 图像生成工具制作，不是 PopCap/EA 的官方素材。
- **PopCap Games Framework：** `src/SexyAppFramework` 的部分内容源自 [PopCap Games Framework](src/SexyAppFramework/LICENSE)，已由社区在 LGPL-3.0-or-later 许可证下重构和现代化：
  > *"本产品包含 PopCap Games Framework 的部分内容，© 2005-2009 PopCap Games, Inc. 保留所有权利。(http://popcapframework.sourceforge.net/)。"*

### 致谢
- **PopCap Games** 创作了《植物大战僵尸》并以宽松许可证发布 SexyAppFramework。
- **SDL 团队** 提供 SDL3 和 SDL3_mixer，驱动跨平台的窗口、输入、渲染和音频后端。
- **OpenMPT 团队** 提供 `libopenmpt`，实现精确的 MO3 追踪器音乐播放。
- 所有社区贡献者和研究者，特别是 [@Headshotnoby](https://github.com/headshot2017) 和 [@Patoke](https://github.com/Patoke) 的奠基性工作。

### 关于本分支

本仓库是 [wszqkzqk/PvZ-Portable](https://github.com/wszqkzqk/PvZ-Portable) 的 fork，在上游基础上加入了作弊器与信息显示功能（见上文「作弊器与辅助功能」章节）。上游项目的所有许可证条款和声明同样适用于本分支。
