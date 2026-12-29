<div align="center">

# 霞云内存球 · Memory Orb

**把一抹彩色霞云装进桌面悬浮球，一键释放 Windows 内存**

[English](README_EN.md) · 简体中文

![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%7C%2011-0078D6?logo=windows)
![Language](https://img.shields.io/badge/Core-Native%20C%2B%2B17-00599C?logo=cplusplus)
![Renderer](https://img.shields.io/badge/Renderer-WebGL2%20%2B%20Win32%20DComp%20%2B%20WebView2-ff6b9d)
![Size](https://img.shields.io/badge/Portable%20EXE-~0.5%20MB-2ecc71)
![GitHub release](https://img.shields.io/github/v/release/jimmyfu0729/memory-orb?color=ffb347)
![License](https://img.shields.io/github/license/jimmyfu0729/memory-orb?color=blueviolet)

![霞云内存球](docs/images/hero.png)

[下载安装包](https://github.com/jimmyfu0729/memory-orb/releases/latest) · [下载便携版](https://github.com/jimmyfu0729/memory-orb/releases/latest) · [功能预览](#效果预览)

</div>

---

## 简介

霞云内存球是一款常驻桌面的 Windows 悬浮球内存清理小工具，灵感来自 360 / 电脑管家的一键加速球，但把外壳做成了一颗真正的 **3D 体积霞云玻璃球**。

球体内部用 WebGL2 光线步进实时渲染玫瑰粉、珊瑚橘、琥珀金、暮紫与霞青色交织的云雾，外层叠加毛玻璃粗糙高光与虹彩菲涅尔边缘。它不只是一个好看的动画：点击后会对系统进程执行真实的工作集清理（`EmptyWorkingSet`），数字下降到 `0` 后跟随清理结果涨到**真实清理后的内存占用率**。

## 功能特性

- **3D 霞云与毛玻璃质感**：基于 WebGL2 片元着色器的 3D 体积云光线步进（Raymarching），叠加域扭曲噪声、反向流动的雾气层、太阳散射光照、毛玻璃粗糙高光、虹彩菲涅尔边缘与外层霞光晕。窗口全透明合成，球外没有任何方框底色。
- **实时内存占用率**：采用 `GlobalMemoryStatusEx`，与任务管理器读数一致，每秒刷新，数字在球心居中显示。
- **鼠标悬停反馈**：鼠标放上去，球内霞云和雾气开始缓慢差速旋转，附带跟随鼠标的轻微 3D 倾角视差；百分比数字开始缓慢上下浮动并亮起暖光。
- **一键清理 + 专属动画**：点击后雾气加速旋转并坍缩成一个耀眼的奇点光点（数字同步降到 `0`），随后冲击波爆发、球体弹性膨胀回原形，数字从 `0` 动态涨到清理后的真实占用率，并短暂弹出“已释放 X.X GB”提示。若底层清理尚未结束，奇点会停留等待清理结果再爆发，不会用假数字糊弄人。
- **四边贴边缩成彩色霞光**：拖到屏幕上、下、左、右任意边缘松手，悬浮球会缩进去，变成一条流动的彩色霞光贴在屏幕边上。内置“先离开再进入”闩锁，松手后光标停在原地也不会误弹出。
- **悬停霞光唤出 / 离开收回**：把鼠标放到霞光上，球体从屏幕外滑入展开；鼠标移开后自动缩回霞光。拖离边缘松开即恢复普通自由悬浮。
- **清爽的桌面工具习惯**：开机自启（默认开启，可切换）、置顶开关、位置与贴边状态记忆、单实例运行、多显示器与 DPI 缩放适配，**点击悬浮球不抢占当前软件的键盘焦点**。

## 效果预览

<p align="center">
  <img src="docs/images/normal.png" alt="常态悬浮球" width="300" />
  <img src="docs/images/hover.png" alt="悬停旋转与浮动" width="300" />
</p>
<p align="center">
  <sub>左：常态内存占用显示 · 右：鼠标悬停时霞云缓慢旋转、数字浮动与光晕增强</sub>
</p>

<p align="center">
  <img src="docs/images/cleaning_sequence.png" alt="点击清理动画序列" width="98%" />
</p>
<p align="center">
  <sub>点击清理完整过程：加速旋转并下降数字 → 坍缩成奇点（0%）→ 爆发回弹 → 涨到清理后的真实占用并显示释放量</sub>
</p>

<p align="center">
  <img src="docs/images/edge_strip.png" alt="贴边收起成霞光" width="58%" />
</p>
<p align="center">
  <sub>拖到屏幕边缘后缩成一条彩色霞光；鼠标放到霞光上球体才会从屏幕外滑进来</sub>
</p>

## 下载与安装

主程序采用**原生 C++ + DirectComposition + WebView2 原生接口**编写，配合 `/MT` 静态编译与静态 WebView2 加载器，把全部依赖和网页资源打进一个不到半兆的小 exe 里。**不需要安装 .NET，也不需要安装 VC++ 运行库**，只需要 Windows 10/11 自带的 Edge WebView2 Runtime。

| 指标 | 大小 |
| --- | --- |
| 便携版单文件 exe | **约 0.5 MB**（约 508 KB） |
| 安装包 exe | **约 2.4 MB**（含 Inno Setup 安装器自身模板） |
| 安装后的主程序 | **约 0.5 MB**（安装目录无 DLL） |
| 主进程自身工作集内存 | **约 23 MB** |

两种方式任选其一：

### 方式 A：安装包（推荐）

1. 前往 [Releases](https://github.com/jimmyfu0729/memory-orb/releases) 下载 `MemoryOrb_Setup_v1.1.exe`（也可直接点击[直链下载](https://github.com/jimmyfu0729/memory-orb/releases/download/v1.1.0/MemoryOrb_Setup_v1.1.exe)）。
2. 双击运行简体中文安装向导：可选择安装目录（默认 `%LOCALAPPDATA%\MemoryOrb`，**免管理员权限、不弹 UAC**）、桌面快捷方式与开机自动启动。
3. 安装完成后会自动在开始菜单与系统「设置 → 应用 → 安装的应用」中注册卸载入口；如果目标机器缺少 WebView2 Runtime，安装包会自动引导下载官方运行时。
4. **卸载**：在系统「设置 → 应用 → 安装的应用」中找到「霞云内存球」卸载即可（会自动关闭进程并清理自启项、快捷方式与缓存文件）。

### 方式 B：单文件便携版

下载 `MemoryOrb_Portable.exe`（[直链](https://github.com/jimmyfu0729/memory-orb/releases/download/v1.1.0/MemoryOrb_Portable.exe)），拷到任意位置或任意一台 64 位 Windows 10/11 电脑双击运行即可。它是真正的单文件原生程序，不需要同目录伴随任何 DLL 或资源文件，启动也无需解压运行时；在新电脑首次运行时默认开启开机自启。

> **SmartScreen 提示**：软件为本地构建、未购买代码签名证书。若首次运行时出现蓝色 SmartScreen 提示，点击「更多信息」→「仍要运行」即可。

## 使用方法

| 操作 | 效果 |
| --- | --- |
| **左键单击球体** | 执行内存清理并播放坍缩-爆发动画，数字涨到清理后的占用率 |
| **鼠标悬停球体** | 霞云与雾气缓慢旋转，数字缓慢浮动，外圈光晕增强 |
| **按住左键拖动** | 移动悬浮球位置；靠近边缘时有磁吸提示光边 |
| **拖到屏幕边缘松手** | 吸附到边缘并缩成一条彩色霞光 |
| **鼠标放到霞光上** | 球体从屏幕边缘外侧滑入展开（离开后约 0.7s 自动收回霞光） |
| **拖动霞光展开后的球离开边缘** | 取消贴边，恢复普通悬浮 |
| **右键单击球体（或霞光）** | 打开菜单：立即清理内存、贴边收起 / 取消贴边、开机自动启动开关、始终置顶开关、退出 |

位置、贴边状态与设置保存在 `%LOCALAPPDATA%\MemoryOrb\config.json`；重复双击快捷方式或程序只会唤醒已有实例，不会开多个球。

## 技术原理与安全性

- **窗口与渲染**：原生 Win32 无边框窗口（`WS_POPUP` + `DwmExtendFrameIntoClientArea` 扩展玻璃帧实现逐像素 alpha 合成）搭配 DirectComposition（`IDCompositionDevice`）与 WebView2 原生 `ICoreWebView2CompositionController`（`put_RootVisualTarget` 挂载合成视觉树、`DefaultBackgroundColor = 0` 全透明背景），鼠标消息通过 `SendMouseInput` 转发给 WebView2，光标样式跟随 `CursorChanged` 事件。HTML 与 GLSL 着色器作为 `RCDATA` 资源嵌入 exe，通过 `WebResourceRequested` + `SHCreateMemStream` 内存流直接返回，单文件运行不需要任何外置文件。前后端通过 `chrome.webview.postMessage` / `PostWebMessageAsJson` 通信。
- **体积霞云着色器**：采用 256×256 噪声纹理做三线性 3D 值噪声采样，FBM 多层叠加 + 三角函数域扭曲生成云团，反向差速流动的雾气层叠加冷色虹彩；每个采样点朝光源方向二次采样计算自阴影与日照散射，最后做前向合成（front-to-back accumulation）。玻璃外壳叠加粗糙度较高的多层高光（毛玻璃感而非镜面）与角向虹彩菲涅尔边缘。坍缩与爆发阶段通过扭转角（随半径变化）与云团包络半径实现真实旋涡吸入与弹性外扩。
- **内存清理算法**：在后台线程（`std::thread`）中用 `CreateToolhelp32Snapshot` 枚举系统进程，跳过关键系统进程（如 `csrss`、`lsass`、`wininit`、`winlogon`、`services`、`smss`、`dwm` 等）与当前进程自身，对其余进程用 `OpenProcess(PROCESS_SET_QUOTA)` 申请最小权限句柄并调用 `EmptyWorkingSet` / `SetProcessWorkingSetSize(-1, -1)`，完成后通过 `PostMessage` 回传主线程再推送给前端触发爆发回弹。对拒绝访问的系统保护进程（如安全软件）直接静默跳过，不弹错、不提权、不卡动画帧。
- **清理效果说明**：清理不会杀掉任何进程，而是把进程暂时不用的内存页换出到页面文件。刚清理完的「已释放」就是系统可用内存的真实增量；之后内存数字随软件使用慢慢回升属于 Windows 的正常缓存与工作集行为。悬停或频繁切换刚清理的应用时可能会有极短暂的换页加载。

## 从源码构建

### 环境要求

- Windows 10 / 11（x64）
- Visual Studio（含「使用 C++ 的桌面开发」工作负载 / MSVC x64 编译工具，支持 VS 2022 或更新版本）
- Microsoft Edge WebView2 Runtime（运行与调试需要；构建所需的 WebView2 头文件与静态加载库若本机 NuGet 缓存没有，`build-native.ps1` 会自动从 nuget.org 下载解压）
- [Inno Setup](https://jrsoftware.org/isinfo.php)（仅构建安装包时需要，默认查找 `C:\Program Files (x86)\Inno Setup 7\ISCC.exe`）

构建**不需要 .NET SDK**。

### 一键构建便携版 + 安装包

仓库根目录自带 PowerShell 脚本 `build-release.ps1`（内部调用 `build-native.ps1` 编译原生 C++，再调用 Inno Setup 打包，内置杀毒软件短暂锁文件的自动重试逻辑）：

```powershell
powershell -ExecutionPolicy Bypass -File .\build-release.ps1
```

产物输出在 `dist\` 目录：
- `dist\霞云内存球_便携版.exe`（约 0.5 MB）
- `dist\霞云内存球安装包_v1.1.exe`（约 2.4 MB）

### 手动构建命令

```powershell
# 仅编译原生单文件 exe（输出到 build\native\MemoryOrb.exe）
powershell -ExecutionPolicy Bypass -File .\build-native.ps1

# 指定输出路径
powershell -ExecutionPolicy Bypass -File .\build-native.ps1 -OutputPath .\out\MemoryOrb.exe

# 编译 Inno Setup 中文安装包
& "C:\Program Files (x86)\Inno Setup 7\ISCC.exe" .\installer\MemoryOrb.iss
```

## 项目结构

```text
memory-orb/
├── native/
│   ├── main.cpp                  # 原生 Win32 + DirectComposition + WebView2 COM 窗口、状态机、内存清理、自启与配置
│   └── app.manifest              # PerMonitorV2 DPI 感知与 asInvoker 权限清单
├── app.ico                       # 应用与快捷方式图标（嵌入 exe 资源）
├── web/
│   └── index.html                # WebGL2 体积云/霞云着色器、CSS HUD、动画时间轴与指针交互（编译时嵌入 exe）
├── installer/
│   ├── MemoryOrb.iss             # Inno Setup 中文安装/卸载脚本（v1.1）
│   └── ChineseSimplified.isl     # Inno Setup 简体中文语言文件
├── docs/images/                  # README 展示截图
├── build-native.ps1              # 原生 MSVC + rc.exe + WebView2LoaderStatic 编译脚本
├── build-release.ps1             # 一键构建便携版与安装包脚本
├── .gitignore                    # 忽略构建产物与本地临时文件
├── LICENSE                       # MIT License
├── README.md                     # 中文说明
└── README_EN.md                  # English README
```

## 常见问题

**Q：为什么清理完后内存百分比过一会儿又涨回去了？**  
A：正常。Windows 会把刚换出但又被程序访问的内存页按需读回，同时系统会把空闲物理内存用于文件缓存。这个工具反映的是实时的真实物理内存负载，不做驻留伪装。

**Q：为什么有些安全软件（如企业 EDR）没被清到？**  
A：这类进程属于受保护进程，会拒绝普通程序打开句柄，清理器会静默跳过它们以保证系统稳定，属于预期行为。

**Q：贴边变成霞光后，鼠标放在原位置为什么没弹出来？**  
A：这是故意做的防误触设计。刚缩成霞光时如果光标还停在落点，球会保持霞光状态；把鼠标稍微移开再放到霞光上，球就会从屏幕外滑进来（直接左键点击霞光也可以唤出）。

## 开源协议与致谢

- 本项目代码以 [MIT License](LICENSE) 开源。
- 使用 [Microsoft.Web.WebView2](https://github.com/MicrosoftEdge/WebView2Feedback) 进行桌面透明网页合成。
- 使用 Inno Setup 打包安装程序；简体中文安装语言文件来自 Inno Setup 官方翻译 `ChineseSimplified.isl`（维护者：Zhenghan Yang 等）。
