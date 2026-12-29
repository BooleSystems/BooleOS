<!-- translation-source-sha256: 82af32479cc5ada1 -->
# BooleOS

[English](../README.md) | [Português](README.pt-BR.md) | [Español](README.es.md) | **简体中文** | [हिन्दी](README.hi.md) | [Français](README.fr.md)

```
  ____                 _         ___   ____  
 | __ )   ___    ___  | |  ___  / _ \ / ___| 
 |  _ \  / _ \  / _ \ | | / _ \| | | |\___ \ 
 | |_) || (_) || (_) || ||  __/| |_| | ___) |
 |____/  \___/  \___/ |_| \___| \___/ |____/ 

 BooleOS v1.0.0-rc.8 - Phase 35: ABI 1.0 release candidate
```

BooleOS 是一个从零编写的小型 PC 操作系统。它有自己的内核，底层没有 Linux 或 BSD。启动后先进入一个启动器，从那里可以打开 shell、文本编辑器和 DOOM。

这是一个业余爱好项目。所有代码都由 AI（Claude）编写，由项目所有者指导。

## 可以用它做什么

**启动程序。** 系统启动后进入 **Raster**，这是一个可以用键盘或鼠标操作的图形启动器。无论正在运行什么程序，按 Super（Windows）键都能把 Raster 调回到最上层，下面的程序会停在原处等待。如果你更喜欢打字，退出 Raster 就能进入 shell。

**处理文件。** shell 可以列出和进入文件夹，复制、移动和删除文件，用管道连接程序，重定向程序的输入和输出，还可以在一行中执行多条命令。`edit` 是一个小型文本编辑器。文件保存在真正的磁盘上（FAT16 或 FAT32），重启后仍然存在。

**玩 DOOM。** 输入 `run doom`，或在 Raster 中选择 DOOM：BooleOS 自带 Freedoom 的第一关（经过审查删减）。想玩完整的游戏，请把你自己的 `doom1.wad` 或 Freedoom 放到磁盘上。存档和读档都可以使用。游戏中没有声音，也不支持鼠标。

**查看机器状态。** `ps` 显示正在运行的程序，`mem` 显示空闲内存的大小，`lspci` 显示系统检测到的硬件，`ping` 检查网络上的另一台机器是否有响应。

**安装。** `run install` 把 BooleOS 安装到空白磁盘上，之后这块磁盘可以自行启动，不再需要 ISO。

**为它编写程序。** SDK 包含一个模板、一个 C 库和一份指南。你构建的程序可以放到磁盘上直接运行，无需重新构建系统。

## 出问题时

崩溃的程序会被关闭，其余程序继续运行。如果系统本身出现故障，或连续三次未能启动，它会进入 **Safe Mode**：一个简单的菜单，你可以在其中查看发生了什么、检查磁盘并重启。启动菜单还保留了上一个版本，以防新版本在你的机器上无法工作。

## 运行环境

一台使用 32 位 x86 处理器的 PC，或任何能模拟这种 PC 的软件。它支持 PS/2 或 USB 接口的键盘和鼠标，以及 IDE 或 SATA 接口的磁盘。

## 试用

最快的方法是使用浏览器：[在网站上试用 BooleOS](https://boolesystems.github.io/booleos/try/)，无需安装任何东西。

要在自己的机器上运行，也不需要编译任何东西。从[发布页面](https://github.com/BooleSystems/BooleOS/releases)下载最新版本的 zip，安装 [QEMU](https://www.qemu.org/download/)，然后按照其中的 `README.txt` 操作。[快速入门](../docs/quickstart.md)中有同样的步骤，说明更详细。在提示符下输入 `help` 可以列出命令。

## 它不是什么

BooleOS 不能代替你的日常系统。它没有网页浏览器，没有声音，也没有 Wi-Fi，目前只在模拟器（QEMU 和 Bochs）中测试过，还没有在真实的 PC 上测试。它只能运行自己的程序。

如果想在 Linux 或 Windows 上运行 BooleOS 程序而不使用虚拟机，可以使用 [Balun](https://github.com/BooleSystems/balun)。

## 发展方向

这是 1.0 版的候选版本：从 1.0 开始，为 BooleOS 构建的程序应该能在之后的每个 1.x 版本上继续工作。[路线图](ROADMAP.zh-CN.md)列出了剩下的工作。

## 面向开发者

它的工作原理、构建方法以及如何为它编写程序，都在[文档](../docs/README.md)中。如果想参与贡献，请阅读 [CONTRIBUTING.md](../CONTRIBUTING.md)。

## 许可证

GPL-3.0-or-later，并附带一项例外条款，因此你为 BooleOS 编写的程序不必采用 GPL。程序链接的库和 SDK 模板采用 MIT。0.24.2 及更早的版本采用 MIT。详情见 [LICENSE](../LICENSE)。
