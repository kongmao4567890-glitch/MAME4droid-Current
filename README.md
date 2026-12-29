# MAME4droid (Current)

![Release: v1.40](https://img.shields.io/badge/Release-v1.40-blue)
![MAME Core: 0.289](https://img.shields.io/badge/MAME_Core-0.289-orange)
![Platform: Android](https://img.shields.io/badge/Platform-Android-brightgreen.svg)
![License: GPL v2](https://img.shields.io/badge/License-GPL%20v2-blue.svg)

**MAME4droid (Current)** is an Android port of the **MAME 0.289** emulator. Developed by **David Valdeita (Seleuco)**, this project aims to provide a highly optimized, native Android experience for arcade and classic computer emulation. It supports over 40,000 ROMs and introduces several custom features and architectural improvements specifically tailored for modern mobile hardware.

## 🀄 汉化版

本分支由 **九尾猫** 汉化，界面、帮助、MAME 菜单、按键与 DIP 开关、金手指均为中文，并可使用旧版 MAME（0.180 及以后，例如 0.265）的 ROM。

* **下载：** 在 GitHub 的 **Actions - 编译安卓版** 中打开最近一次成功的运行，下载“金手指版”或“源码”。
* **金手指：** 进入游戏后打开 MAME 菜单（或同时按 投币 + 开始），选择“金手指选项”。详见 [金手指使用说明](localization/金手指使用说明.txt)。
* **常用设置：** 游戏菜单第一项，可调整菜单透明度（默认 60%）、CPU 超频（单个游戏或所有游戏，默认 100%）和快进，改动立即生效并自动保存。
* **存档：** 游戏菜单的“保存进度”“读取进度”，每个存档都带画面和时间，点一下即可保存、读取、覆盖或删除。
* **接着玩：** 在“常用设置”中打开“退出时自动保存，下次接着玩”，退出游戏或切换到其他应用时自动保存，下次直接继续。
* **连发：** 游戏菜单的“连发设置”，为每个按钮选择速度，按住就连发，每个游戏分别记住。
* **中文游戏列表：** 内置在安装包中，无需另外放入名称文件。
* **搜索：** 点列表顶部的搜索栏，可输入汉字、拼音、首字母（`qh97`）、简称、英文名或 ROM 文件名。
* **首页：** 整页封面墙，或上方直接播放选中游戏的画面、下方封面墙或列表。封面有平面、立体盒、卡带、画框、机种边框五种样式。标签（全部游戏、收藏夹、最近玩过、设置）、筛选、右侧字母条。菜单是从底部滑出的面板，颜色跟随皮肤。选游戏时自动隐藏虚拟按键。
* **封面：** 依次使用自己选的画面（游戏菜单中“把当前画面设为封面”）、`covers`、`flyers`、`titles` 文件夹中的图片和自动截取的标题画面，都没有时用名称生成海报。“补全封面”逐个运行缺封面的游戏来截图；“联网下载封面”默认关闭，打开后会把游戏名和 ROM 文件名发送到 libretro 封面库（GitHub、thumbnails.libretro.com）和 Arcade Database（adb.arcadeitalia.net）。
* **悬浮标：** 玩游戏时点画面旁的小箭头，就能用金手指、存档、倒带、加速滑块（0.25× 至 8×，音乐不变调）、截图和设置；还可以显示时间、电量、帧率等信息。
* **虚拟按键：** 摇杆和按键可以自由拖动、调整大小，有 35 款皮肤，包括各种游戏机手柄的样式；竖屏时面板自动接到画面下方，不留黑边。
* **音量：** 自动平衡各个游戏的音量，也可以单独调整每个游戏（0% 到 400%），太响的地方自动压低。
* **大量游戏：** 列表排序和搜索资料有缓存，封面由后台线程加载，几千个游戏也能快速启动和流畅滑动。
* **皮肤和动态效果：** 29 套皮肤，默认街机配色；流动的光、浮尘、光带，封面随手机倾斜转动，可选流畅、标准、华丽。
* **画面大小和位置：** 游戏菜单和列表的设置中都有，用手指拖动画面调整位置、大小和形状，20 种宽高比，竖屏和横屏分别记住。
* **画面滤镜：** 游戏菜单中有 64 种滤镜和 8 种叠加层（CRT、扫描线、LCD、xBR、NTSC、色彩等），切换立即生效，可用于所有游戏或仅当前游戏，需要原生渲染器。
* **幸运转盘：** 水果机、777 拉霸、幸运轮盘，随机挑一款游戏。
* **实时预览：** 选中一个游戏，卡片显示它运行的画面（在独立进程中运行）。可选静音快进（默认 3 倍速）或有声音的正常速度；拖动或点画面可改变大小。
* **IPS 补丁：** 启动游戏时选择补丁版或原版（可在“常规设置”中关闭询问），也可以在游戏菜单的“IPS 补丁”中开关；只修改内存，不改动 ROM 文件。自己的补丁（MAMEPlus / FinalBurn Neo 格式，zip、7z 可不解压）放进 ROM 文件夹中的 `ips` 文件夹。
* **合并的 ROM 包：** 自动识别一个压缩包里的多个版本。
* **默认筛选：** “可用”只列出有 ROM 且能运行的游戏，其他系统请选择“未筛选”。
* **界面的来历：** 首页布局、皮肤、动态效果、海报算法、幸运转盘和画面滤镜移植自同一作者的 EX 模拟器修改版（EmuFramework，GPL-3.0 或更新版本），对应的源文件已注明许可证。
* **签名：** 安装包使用仓库中公开的测试密钥签名，包名为 `com.seleuco.mame4d2024.zh`，可与原版同时安装。要使用自己的密钥，请在打包时设置 `KEYSTORE_FILE`、`KEYSTORE_PASSWORD`、`KEY_ALIAS` 和 `KEY_PASSWORD`。
* **自行打包：** 先用 `tools/android/build_native.sh` 编译核心，再运行 `localization/package.sh <输出文件夹>`。源码包不含字库，自行打包时请把 `uismall.bdf`（MAME 0.289 源码中有）和 `unifont.bdf`（GNU Unifont）放回 `android-MAME4droid/app/src/main/res/raw/files.zip`。

---

## ✨ Notable Features

Beyond the standard MAME core, this version includes several native implementations designed to improve multiplayer, performance, and visual accuracy on Android devices.

### 🌐 Native NetPlay (Rollback & Lockstep)
Built from scratch as a native part of the app, allowing you to play over Wi-Fi or mobile data. No accounts, no relay servers, and nothing sitting between the two devices once they are talking.
* **Dual Sync Modes:** Features deterministic **Rollback** for near-zero input lag (ideal for fighting games and fast action) and **Lockstep** for games where rollback isn't feasible.
* **Smart Desync Recovery:** A real-time CRC detector warns you if the session drifts. A 1-tap "Resync" option recovers the game on the fly without having to disconnect. Network-aware frameskip and adaptive input delay handle latency spikes automatically.
* **Direct Connections (IPv6 / CGNAT Bypass):** Full IPv6 support allows direct peer-to-peer connections even over mobile networks (4G/5G) where traditional IPv4 NAT fails.
* **Zero Router Setup:** Includes a custom STUN client, automatic UPnP port mapping, and UDP hole punching. 
* **Easy Invites:** Tap 'Share' to send your connection details via any messaging app. The app automatically parses the IP address when the other player pastes the text.

### 📋 Public Rooms (Optional Matchmaking)
NetPlay could always connect two people who had already agreed to play. **Public Rooms** is the missing half: an opt-in board where hosts advertise a game they are waiting on, so you can find someone without swapping addresses by hand. It introduces the two players and then steps aside, because the match itself still runs directly between the devices and nothing about it passes through the server.
* **Room Codes & Private Rooms:** Every room gets a short shareable code (e.g. `K7M2QP4A`, with no I/L/O/U so it survives being read out loud), and can be locked with a PIN. The PIN never reaches the server, only a hash of it.
* **Connection Forecast:** Rooms are coloured green, amber or red from what STUN actually measured about both routers. A pairing that cannot work says so, instead of leaving you waiting for a minute.
* **ROM Check:** The app confirms you really have the game before joining, and names the missing file if you don't, rather than letting you break the host's room.

### 🚪 Drop-in NetPlay
Waiting for an opponent used to mean staring at a dialog. Tick **Start now, let anyone join** and simply play: your room stays on the board while you do, and when somebody claims it your machine's state is transferred over, so you carry on together from that exact moment. When they leave, you keep playing on your own as if NetPlay had never happened.
* **Rollback only.** The state transfer that makes drop-in possible does not exist in Lockstep.
* **Why it sometimes restarts the game.** NetPlay pins a set of things the instant a game boots (your saved settings and NVRAM, Lua plugins and cheats, the sound rate, the working copy of a CHD) and none of them can be applied to a game already running. Turning drop-in on mid-game therefore restarts it unless that game was itself started by NetPlay, and the app warns you before you commit. Ignoring it would not fail loudly: the two machines would simply drift apart over the following minutes, with no error to point at.

### 🔒 Privacy
MAME4droid is written by one person who never quite got over arcades, and it is given away. No ads, nothing to unlock, nothing to subscribe to, and no budget for servers either. Public Rooms is the compromise that makes finding an opponent possible at all: a tiny free instance with no database, which keeps nothing about you.

It is switched off until you say otherwise and can be turned off at any time; with it off, the app never contacts the board and manual NetPlay works exactly as before. There are no accounts, no logins and no advertising identifiers. Your address is held in memory only while your room is up, is handed only to the player who joins you, and is **never written to a log**: the session records kept contain no address at all, and are discarded within two months. There is no chat. The [board server](MAME4droid-lobby/) is open source too, so you can point the app at your own instead. Full details in the [privacy policy](PRIVACY_POLICY.md).

### ⚡ Performance & Android Integration
Designed to run demanding titles smoothly on mobile hardware:
* **ADPF & Frame Pacing:** Integrated Android Dynamic Performance Framework (ADPF) to manage thermal states and CPU/GPU scaling dynamically, paired with accurate frame pacing for a smoother experience.
* **arm64 DRC (Dynamic Recompiler):** Includes a dedicated 64-bit ARMv8 recompiler, providing a significant performance boost for heavy 90s 2D and 3D hardware (e.g., CPS-3, Killer Instinct).
* **SAF Persistent Cache:** A concurrent persistent cache with lazy loading heavily improves boot times, specifically when reading large ROM sets via Android's Scoped Storage.

### 📺 Graphics & Visuals
A rebuilt GLES graphics pipeline focused on display accuracy:
* **Physical CRT Vector Simulation:** A custom, pure GPU-based vector rendering engine that physically simulates optical bloom and phosphor persistence for classic vector monitors.
* **HDR Rendering:** True FP16 HDR rendering path to utilize peak panel brightness on modern OLED/AMOLED displays, including SDR-to-HDR highlight expansion (Inverse Tone Mapping) for raster games.
* **Typography & Shaders:** Crisp native system font rendering for the OSD, combined with customizable CRT overlay filters, scanlines, and advanced shader support.

---

## 🛠️ Recommended Setup (External Storage)

To save internal space and ensure fast boot times, it is highly recommended to store your ROMs on external storage using Android's **Scoped Storage** system.

### First-Time Installation
1. **Prepare your storage**: Create a folder named `MAME4droid` (or any name you prefer) on your SD card or internal memory.
2. **Initial Launch**: Open the app for the first time.
3. **Path Selection**: When asked for your ROMs location, select **EXTERNAL STORAGE**.
4. **Grant Permission**: The Android file picker will open. Navigate to your created folder, tap **"Use this folder"**, and allow access.
5. **Romset Version**: The **0.289 romset** is recommended. Most sets made for older versions (0.180 and later, such as 0.265) also run; see *Settings > Emulation > Older ROM sets*.

*Note: You can change the path anytime in **Options > Settings > General > Change ROMs path**.*

---

## 🎮 Controls & UI
* **Gamepads:** Plug-and-play support for Bluetooth/USB gamepads with analog support.
* **Touch & Sensors:** Customizable on-screen button layouts (1 to 6 buttons), touch lightgun support, autorotation, and tilt-sensor support.
* **Haptics:** Fine-tuned, smarter haptic feedback for UI and gameplay.
* **i18n:** Fully internationalized interface.

---

## ⚠️ Important Disclaimers

* **No ROMs Included**: MAME4droid is strictly an EMULATOR and DOES NOT INCLUDE ROMS or copyrighted material.
* **Hardware Requirements**: Despite optimizations, MAME is a demanding emulator. Late-90s 3D arcade games require a high-end Android device to run at full speed.
* **Not Affiliated with MAMEDev**: This port is an independent project and is not officially supported by the mainline MAMEDev team.
* **Support**: Due to the massive library of supported titles, I cannot provide support for specific individual games.

---

## 📜 License

Copyright (C) 1997-2026 MAMEDev and contributors.

This program is free software; you can redistribute it and/or modify it under the terms of the **GNU General Public License** as published by the Free Software Foundation; either version 2 of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
