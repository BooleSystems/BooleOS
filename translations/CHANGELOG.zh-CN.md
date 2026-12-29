<!-- entry-sha256: a6e9e399a04ab55c -->
# 更新日志

本文件记录 BooleOS 的所有重要变更，按发布它们的版本/阶段分组。格式大致遵循 [Keep a Changelog](https://keepachangelog.com/en/1.0.0/)。

本文件是事后根据 `git log`（提交信息和差异）重建的，并与项目历史上各个时间点 `README.md` 中的记载相互对照。凡是提交历史不足以确切说明改了什么的地方，都会明确写出，而不是靠猜测。架构决策和技术债务的记录见 `PROGRESS.md`，本更新日志不再重复。

**关于版本号的说明：** 项目自身 README 中的版本横幅有几处更新得不一致，并且在 `v0.10.1` 之后就再没有更新过，尽管第 11 到 13 阶段都是在此之后完成的。直到第 14 阶段（见下文），这是自第 10 阶段以来第一个真正更新横幅的阶段（现为 `v0.14.0`）。那些较早的不一致之处会在正文中直接指出，而不是悄悄“改正”；第 11 到 13 阶段的 `[0.11.0]`–`[0.13.0]` 是本更新日志自己的编号（沿用项目到第 10 阶段为止使用的 `Phase N → v0.N.0` 模式），当时仓库中从未出现过这些版本字符串。

<!-- entry-sha256: fd08bd75ca758e5e -->
## [1.0.0-rc.8] - 2026-12-29 - 第 35 阶段：第七个候选版本的审查

1.0 的第八个候选版本，源自对 rc.7 的一次审查。本次修复均不属于安全修复，因此没有新的 0.34 版本。rc.7 的系统调用、结构体和错误码保持不变。

### 新增
- `translations/` 中提供了葡萄牙语、西班牙语、简体中文、印地语和法语版的 `CHANGELOG.md`。每个条目单独翻译，并带有其英文原文的哈希值，因此新版本只需翻译它的新条目。当某个条目没有最新的翻译时，`release_checklist` 会失败。
- 测试：`uefi_boot` 打开 Safe Mode 的受限 shell；`dir_loop` 还检查成环的文件、被截断的链和位于无效簇上的目录；`shell_files` 检查用 `edit` 打开大文件；selftest 检查同一文件上的两个流以及因磁盘已满而中断的写入。

### 变更
- `kernel/version.h` 为 `1.0.0-rc.8`。
- `tools/prev/` 保存 v1.0.0-rc.7 的快照。

### 修复
- Safe Mode 的受限 shell（选项 5）会让使用图形控制台的机器重启，包括所有 UEFI 启动：分页开启后，屏幕仍按物理地址写入。当帧缓冲位于 4 GB 以上时，Safe Mode 什么都不显示；现在它会在显示菜单前开启分页。
- 同一文件打开两次时，停留在最后一个簇内的写入不会改变另一个描述符看到的大小，从该描述符追加会覆盖新数据。
- 磁盘读取错误，或比文件短的 FAT 链，会被当作文件结束。现在 `read` 返回 `EIO`，因此 `cp` 不再把被截断的副本报告为完成。
- 向 FAT 链成环的文件写入时会覆盖该文件自身。现在返回 `EIO`，且不做任何改动。
- 在首簇无效的目录中创建文件会写入 FAT 并丢失簇。
- `edit` 会用较大文件的前 4095 字节，或出错前读到的内容，覆盖整个文件。现在它会给出提示且不保存。
- 写入中途磁盘写满时，`fwrite`、`fflush` 和 `fclose` 仍报告成功。
- 当固件未开启 PS/2 键盘的中断、set 1 转换或扫描时，键盘没有任何反应。
- 始终无法就绪的串口会让启动卡在第一行。
- 设备出错或被拔出时处于按下状态的 USB 按键会一直重复。

<!-- entry-sha256: bd8d0dc9a8c0175a -->
## [1.0.0-rc.7] - 2026-12-26 - 第 35 阶段：第六个候选版本的审查

1.0 的第七个候选版本，源自对 rc.6 的一次审查。它包含 0.34.7 的修复，即内核中的一个安全修复：所有使用较早候选版本的用户都应升级；详情将在之后的安全公告中公布。rc.6 的系统调用、结构体和错误码保持不变。

### 新增
- `translations/` 中提供了葡萄牙语、西班牙语、简体中文、印地语和法语版的 `README.md` 和 `ROADMAP.md`，README 中带有语言链接。`CLAUDE.md` 要求在推送到 `nightly` 以外的任何地方之前完成翻译，翻译过期时 `release_checklist` 会失败。
- 测试用例 `dir_loop`：FAT 簇链成环的目录。

### 变更
- `kernel/version.h` 为 `1.0.0-rc.7`。
- `tools/prev/` 保存 v1.0.0-rc.6 的快照。
- 目录最多读取 65536 个条目，即 FAT 自身的上限。逐条请求的目录列表会从上一条继续，而不是每次重新遍历目录。
- 如果机器的 PIT 不产生中断，启动时会停下并显示说明此问题的消息，而不是在第一次等待时悄无声息地停住。
- USB：端口复位后有 50 ms 的恢复时间，设备获得地址后有 10 ms，并且最多尝试三次为设备分配地址。

### 修复
- 安全：修复内核中进程创建方式的一个问题（详情见之后的安全公告）。
- 簇链成环的目录（损坏的磁盘）不再让 `ls` 卡死；在其中找不到的名称视为 I/O 错误，并且不会向其中写入任何内容。
- 结束进程的一方在 kill 完成前自己结束时，该进程不再会变得无法使用磁盘。
- 打开的文件会记录查找它之前的磁盘状态，因此查找期间发生的更改会在下一次读取时被发现。

<!-- entry-sha256: f0d59369703d2569 -->
## [1.0.0-rc.6] - 2026-12-26 - 第 35 阶段：第五个候选版本的审查

1.0 的第六个候选版本，源自对 rc.5 的一次审查以及发布前对该候选版本的进一步审查。它在内核中有安全修复：所有使用较早候选版本的用户都应升级；详情将在之后的安全公告中公布。rc.5 的系统调用、结构体和错误码保持不变。

### 变更
- `kernel/version.h` 为 `1.0.0-rc.6`。
- `tools/prev/` 保存 v1.0.0-rc.5 的快照。
- 当目标处于 `fork`、`exec`、`spawn`、整文件写入、重命名、目录列表、`pipe` 或内存预留中时，`kill` 会等待，并在该调用结束后立即结束目标。
- 最多保留 16 个 USB 设备（原为 4 个），因此没有驱动的设备不再挤掉键盘或鼠标。
- selftest 共有 56 项测试。

### 修复
- 安全：修复内核中进程创建和结束方式以及磁盘上已打开文件的命名方式中的问题（详情见之后的安全公告）。
- SATA (AHCI)：停止响应的磁盘会被复位（COMRESET），端口按规范要求的顺序启动，等待改为按时间计算，而不是按寄存器读取次数计算，因此慢命令不再导致磁盘丢失。仍被固件占用的控制器会向固件请求接管（BIOS/OS handoff）。
- USB：寄存器位于 4 GB 以上的 xHCI 控制器现在可以使用。
- 从一个此刻正被另一个程序改写的已打开文件读取时，不再可能返回另一个文件的数据。
- PS/2 鼠标：其初始化不再把按下的按键当作控制器配置来读取，启动失败的鼠标会被关闭，这两种情况原先都可能导致键盘失灵。

<!-- entry-sha256: 48b3f6675c0bdbc9 -->
## [1.0.0-rc.5] - 2026-12-23 - 第 35 阶段：第四个候选版本的审查

1.0 的第五个候选版本，源自对 rc.4 的两次审查（一次由 ChatGPT 完成，一次由 Claude 完成）。它在内核中有安全修复：所有使用较早候选版本的用户都应升级；详情将在之后的安全公告中公布。除下面列出的内容外，rc.4 的系统调用号、结构体和错误码保持不变。

### 变更
- `kernel/version.h` 为 `1.0.0-rc.5`。
- `tools/prev/` 保存 v1.0.0-rc.4 的快照。
- **只由内核填写的结构体**（`stat`、`dir_read`、`sysinfo`、`wait_status`）接受从已知大小到 4096 字节的任意大小，并且不再要求末尾之后的字节为零：为较新的 1.x 构建的程序传入更大的结构体时，如果它的栈在那个位置是垃圾数据，在 1.0 上会随机失败。内核写入已知部分，返回时 `size` 为实际写入的字节数（`wait_status` 过去返回调用方给的大小）。由程序填写的结构体保持旧规则（docs/compatibility.md，R5）。
- 任何其他进程对系统 shell 执行 `kill` 返回 `-EPERM`（此前是允许的）。对仍在创建中的进程执行 `kill`，除其创建者外一律返回 `-ESRCH`。
- 系统调用的结果在 libnos 中以寄存器宽度的 `uintptr_t` 传递（`nos_arch_syscall()`），因此 `nos_mem_reserve()` 在 64 位移植上也能完整保留地址。
- docs/abi-review-1.0.md 记录了对 rc.4 的审查以及每个问题的决定：改了什么，哪些保持原样及原因；docs/compatibility.md 的 R11 列出了已写明的规则（FS 和 GS、描述符 0 到 2、部分传输、错误列表、承诺范围之外的调用）。

### 修复
- 安全：修复内核中进程创建和结束方式、磁盘锁以及新程序启动中的问题（详情见之后的安全公告）。

<!-- entry-sha256: a64190933422b042 -->
## [1.0.0-rc.4] - 2026-12-23 - 第 35 阶段：对第三个候选版本的一个修复

1.0 的第四个候选版本：对内核入口代码又做了一处修复，这段代码在 rc.3 中改过。rc.3 的系统调用号、结构体和错误码保持不变。它包含一个安全修复：所有使用 rc.3 的用户都应升级；详情将在之后的安全公告中公布。

包含 0.34.5 的修复（维护分支 `release-0.34`，见下方条目）。

### 变更
- `kernel/version.h` 为 `1.0.0-rc.4`。
- `tools/prev/` 保存 v1.0.0-rc.3 的快照。
- 更新日志在候选版本下方收录了 `release-0.34` 维护分支的发布（0.34.2 到 0.34.5），按版本号排序，每个候选版本都注明包含其中哪些。CLAUDE.md 写有今后照此处理的规则。

### 修复
- 安全：修复内核入口代码中 rc.3 新增部分的一个问题（详情见之后的安全公告）。

<!-- entry-sha256: 6b5dbf8704d5972c -->
## [1.0.0-rc.3] - 2026-12-22 - 第 35 阶段：第二个候选版本的审查

1.0 的第三个候选版本，源自对 rc.2 的两次审查。它包含安全修复：所有使用较早候选版本的用户都应升级；详情将在之后的安全公告中公布。rc.2 的系统调用号和结构体保持不变；有三个错误码发生了变化（见下文）。

包含 0.34.4 的修复（维护分支 `release-0.34`，见下方条目）。

### 变更
- `kernel/version.h` 为 `1.0.0-rc.3`；selftest 为 55 项测试。
- `tools/prev/` 保存 v1.0.0-rc.2 的快照。
- 所有管道都在使用时，管道调用返回 `-EAGAIN`（原为 `-ENOMEM`），对目录执行 `open` 返回 `-EISDIR`（原为 `-ENOENT`），对 ramfs 文件执行 `write_file` 返回 `-EROFS`（原为 `-EBADF`）。
- 当之后的 1.x 向结构体追加字段时，其 1.0 版本的大小仍然被接受（docs/compatibility.md，R5）。
- C 库的 `errno.h` 定义了每一个 `NOS_E*`。
- C 库提供了供测试用的 `nos_debug_syscall_dirty()`：在 DS/ES 为空且方向标志置位的情况下发起原始调用。
- `fb_info_t` 保持 16 字节且不带 size 字段：关于屏幕的更多信息将来自新的调用。

### 修复
- 安全：修复内核入口代码中的问题以及进程之间的竞争问题（详情见之后的安全公告）。
- 从管道 `read` 返回管道中现有的内容；此前当恰好写入了一个内部块时，它会继续等待更多数据。
- `kill` 会等目标离开文件系统操作，因此重命名或写入绝不会只做到一半。
- 整文件写入会先把新的簇链写到磁盘上，再让目录项指向它；磁盘已满时会先清空该文件。
- 在原始磁盘写入和格式化之后，以及在重启和关机之前，刷新驱动器的写缓存。
- 超出磁盘末尾的分区会被忽略。
- `disk_io` 和 `disk_format` 在取得磁盘后会再次检查是否有已挂载的卷。
- FAT16 卷的启动配置扇区只有在它为空或属于 BooleOS 时才使用。
- 多媒体键和其他未映射的按键以及 Pause 键不会输入任何内容；队列已满时也绝不丢弃按键或按钮的释放事件；接收不完整的 PS/2 鼠标数据包会被丢弃。
- 为新进程预留的槽位从被认领的那一刻起就与其创建者绑定。
- 失败的堆扩展会归还它占用的页。
- `fat32` 和 `installer` 测试用例在 Bochs 下为 selftest 等待 600 s（`fat32` 运行耗时 300 s，在 CI 上超时）。

<!-- entry-sha256: 2576828235ebc18d -->
## [1.0.0-rc.2] - 2026-12-21 - 第 35 阶段：候选版本的审查

第二个候选版本：对 `rc.1` 的审查发现了内核中的内存安全和竞争问题，以及接口上的一些粗糙之处。这些问题在此版本中修复。ABI 仍是 1.0 候选版，将在 `v1.0.0` 冻结。

包含 0.34.2 和 0.34.3 的修复（维护分支 `release-0.34`，见下方条目）。

### 安全
- 内核中的内存安全和顺序问题修复：屏幕、堆、FAT 文件系统、进程启动和退出、`kill`、管道、安装程序和内核栈。按照 `SECURITY.md` 对严重修复的要求，代码、标签和映像一起发布，说明在发布几天后公布。

### 变更
- **`SYS_MEMINFO` (7) 和 `nos_meminfo` 已移除。** 它早已过时：请使用 `sysinfo`。该编号永远不会复用。`SYS_PAGEREF` 保留为承诺范围之外的测试调用。
- 所有带结构体大小的调用现在遵循**同一条大小规则**：小于内核的结构体返回 `EINVAL`，更大的只有在多出的字节全为零时才接受（docs/compatibility.md，R5）。`disk_info`、`disk_io`、`disk_format` 和 `icmp_echo` 过去要求大小完全一致。
- **新增错误码 `EROFS` (30)**，用于启动映像中的文件：过去返回 `EBADF` 或 `ENOENT` 的写入、`unlink` 或 `rename`。
- 进程的内核栈为 8 KB，用户栈下方有一个保护页。
- `kernel/version.h` 为 `1.0.0-rc.2`；`tools/prev/` 保存 v1.0.0-rc.1 的快照。

### 修复
- 长度为 0 的 `boot_image` 返回 0。`wait` 调用方自己的 pid 时返回 `EINVAL`，而不是永远不返回。没有磁盘时 `stat("/")` 也能工作。没有键盘焦点的程序不再能用 flush 位清空焦点程序的输入队列。对同一目录的 `chdir` 和 `rmdir` 不会交错。串口上的未知调用日志在 32 行后停止。无响应的 ATA 驱动器在大约 16 秒后放弃，而不是几分钟。
- 程序 note：重复给出的 32 或更大的键会被拒绝，note 检查会拒绝不是 i386 可执行文件的文件，入口点必须位于某个已加载的段内。`NOS_APP_INFO` 是一个全局符号，因此出现第二个会导致链接错误，名称或版本过长会中止构建。
- `release_checklist` 会对候选版本排序，因此在检查上一版本快照时 `rc.1` 被视为早于 `rc.2`。
- 修正了错误的注释和文档：`spawn` 的参数上限、note 大小、栈大小、`getcwd` 的名称、一条 IRQ 门的消息、缺页处理程序所在的文件，以及 `make test` 的运行位置。

### 新增
- 一个 selftest 用例，覆盖离屏 blit、大小规则、`EROFS`、`wait` 调用方自身和长度为 0 的 `boot_image`，以及 ELF 加载器主机测试中的三个用例。

<!-- entry-sha256: 9dbe83b630376633 -->
## [1.0.0-rc.1] - 2026-12-14 - 第 35 阶段：ABI 1.0 候选版本

这是一个候选版本，还不是 1.0。程序与内核之间的接口已设为 ABI 1.0，但在候选版本测试期间仍可能更改；它将在 `v1.0.0` 冻结。

包含 0.34.1 的修复（UEFI 启动，见下方条目）。

### 新增
- **开箱即玩的 DOOM。** 启动映像带有 `freedoom1.wad`，即 Freedoom 0.13.0 的第一关，经过审查删减（没有血、残骸、尸体或血腥装饰），缩减到 5.7 MB，并附带其许可证。`run doom` 和 Raster 新增的 DOOM 磁贴会启动它，磁盘上的 WAD 优先。有多个 WAD 时，该磁贴会询问玩哪一个。读取游戏文件时，加载界面会显示按键说明。
- **网站演示版**（`tools/make_demo.sh`）：不带小型 WAD 的 BooleOS，以及一块装有完整审查版 Freedoom（Phase 1 和 Phase 2）的磁盘，切分为 zstd 分块，v86 在读取时下载（docs/demo.md）。
- **新的系统调用：** `wait_status`（进程如何结束）、`stat` 和 `dir_read`（文件类型和大小、以数据形式返回目录列表）、`spawn`（一次调用启动带参数、输入和输出的程序）、`sysinfo`（64 位的内存信息）以及 `rename`，因此 `mv` 移动文件和目录时无需复制（docs/syscalls.md）。
- FAT16 和 FAT32 上支持**长文件名**，最长 255 个字符。路径和程序名最长 255 字节。
- **BooleOS 应用编写指南**（docs/app-guide.md）。
- 会尝试每一个 USB (xHCI) 控制器，因此可以找到带 Thunderbolt 的笔记本上的键盘。
- 在没有可用磁盘的机器上，selftest 会跳过文件测试，并在最后列出失败项。

### 变更
- **ABI 是 1.0 候选版**（docs/abi-review-1.0.md）：程序 note 成为必需项，为 1.0 之前构建的程序会被拒绝并提示 "recompile it"。`uptime` (6) 和 `ping` (37) 已移除，其编号保持空缺；`meminfo` 已过时。
- **程序使用 `.bapp`** 而不是 `.elf`（内部仍是 ELF）。应用目录中存放 `I686.BAPP`。
- **程序 note 由键值条目组成**，带有自己的 ABI 版本号，以及可选的名称、版本和需求；需要图形屏幕或 SSE2 而机器不具备的程序会如实说明，而不是直接失败。
- **`run` 会等待程序结束**，Ctrl+C 可以结束它；`run <program> &` 让它在后台运行。
- **大文件打开快得多：** 读取不再从文件开头遍历 FAT 链。
- `README.md` 为刚接触本项目的人重写；技术索引是 `docs/README.md`。
- 漏洞通过 GitHub 的私密漏洞报告功能提交，严重修复会连同代码、标签和 ISO 一起发布。

### 修复
- 原先返回 -1 或 `EIO` 的系统调用现在返回具体的错误码（磁盘已满、文件已删除或已关闭、管道断开、名称过长、参数过长、`gotoxy` 或 `pci_find` 的值无效）。超过长度限制的路径会被拒绝，而不是截断（截断可能会操作到另一个文件）。
- 过去丢弃内核返回结果的 libnos 调用现在会返回它。
- `exec_pipe` 中途失败时不再保留其输入的打开副本。
- 内核在开启分页之前复制引导加载程序的信息块。GRUB 可能把它放在 8 MB 以上，之后读取命令行会导致启动时缺页。
- `uefi_boot` 测试能读取使用宽控制台的固件（Fedora 的 OVMF）上的 GRUB 菜单。

<!-- entry-sha256: 83d609bc4f96d763 -->
## [0.34.7] - 2026-12-26 - 安全修复 [release-0.34]

0.34 系列的第六个维护版本：内核中的一个安全修复，与 1.0.0-rc.7 中的相同，系统调用 ABI 无变化，也没有新功能。为 0.34 构建的程序无需修改即可运行。所有使用 0.34.6 的用户都应升级；修复详情将在之后的安全公告中公布。

### 变更
- `kernel/version.h` 为 `0.34.7`。

### 修复
- 安全：修复内核中进程创建方式的一个问题（详情见之后的安全公告）。

<!-- entry-sha256: ed4055695f835279 -->
## [0.34.6] - 2026-12-26 - 安全修复 [release-0.34]

0.34 系列的第五个维护版本：从 1.0.0-rc.5 和 1.0.0-rc.6 回移植的内核安全修复，系统调用 ABI 无变化，也没有新功能。为 0.34 构建的程序无需修改即可运行。所有使用 0.34.5 的用户都应升级；修复详情将在之后的安全公告中公布。

### 变更
- `kernel/version.h` 为 `0.34.6`。
- 当目标处于 `fork`、`exec`、整文件写入、目录列表、`pipe`、内存预留或文件系统操作中时，`kill` 会等待，并在该调用结束后立即结束目标。对仍在创建中的进程执行 `kill` 返回“没有该进程”。
- selftest 共有 53 项测试。

### 修复
- 安全：修复内核中进程创建和结束方式、进程打开的文件、磁盘锁、新程序启动以及读取正在被改写的文件时的问题（详情见之后的安全公告）。

<!-- entry-sha256: 1e605d66356a7b00 -->
## [0.34.5] - 2026-12-23 - 安全修复 [release-0.34]

0.34 系列的第四个维护版本：内核入口代码中的又一处修复，系统调用 ABI 无变化，也没有新功能。为 0.34 构建的程序无需修改即可运行。所有使用 0.34.4 的用户都应升级；修复详情将在之后的安全公告中公布。

### 变更
- `kernel/version.h` 为 `0.34.5`。

### 修复
- 安全：修复内核入口代码中 0.34.4 新增部分的一个问题（详情见之后的安全公告）。

<!-- entry-sha256: 0e526c22368cbc91 -->
## [0.34.4] - 2026-12-22 - 安全修复 [release-0.34]

0.34 系列的第三个维护版本：从 1.0 系列回移植的内核入口代码和进程间竞争的安全修复，系统调用 ABI 无变化，也没有新功能。为 0.34 构建的程序无需修改即可运行。所有使用较早 0.34 版本的用户都应升级；修复详情将在之后的安全公告中公布。

### 变更
- `kernel/version.h` 为 `0.34.4`；selftest 为 52 项测试。
- C 库提供了供测试用的 `nos_debug_syscall_dirty()`：在 DS/ES 为空且方向标志置位的情况下发起原始调用。
- 测试框架：`fat32` 用例为 FAT32 磁盘上的 selftest 最多等待 600 s（原为 300 s），它在 CI 运行器的 Bochs 下大约需要 5 分钟。

### 修复
- 安全：修复内核入口代码中的问题以及进程之间的竞争问题（详情见之后的安全公告）。
- 为新进程预留的槽位从被认领的那一刻起就与其创建者绑定。
- `disk_io` 和 `disk_format` 在取得磁盘后会再次检查是否有已挂载的卷。
- `fork()` 在关中断状态下复制文件表并统计管道端点，直到子进程就绪。

<!-- entry-sha256: c741d6521b4acb10 -->
## [0.34.3] - 2026-12-22 - 安全修复 [release-0.34]

0.34 系列的第二个维护版本：从 1.0 系列回移植了更多内核竞争和内存安全修复，系统调用 ABI 无变化，也没有新功能。为 0.34 构建的程序无需修改即可运行。修复详情将在之后的安全公告中公布。

### 修复
- `fork()` 在复制完子进程的文件后才让它可运行，因此定时器不再可能让子进程带着该槽位前一个所有者的文件表运行。
- 在磁盘调用中被终止的程序不再让磁盘一直处于忙状态，`kill` 只有在槽位仍持有它查到的 pid 时才结束进程（关闭被终止方的文件时可能睡眠，期间槽位可能被复用）。
- 进程的槽位只有在磁盘、文件系统和管道驱动丢弃指向它的指针之后才释放，因此新进程不会继承已结束进程的锁或等待项。
- 有多个读取方或写入方的管道会唤醒全部；在等待管道时结束的进程不再留在管道记录中。
- 取消映射用户页时，在页框归还内存池之前关中断清除其页表项；当另一个描述符改写或截断了文件时，文件描述符会重新读取文件的首簇和大小，而不是沿着已释放的簇链走。
- 系统调用入口在关中断状态下运行，直到该调用读取完保存的寄存器，因此其他进程的调用无法在此期间替换它们。

### 变更
- `kernel/version.h` 为 `0.34.3`。
- 测试框架：`installer` 用例为安装过程和已安装系统的 selftest 最多等待 600 s（原为 300 s），它们在 CI 运行器的 Bochs 下大约需要 5 分钟。

<!-- entry-sha256: ce64a84cdb13e3af -->
## [0.34.2] - 2026-12-21 - 安全修复 [release-0.34]

0.34 系列的一个维护版本：从 1.0 系列回移植的内核内存安全和竞争修复，系统调用 ABI 无变化，也没有新功能。为 0.34 构建的程序无需修改即可运行。所有使用 0.34.1 的用户都应升级；修复详情将在之后的安全公告中公布。

### 修复
- 帧缓冲绘图调用用 64 位运算裁剪每个矩形和像素行，因此末端位于屏幕左侧或上方的行或矩形不会绘制任何内容；驱动无法绘制的帧缓冲模式会保留文本控制台。
- 当定时器在系统调用内部切换进程时，内核堆分配器仍能保持其内存块链表一致。
- 引导扇区损坏或恶意构造（大小超出 32 位溢出、簇大小不是 2 的幂）或 FAT 链损坏（链接指向卷外、链成环）的 FAT 卷会被拒绝，或让链就此结束，而不是在卷或缓存的 FAT 之外读写；接近 4 GB 的文件大小不再导致读取长度回绕。偏移加大小发生回绕的 ramfs 条目视为损坏。
- `exec()` 的参数现在直接传给新进程，而不是经过内核中的一个全局变量，因此几乎同时启动的两个程序不再可能拿到对方的参数。
- 内核栈由 4 KB 改为 8 KB，此前较深的文件系统调用链可能会耗尽它。

### 变更
- `kernel/version.h` 为 `0.34.2`。
- CI 也在 `release-0.34` 维护分支上运行，并带发布门禁。
- 测试框架：UEFI 菜单读取器接受 Fedora 的 OVMF 使用的三位数光标位置（此前 `uefi_boot` 用例在装有它的宿主机上会失败）。

<!-- entry-sha256: ac404c4ff238c704 -->
## [0.34.1] - 2026-12-14 - UEFI 启动

### 新增
- 测试用例 `uefi_boot`：每个 GRUB 条目都能在 UEFI 固件（OVMF）下启动到有文字显示的画面。测试框架可以让任意用例在 UEFI 下启动（`Vm(uefi=True)`），并从串口读取 GRUB 的 UEFI 菜单。

### 变更
- `tools/prev/` 保存 v0.34.0 的快照，因此 GRUB 的“上一版本”条目是 v0.34.0。

### 修复
- UEFI 机器上 GRUB 之后黑屏（在一台真实笔记本上用 0.34.0 时发现）：文本模式、Safe Mode 和上一版本条目向 GRUB 请求 VGA 文本模式，而 UEFI 没有这种模式，因此内核写入的是一块什么都不显示的屏幕。现在在 UEFI 下它们保留 GRUB 的帧缓冲，内核在上面绘制文本控制台。
- 位于 4 GB 以上的帧缓冲（较新机器的 UEFI 固件可能给出）过去会被拒绝，内核退回到 VGA 文本模式（在 UEFI 下是黑屏）。现在，当 CPU 支持 PSE-36 时，用 PSE-36 的 4 MB 页映射它（`vmm_map_mmio64()`）。
- GRUB 把大型 ramfs 加载到前 8 MB 以上（UEFI 下会发生）时，挂载时会因缺页导致启动崩溃。内核现在通过 RAM 的直接映射读取该模块，超出部分则通过设备窗口读取。

<!-- entry-sha256: f7e0f26b0271ce44 -->
## [0.34.0] - 2026-12-13 - 第 34 阶段：移植 DOOM

### 新增
- DOOM（docs/doom.md）：`run doom`，doomgeneric 引擎（GPL-2.0-or-later），带有基于 libnos 编写的 BooleOS 机器层。不附带任何游戏数据：你需要自带 `doom1.wad` 或 Freedoom。新增用例 `doom`；`portable_build` 也会为 x86-64 构建该移植。
- 供程序使用的 C 库（MIT）：带 `FILE` 的 `<stdio.h>`、带 `malloc` 的 `<stdlib.h>`、`<string.h>`、`<ctype.h>`、`<errno.h>` 等，打包在 `libnosc.a` 中；`printf` 支持 `%f`（docs/sdk.md "The C library"）。
- 系统调用 `SYS_MEM_RESERVE` (50)：每个程序一块清零的内存，最大 64 MB；以及 `SYS_SLEEP` (51)：让调用方至少暂停 N 毫秒。libnos 的 `nos_mem_reserve()` 和 `nos_sleep()`；系统调用 ABI 0.34。
- selftest 为 51 项测试；`abicheck` 会测试新调用和 C 库，其 0.34 构建保存在 `tools/compat/0.34/`。

### 变更
- 当某个程序占用屏幕时，只有该程序读取键盘；此前，用 `run` 启动图形程序的 shell 也会读取它的按键。
- `tools/prev/` 保存 v0.33.0 的快照，因此 GRUB 的“上一版本”条目是 v0.33.0。

### 修复
- 超过约 650 KB 的 ramfs 在启动时会损坏：GRUB 把它紧接着内核加载，位于 IDT 和页分配器位图下方，之后它们覆盖了它的末尾。内核映像现在占用直到 4 MB 的内存，因此模块会加载在其上方。
- 测试框架：Bochs 可能在启动时中止（在没有声卡的宿主机上，其混音线程报 "buffer overflow detected"），现在给它配置了虚拟声音驱动；不变化的屏幕不再让驱动超时；Bochs 上的 `safemode` 和 `prev_release` 测试不再错过 GRUB 菜单（Bochs 可能在两次读屏之间就耗完 3 s 倒计时，所以这两项启动一份菜单会等待按键的 ISO 副本，并给菜单出现留出 90 s）；Bochs 有 90 s 打开其显示；`framebuffer` 测试在比较像素前等待崩溃横幅绘制完成；如果 `inputmon` 启动时丢掉了第一次按键，`raster` 测试会再按一次 Esc；`installer` 测试在安装过程还在打印时不再输入下一条命令；Bochs 虚拟机现在逐个启动，直到每个显示开始监听，因为同时启动两个可能抢占同一个 RFB 端口，导致其中一个在启动时退出（CI 上 `stability` 的 100 次启动中有 4 次）。

<!-- entry-sha256: 0e0add35b56357df -->
## [0.33.0] - 2026-12-13 - 第 33 阶段：QEMU 之外的测试套件

自动测试套件除了在 QEMU 上运行，现在也能在无界面的 Bochs 上运行，最初几次运行就发现了两个真实的缺陷：一个导致内核崩溃的伪中断，以及在没有 VBE 的显卡上黑屏。VirtualBox 留到以后：它需要硬件虚拟化，而测试宿主机没有。

### 修复
- **伪 IRQ 7 或 15 导致内核崩溃。** 当请求在 CPU 确认之前消失时，8259 PIC 会拉起其最低优先级的线路；IDT 只为有驱动的五条线路设置了门，因此伪 IRQ 7 打到了空条目上（#GP，错误码 0x13B）。现在每条 PIC 线路都有入口桩和门（`arch/x86/isr.asm`、`arch/x86/idt.c`），`irq_handler()` 读取 PIC 的 in-service 寄存器：伪 7 或 15 计入 `g_spurious_irqs` 且不发送 EOI（伪 15 只向主片发送）。由 Bochs 驱动发现，它发生在 PS/2 鼠标启动之后；真实 PC 也可能出现。新增用例 `spurious_irq`（docs/arch.md "Spurious interrupts"）。
- **没有 VBE 的 VGA 上黑屏。** GRUB 的 `vga` 视频模块对内核 1024x768x32 帧缓冲的请求回应了 16 色的 640x480；内核只在 24 或 32 bpp 帧缓冲上绘制，因此退回到向处于图形模式的显卡写 VGA 文本，结果只有串口有显示。GRUB 菜单（`tools/grub.cfg.in`）和已安装系统的 `core.img` 现在加载的 GRUB 视频驱动不含 `vga`，因此这样的 PC 会停留在文本模式，文本控制台可见。由 Bochs 驱动发现；`boot_ok` 现在要求屏幕上出现 shell 的横幅。

### 新增
- **Bochs 上的测试套件（第 33 阶段，docs/testing.md "Test drivers"）。** `tools/test/bochs_driver.py`：带 SeaBIOS 和无 VBE 的 PCI VGA 的 Bochs 2.7，COM1 写到文件，按键作为 RFB KeyEvent 发送，屏幕根据 RFB 像素与 VGA BIOS 字体对照读回，通过 Bochs 调试器读取客户机内存。`run.py --driver bochs`、`make test DRIVER=bochs`、`make test-bochs`、`make test-stable DRIVER=bochs`。Bochs 缺少的功能（AHCI、USB、QMP、gdb stub、帧捕获）报告为 SKIP 并附原因，绝不报告为 PASS；用例可以指定它在哪些驱动上运行（`DRIVERS`）。`--driver virtualbox` 报告为 SKIP：VirtualBox 需要 VT-x 或 AMD-V，测试宿主机没有。
- CI 任务 `bochs`：在每个分支上用 Bochs 运行 `make test`，在 `stable` 上运行 `make test-stable DRIVER=bochs`。
- 用例 `driver_check`：一个很小的 Multiboot2 内核（`tools/test/drivercheck/`），在每个驱动上证明串口、屏幕和按键可用，三重故障会报告为失败，内核无输出会让等待超时。
- `tools/compat/0.33/`：本版本的 `abicheck`，由 `compat` 用例在之后的每个内核上运行。

### 变更
- `kernel/version.h` 为 `0.33.0`，第 33 阶段。程序 ABI 仍为 0.32：没有系统调用变化。
- 测试框架：进程已消失或 QEMU 报告死亡状态（`query-status`）的虚拟机会让等待立即失败，而不是超时；`fat32` 和 `installer` 在驱动支持时把磁盘放在 AHCI 上，否则放在 IDE 上；`stability` 在 Bochs 上做 100 次不带 USB 的启动；当 `tools/prev/` 保存的版本早于 0.33.0 时，`prev_release` 在 Bochs 上为 SKIP，因为那些内核有伪 IRQ 7 崩溃问题。Bochs 使用 `clock: sync=slowdown` 运行，因此慢的 CI 运行器不再让 GRUB 倒计时在读到菜单前耗尽，启动时退出的 Bochs 会在失败信息中显示其日志末尾。
- IDT 的启动消息现在是 `[3] IRQ gates (32-47)`。
- `tools/prev/` 保存 v0.32.0 的快照（内核和 ramfs 在干净的工作树中从 `v0.32.0` 源码树构建），因此下一版本的 GRUB“上一版本”条目是 v0.32.0。

<!-- entry-sha256: 5e22976e565662a6 -->
## [0.32.0] - 2026-12-12 - 第 32 阶段：FAT32 和安装程序

FAT 驱动现在除 FAT16 外也能读写 FAT32，能在 MBR 分区中找到它的卷，安装程序可以把 BooleOS 装到空白磁盘上，之后仅靠 GRUB 即可单独启动，无需 ISO。

### 新增
- **FAT32（第 32-A 阶段，`docs/filesystem.md`）。** FAT 驱动（`kernel/fs/fat16.c`，名称保留）可挂载 FAT16 和 FAT32，按 FAT 规范由簇数决定类型：28 位 FAT 表项，根目录是一条簇链并在写满时增长，目录项中保存首簇号的高半部分，FSInfo 中的空闲簇计数和下一个空闲簇提示保持更新，并且只回写发生变化的 FAT 扇区（此前每次刷新都会把整个 FAT 写到每个副本）。在 FAT32 上启动配置扇区移到扇区 2，因为扇区 1 是 FSInfo。`tools/make_disk.sh` 制作一个 64 MB 的 FAT32 磁盘和一个 3 GB 的稀疏磁盘；新增用例 `fat32` 在 FAT32 上运行 selftest、扩展根目录、用 `fsck.vfat` 检查映像并挂载 3 GB 卷。FAT16 磁盘照旧工作。
- **分区磁盘（第 32-B 阶段，第一步）。** `kernel/fs/volume.c` 查找 FAT 卷：像以前一样位于扇区 0（"superfloppy"），或者当扇区 0 是 MBR 时，位于其分区表中第一个首扇区为 FAT 引导扇区的 FAT 分区（类型 0x04、0x06、0x0E、0x0B、0x0C）。FAT 驱动、启动配置扇区和 Safe Mode 磁盘界面都从该起点计数。`tools/make_disk.sh` 制作 `fat32-mbr` 磁盘（一个从扇区 2048 开始的 FAT32 分区，与安装程序将要创建的一致），`fat32` 用例在 AHCI 上启动它，用 mtools 和 `fsck.vfat` 检查写入的文件，并确认 MBR 和分区前的间隙未被改动。
- **安装程序（第 32-B 阶段，`docs/install.md`）。** 在 ISO 上执行 `run install` 会把 BooleOS 装到空白磁盘上：MBR 中写入 GRUB 的 `boot.img` 和一个从扇区 2048 开始的活动 FAT32 分区，GRUB 的 `core.img`（构建时由 `grub-mkimage` 生成）放在分区前的间隙中，然后把内核、ramfs 映像和 GRUB 菜单写到新卷上；之后该磁盘无需 ISO 即可单独启动。它会拒绝已挂载卷或扇区 0 有数据的磁盘（`--force` 会抹除后一种）。新增系统调用 46 到 49（`SYS_DISK_INFO`、`SYS_DISK_IO`、`SYS_DISK_FORMAT`、`SYS_BOOT_IMAGE`），配有 libnos 封装和 `kernel/disk_api.h` 中的 64 位结构体；内核自己完成 FAT32 格式化（`kernel/fs/fat_format.c`）。新增用例 `installer`：安装到空白 AHCI 磁盘，用 `fsck.vfat` 和 mtools 检查，不带光盘启动并在其中运行 selftest。selftest 为 49 项测试：新增的一项检查 `disk_info`，并确认卷挂载时原始 I/O 和格式化会被拒绝。
- `tools/compat/0.32/`：本版本的 `abicheck`，由 `compat` 用例在之后的每个内核上运行。

### 变更
- `kernel/version.h` 为 `0.32.0`，第 32 阶段。`kernel/abi_note.h` 中的程序 ABI 为 0.32，对应系统调用 46 到 49。
- `tools/prev/` 保存 v0.31.0 的快照（内核和 ramfs 在干净的工作树中从 `v0.31.0` 源码树构建），因此 0.32.0 的 GRUB“上一版本”条目是 v0.31.0。
- 内核和 `user/` 的 Makefile 现在跟踪头文件依赖（`-MMD -MP`）：修改 `kernel/abi_note.h` 之类的头文件现在会重新构建所有包含它的目标文件。此前增量构建会保留过时的目标文件（内核仍是旧 ABI 而程序是新 ABI 时会拒绝启动 shell）；`make test` 和 `make test-stable` 不受影响，因为它们从头构建。
- SDK 命名为 Anode（`docs/sdk.md`、`README.md`）；`ROADMAP.md` 计划在 1.0 之后把它移到独立仓库，作为包含交叉编译器、libnos 和 Balun 的软件包。
- `ROADMAP.md`：在 DOOM 移植与 1.0 之间新增第 35 阶段：在 ABI 冻结前对每个系统调用和结构体做全面审查（规则 R1 到 R13、错误、标志、大小、64 位准备情况、命名、文档），修复 DOOM 暴露的问题，以 1.0 的 `compat` 程序作为每个 1.x 都要通过的套件进行冻结，编写应用开发指南，以及由项目所有者在打 `v1.0.0` 标签前用 DOOM 测试的候选版本（`v1.0.0-rc.N`）。`docs/compatibility.md` 随之更新。
- `ROADMAP.md`：新增子阶段 34-A0，即 DOOM 引擎需要的 C 库（基于文件的 stdio、string、ctype、stdlib、基于 34-B 内存预留的 `malloc`、sleep），清单取自引擎源码；引擎基础为 doomgeneric；原先称引擎不需要 `malloc` 的那一行已更正。

### 修复
- selftest 47（启动状态）用 `__builtin_ia32_readeflags_u32()` 读取 EFLAGS，某些 GCC 13 构建（Ubuntu 24.04 的 GCC 13.3 在 `-O2` 下，由 Balun 的线程发现）会把它编译成 `pop` 到一个相对 `esp` 的槽位，与测试随后读取的位置相差 4 字节，导致测试在正确的内核上失败。现在它调用新的 libnos 辅助函数 `nos_debug_flags()`，其机器码位于 `user/lib/arch/<arch>/nos_arch.h`，并通过寄存器返回值。构建发布版本的 i686-elf GCC 13.2 未受影响。

<!-- entry-sha256: e2996da84bd16f52 -->
## [0.31.0] - 2026-12-12 - 第 31 阶段：全面打磨

程序可以使用浮点运算，以确定的状态带参数启动，并能在文件中定位（seek），这些是 DOOM 移植所需要的。shell 获得了此前缺少的文件命令和更清晰的错误信息，PS/2 鼠标可以与 USB 鼠标并用，`exec()` 也不再丢失一启动就结束的程序的踪迹。

### 新增

- 程序的浮点支持（第 31 阶段，docs/scheduler.md "Floating point"）：内核在启动时开启 x87 单元（CPU 支持时也开启 SSE），并在每次切换时保存各进程的寄存器。程序和 SDK 不再以 `-mno-sse -mno-mmx -mno-80387` 构建；`float` 和 `double` 默认使用 x87，使用 SSE 需加 `-msse2 -mfpmath=sse`。
- 新程序的栈上带有 `argc`、`argv` 和空的 `envp`，就像调用了 `_start(int argc, char **argv, char **envp)` 一样（docs/sdk.md "Starting a program"）。`void _start(void)` 仍然可用。`run prog a b` 会传递程序名之后的单词。
- `SYS_SEEK` (45)，libnos 的 `nos_seek()`：移动已打开文件的位置，偏移量是用户内存中的一个 `int64_t`；对管道或屏幕返回 `NOS_ESPIPE` (29)。`kernel/file_seek.h` 定义了 `NOS_SEEK_SET`、`NOS_SEEK_CUR`、`NOS_SEEK_END`。
- shell 命令 `rm`、`rmdir`、`cp` 和 `mv`（docs/shell.md "File commands and error messages"）。`cp` 拒绝把文件复制到它自身或正在使用的文件上；`mv` 先复制再删除源文件，若删除失败则保留源文件。
- 在 shell 启动前打印 `[BOOT] Kernel ready in N ms`，从定时器启动时算起；`boot_ok` 把它记在宿主机实际耗时旁（仅供参考，没有阈值）。
- 测试框架用例 `shell_files`：新的文件命令、一条很长的 `echo` 和一行 300 个字符的输入。
- PS/2 鼠标（`kernel/drivers/ps2_mouse.c`，docs/input.md）：i8042 第二端口、IRQ 12、标准 3 字节数据包，以设备 id 2（`INPUT_DEV_PS2_MOUSE`）送入 Deflection，因此 Raster 和 `SYS_INPUT_EVENT` 像读取 USB 鼠标一样读取它。启动日志显示 `[MOUSE] PS/2 mouse... OK` 或 `none`。运行网站 Try It 的 v86 只有 PS/2 鼠标。
- 用 `;` 在一行中执行多条 shell 命令（docs/shell.md）。
- 测试框架用例 `ps2_mouse`：不带 USB 启动，移动鼠标、左键和右键单击，期间按一个键，通过 `inputmon` 读取。
- `tools/compat/0.31/`：本版本的 `abicheck`，由 `compat` 用例在之后的每个内核上运行。
- selftest 46（浮点状态在切换后保持）、47（启动状态和 argc/argv）和 48（seek）；共 48 项测试。

### 变更

- `kernel/version.h` 为 `0.31.0`，第 31 阶段。`kernel/abi_note.h` 中的程序 ABI 为 0.31，对应 `SYS_SEEK`。
- `tools/prev/` 保存 v0.30.0 的快照（内核和 ramfs 在干净的工作树中从 `v0.30.0` 源码树构建），因此 0.31.0 的 GRUB“上一版本”条目是 v0.30.0。
- 程序启动时 EFLAGS 为 0x202，`eax`、`ebx`、`ecx`、`edx`、`esi`、`edi`、`ebp` 为零，而不是内核的标志和残留寄存器值（docs/compatibility.md R11）。
- shell 错误信息用一句平实的话说明出了什么问题，每条都以命令名开头（`kill: no such process`、`shell: command not found: x`）。

### 修复

- 改写一个已打开的文件后，其描述符仍指向文件已释放的旧簇：`vfs_write_all` 现在会刷新描述符的首簇和大小。
- `SYS_GETARG` 的参数是一个全局变量，会被下一次 `exec()` 覆盖，因此较晚请求的程序可能拿到另一个程序的参数。现在每个进程保留自己的副本。
- 对于已启动的程序，`exec()` 可能返回 0：很短的程序可能在内核读到它的 pid 之前就运行、退出并释放了槽位，随后的焦点组写入会落到该槽位的下一个使用者上。现在程序以阻塞状态创建，读出 pid 之后才置为就绪；`exec_pipe()` 和 Super 键的启动器也一样。

<!-- entry-sha256: 73079f4311ae451b -->
## [0.30.0] - 2026-12-12 - 第 30 阶段：第二轮审计修复

程序崩溃现在只结束该程序，两个程序同时写文件不再可能损坏磁盘，内核也写明了它对机器的假设以便移植。机器启动时按下按键不再导致键盘失灵。

### 新增
- selftest 44（“程序中的故障只结束该程序”）和 45（“两个进程同时写文件不会把文件搞混”）（共 45 项测试）。
- `portable_build` 还会为 x86-64 检查每个内核 C 文件，并把 R8 警告当作错误（`-fsyntax-only`，使用 x86 arch 头文件；目前还没有 `arch/x86_64`）。
- 测试用例 `kbd_early`：用 QEMU 的 gdb stub 在 PIC 复位前停住 CPU（`tools/test/qemu_driver.py` 中的一个小客户端，不需要 gdb），向 PS/2 控制器放入一个按键字节，然后检查键盘仍然可用（docs/testing.md）。
- `tools/compat/0.30/`：本版本的 `abicheck`，由 `compat` 用例在之后的每个内核上运行。
- `include/arch/page.h`（`ARCH_PAGE_SIZE`，x86 上为 4096）以及 `include/arch/cpu.h` 中的屏障辅助函数 `cpu_wmb()`、`cpu_rmb()` 和 `cpu_mb()`。

### 变更
- `kernel/version.h` 为 `0.30.0`，第 30 阶段。
- `tools/prev/` 保存 v0.29.0 的快照（内核和 ramfs 在干净的工作树中从 `v0.29.0` 源码树构建），因此 0.30.0 的 GRUB“上一版本”条目是 v0.29.0。
- **程序崩溃不再让整台机器停下**（第 30 阶段）：ring 3 中触发的除法错误、错误地址、保护故障或任何其他异常只结束该程序。它的文件被关闭，子进程被回收，等待它的进程被唤醒，串口日志和屏幕上显示 `[FAULT] stopped NAME (pid N): <exception> at 0x..., address 0x...`。启动 shell 是例外：没有东西会重启它，因此它出故障仍走崩溃流程进入 Safe Mode，这正是 shell 的 `crash` 命令所测试的。NMI、双重故障或机器检查无论发生在哪里仍会让机器停下。
- **FAT16 一次只做一个操作**（第 30 阶段）：每个公开的 FAT16 调用在整个操作期间持有一把锁，而不只是按扇区加锁，因此两个程序同时写文件不再可能选中同一个空闲簇或目录槽位。该锁睡眠等待而非自旋，可递归，持有者死亡时会释放；在调度器运行之前（启动、Safe Mode）不加锁。
- **内核中的机器假设**（docs/compatibility.md R8）：页大小一律来自 `PAGE_SIZE`，而不是 `0x1000`/`0xFFF`；AHCI、xHCI 和 e1000 驱动在通知设备前放置写屏障，在读取设备写入内容后放置读屏障；系统调用处理程序以 `uaddr_t`（指针大小）保存用户地址，以 `uintptr_t` 保存 MMIO 地址；`arch_enter_user()` 接受 `uintptr_t`。驱动中依赖 i686 低端内存 1:1 映射的地方有注释说明。
- ramfs 逐字节读取条目数，如果映像未按 4 字节对齐或其表超出末尾，则不保留 ramfs。`ramfs_count()` 和 `ramfs_entry()` 取代了从 `ramfs.c` 之外通过 `ramfs_base` 读表。

### 修复
- **内核启动时按键不再让键盘失灵**（在网站的 "Try BooleOS" 页面上发现）：为离开 GRUB 菜单按下的 Enter 在内核设置中断时松开，其字节留在 PS/2 控制器中，PIC 复位丢失了它的 IRQ1，因此在 v86 和真实 PC 上键盘直到重启前都没有反应。`keyboard_init()` 现在丢弃这样的字节（启动画面在 `[KB]` 行显示丢弃了多少个），IRQ1 处理程序忽略没有数据可读的中断。
- `kmalloc()` 用 `& ~3U` 对大小取整，它只有 32 位宽：在 64 位构建上会截断所有大小。现在按指针大小取整（i686 上为 4 字节，因此这里没有变化）。
- `release_checklist` 过去把存储的 `ABICHECK.out` 第一行与发布版本号比较；现在与 `kernel/abi_note.h` 的程序 ABI 比较，0.30 将其保持在 0.29（没有系统调用变化）。
- 自 0.22 起记录在案的 FAT16 竞争问题（两个进程写同一个目录扇区）由上述锁解决。

<!-- entry-sha256: 2c787f3f8c77b35f -->
## [0.29.0] - 2026-12-12 - 第 29 阶段：系统调用兼容性

程序现在有了具名错误码、不会回绕的时钟，以及拒绝未知内容的调用。从现在起，每个版本都会保存一个测试程序，之后的内核必须让它无需修改就能继续运行；应用还可以在单个目录中为每种架构分别提供一个构建。

### 新增
- 错误码（第 29 阶段，docs/compatibility.md R6）：`kernel/nos_errno.h` 用 Linux 的编号为它们命名（`NOS_ENOENT` 2、`NOS_EBADF` 9、`NOS_EINVAL` 22 等），失败的系统调用现在返回说明原因的负错误码，而不是单纯的 -1。`docs/syscalls.md` 有一节 "Errors" 说明每个错误码在这里的含义。用 `< 0` 判断的程序照常工作；用 `== -1` 判断的程序则看不到大多数失败了。
- `SYS_CLOCK` (43)：自启动以来的时间，以纳秒为单位，写入程序传入的一个 `uint64_t`（R4）。实时时钟 id 已预留，在有 RTC 驱动之前返回 `-ENODEV`。内核保存 64 位节拍计数，因此该时钟不会像 `SYS_UPTIME` 那样在 497 天后回绕。
- `SYS_ICMP_ECHO` (44)：即 `SYS_PING`，但超时以毫秒计，往返时间以纳秒计，`nos_echo_t` 中带 size 字段（R5），并返回错误码。shell 的 `ping` 使用它；输出保持不变。
- libnos：`nos_clock()` 和 `nos_icmp_echo()`。`nos_setcolor()` 和 `nos_set_raw_mode()` 现在返回内核的结果。
- selftest 43 "error codes and the nanosecond clock"（共 43 项测试）。`ahci_disk` 用例从 `selftest` 用例读取预期总数，而不是固定数字。
- `docs/syscalls.md` 新增 *since* 和 *status* 两列（R12），由 `release_checklist` 检查：每个调用两者都要有，*since* 不能比当前版本新，且 1.0 之前没有任何调用是 `stable`。
- **二进制兼容性测试**（`make test` 用例 `compat`，即支撑 1.0 承诺的检查）：`tools/compat/X.Y/` 保存早期版本编译好的程序，以及每个程序必须打印的行（`*.out`，每行一个正则表达式），该用例在当前内核上运行它们全部。起点是 0.27（在程序带 ABI note 之前构建）和 0.28 的 SDK `hello`。从 0.29 起每个版本都加入由新的 `user/abicheck.c` 构建的 `ABICHECK.ELF`：它调用进程、文件、管道和时钟相关调用并打印得到的错误码，因此之后的内核中任何一处改变都会让构建失败。`release_checklist` 检查本版本自己的 `ABICHECK` 文件存在。格式见 `tools/compat/README.md`。
- `docs/syscalls.md` 拆分为两部分：调用列表及其参数和结果在每种架构上相同，"x86 32-bit binding" 一节说明程序在该架构上如何进入内核（`int 0x80`、寄存器）。它还说明哪些调用打印供人阅读的文本（`SYS_PS`、`SYS_READDIR`、`SYS_PCI_LIST`、`SYS_USB_LIST`），这些不是可供解析的格式（R11）。

### 变更
- `kernel/version.h` 为 `0.29.0`，第 29 阶段。
- 由于错误值和两个新调用改变了程序 ABI，它现在是 0.29（`kernel/abi_note.h`）。0.28 的程序仍能加载（1.0 之前的策略，R10）。
- `SYS_UPTIME` 和 `SYS_PING` 已过时：在 1.0 移除之前它们照常工作。`fetch` 和 `sdk/hello.c` 用 `nos_clock()` 读取时间。
- `SYS_SET_RAW_MODE` 只接受 0 和 1，`SYS_SETCOLOR` 只接受颜色 0 到 15；其他值返回 `-EINVAL`（R5）。
- **支持多种架构的应用**（`docs/compatibility.md`）：应用可以是一个目录 `NAME.APP`，其中每种架构一个 ELF（目前是 `I686.ELF`）和一个 `key=value` 的 `MANIFEST`（名称、版本、架构、abi）。`run name.app` 加载适用于本机的文件；没有本机构建的应用会以 `-ENOEXEC` 失败并说明。内核不读取清单的任何内容：和所有程序一样，由 ELF 的 ABI note 决定。`tools/mkapp.py` 生成该目录；`make test` 用例 `app_dir`。测试框架现在可以把文件放进测试磁盘上的目录里。
- `CLAUDE.md`：新增两条 Definition of Done：从 0.29 起的版本要保存其 `ABICHECK` 文件，新系统调用要在 `docs/syscalls.md` 中写明 *since*/*status* 并使用具名错误码。
- 用户程序和 SDK 示例链接 libgcc（`-lgcc`），即编译器用于在 32 位 CPU 上做 64 位除法的整数辅助函数。此前对 `uint64_t` 做除法的程序无法链接。
- `tools/prev/` 保存 v0.28.0 的快照（内核和 ramfs 在干净的工作树中从 `v0.28.0` 标签构建），因此下一版本的 GRUB“上一版本”条目是 v0.28.0。
- CI 新增第二个任务 `newest-gcc`：用最新的 GCC 版本（`gcc:latest`）运行 `source_rules` 和 `portable_build`，因此只有较新编译器才给出的警告在 CI 上也会失败（docs/testing.md，"CI"）。

### 修复
- `edit` 在一个 `char[32]` 中构造 32 个空格的行，没有为字符串的 0 留位置。GCC 15 及以后版本会对此警告（`-Wunterminated-string-initialization`），因此在装有 GCC 16 的机器上 `portable_build` 失败，而 CI 的旧编译器通过了。现在数组留出了 0 的位置，并且 `source_rules` 对任何被字符串恰好填满的 `char` 数组报错。

<!-- entry-sha256: b93c6851ffe7fe13 -->
## [0.28.0] - 2026-12-12 - 第 28 阶段：帧缓冲和 Raster 图形界面

BooleOS 现在默认启动进入图形启动器。控制台用 BooleOS 自己的字体绘制在帧缓冲上，Raster 以磁贴形式显示程序，可用键盘或鼠标打开，Windows 键在任何地方都能打开 Raster。程序现在携带构建时所用的 ABI 版本，源代码遵循使其能移植到 1.0 之后计划架构的规则。

### 变更
- `kernel/version.h` 为 `0.28.0`，第 28 阶段。
- `tools/prev/` 保存 v0.27.0 的快照（内核和 ramfs 在干净的工作树中从 `v0.27.0` 标签构建），因此下一版本的 GRUB“上一版本”条目是 v0.27.0。
- **系统调用拒绝它不认识的内容**（`docs/compatibility.md` R5）：`SYS_INPUT_EVENT` 遇到未知标志位返回 -1，`SYS_FB_TAKE` 只接受 0 或 1，`SYS_FB_BLIT` 检查 `fb_rect_t` 的新 `reserved` 字段（现在为 24 字节）。未知的系统调用号只记录到串口；此前还会在屏幕上打印一行，因此任何程序都能借它往屏幕上写内容。
- 内核、程序和 SDK 以 `-mno-sse -mno-mmx -mno-80387` 构建：内核尚未在进程间保存 FPU 寄存器（第 31 阶段），因此浮点运算是构建错误，而不是悄无声息的数据损坏。
- `portable_build` 还以 `-funsigned-char`、`-Wcast-align=strict` 构建，并把指针大小转换警告当作错误。
- 测试用例按标题选择 GRUB 条目（`tools/test/qemu_driver.py` 中的 `grub_boot()`），从不按位置选择，因为 nightly、stable 和快照构建的菜单不同。
- `sdk/Makefile` 和 `user/Makefile` 接受 `ARCH`（`x86`），并把 `user/lib/arch/$(ARCH)` 加入头文件搜索路径。
- `nightly` 和 `current` 上的 CI 把测试用例分成三个并行任务运行（`make test SHARD=k/3`，按每个用例的 `COST` 均衡分组），约 3.5 分钟而不是 7 分钟；每个用例仍运行一次。`stable` 上的发布门禁不变。
- 当 `exec()` 失败时，`run` 显示 "could not start the program (reason above)" 而不是 "program not found"，因为它上面的内核行已经给出了原因。
- 启动和 `exec` 行把地址打印成 `0x0x...`（消息和 `console_put_hex()` 都加了 `0x`）；现在只打印一次 `0x...`。

### 新增
- `docs/compatibility.md`：长期兼容性计划。从 1.0 起 ABI 承诺什么（内核系统调用接口，因为 libnos 是静态链接的），现在就生效的十三条规则及各自的强制检查（固定布局结构体、64 位时间和偏移、拒绝未知标志、只通过 libnos 调用、针对第二种架构的 CI 构建），1.0 之前每个阶段要做的工作，1.0 之后的移植计划，其他系统遇到过什么问题，以及哪些内容不会支持。`README.md` 和 `ROADMAP.md` 的第 29 阶段链接到它。
- **Cathode，帧缓冲控制台（第 28-A 阶段）。** GRUB 现在设置 1024x768x32 线性帧缓冲（一个可选的 Multiboot2 标签，因此没有帧缓冲的机器和以前一样以文本模式启动），`kernel/drivers/cathode.c` 在上面绘制：像素、矩形和 BooleOS 自己的 5x8 字体字形（`tools/font/booleos-5x8.txt`，由 `tools/gen_font.py` 转为 `kernel/drivers/font_data.c`）。80x25 控制台以 2 倍缩放、VGA 调色板居中绘制在上面，因此以前打印的一切看起来都一样。分页开启后帧缓冲映射到内核的 MMIO 窗口。新增 GRUB 条目 `BooleOS (text mode)`；Safe Mode 和上一版本条目保持文本模式。详见 `docs/graphics.md`。
- **Raster，图形启动器（第 28-B 阶段）。** shell 中的 `raster`：一个磁贴网格，可用方向键加 Enter 或 USB 鼠标选择。磁贴在控制台上运行其程序，按一个键后返回。磁贴来自 ramfs 中的 `raster.apps` 和磁盘上的 `/apps.txt`（`program|label|description`，最多 64 个），因此加一行就能出现新程序；网格适应屏幕大小，磁贴超过一屏时分页，可用 PgUp/PgDn、Home/End 和 `<` `>` 按钮翻页。
- `SYS_FB_INFO` (40)、`SYS_FB_TAKE` (41) 和 `SYS_FB_BLIT` (42)：程序读取屏幕大小、从控制台接管屏幕并向其复制像素。进程退出时归还屏幕。libnos 封装 `nos_fb_info()`、`nos_fb_take()`、`nos_fb_blit()`。
- 崩溃处理程序在打印前收回屏幕，因此崩溃文本会显示在程序画面之上。shell 中的 `crash fb` 可测试这一点。
- **程序的可移植性规则（第 28-C 阶段，`docs/compatibility.md`）。** 程序只通过 libnos 访问内核；进入内核的指令以及 libnos 需要的其他机器码放在 `user/lib/arch/x86/nos_arch.h`。`nos_syscall()` 和 `nos_debug_fault()` 取代了 `selftest` 和 shell 的 `crash` 命令原有的内联汇编。ABI 结构体（`input_event_t`、`fb_info_t`、`fb_rect_t`）的大小和偏移在编译时检查（`kernel/abi.h`）。规则写在 `CLAUDE.md`。
- 测试用例 `framebuffer`（每个控制台字符格与屏幕像素比较、`crash fb`、文本模式条目）、`raster`（Raster 中的按键和 USB 鼠标，按像素检查，外加来自 `/apps.txt` 的 27 个磁贴分三页）和 `portable_build`（libnos、每个程序和 SDK 示例以 `-Werror` 为 x86-64 编译，不用 QEMU）。当 `user/` 或 `sdk/` 在 `user/lib/arch/` 之外出现汇编，或 `font_data.c` 与字体文件不一致时，`source_rules` 也会失败。
- 测试驱动既能从文本模式也能从帧缓冲读取屏幕。
- selftest 42：未知标志位和非零保留字段会被拒绝（共 42 项测试）。
- **每个程序中的 BooleOS ABI note**（docs/compatibility.md R10）：libnos 加入一个 28 字节的 ELF note（`PT_NOTE`，所有者 `BooleOS`），记录程序构建时的 ABI 版本（`kernel/abi_note.h`，0.28）。`exec()` 在加载前读取它：为更新 ABI 构建的程序会被拒绝，并提示 "this program needs BooleOS X.Y or later"；没有 note 或 note 较旧的程序仍然运行，只在串口日志中给出警告。从 1.0 起 note 为必需项，1.0 之前构建的程序会被拒绝并提示 "recompile it"。
- 测试用例 `abi_note`（标记为 255.0 的副本被拒绝，没有 note 的副本可以运行）；`elf_load` 检查每个构建出的程序都带有当前 note，并在手工构造的 note 上运行该策略。
- **Super（Windows）键**在任何地方打开 Raster：在 shell 提示符处、在从 shell 启动的程序之上，或在从 Raster 启动的程序之上。下面的程序等待并保持原处（shell 保留输到一半的行），也收不到任何输入到 Raster 的按键。在 Raster 内按 Super 会关闭它。新增 `kernel/launcher.c`，docs/input.md "Super key"，测试用例 `super_key`。
- 程序占用帧缓冲期间写到控制台的文本只进入串口日志，因此控制台恢复时不会再出现在控制台上。
- ROADMAP：窗口和 Alt+Tab 移到 "After 1.0: windows"。
- **启动菜单：** 默认条目以 `gui` 启动，shell 在第一个提示符前打开 Raster（按 Esc、Super 或退出磁贴回到提示符）。"BooleOS (GUI debug)"（仅 nightly 构建）取代 "serial debug mode"：带 `debug` 串口详细信息，进入 shell，不开 Raster。"BooleOS (text mode)" 是 VGA 文本 shell。
- Safe Mode 的 Reboot 子菜单："3. GUI debug (reset boot failure counter)" 写入一次性的 `next_boot=guidebug` 键；下一次启动是 GUI debug 启动（`[BOOT] GUI debug (asked for in Safe Mode)`），再下一次恢复正常。docs/safemode.md "Boot menu"，测试用例 `boot_menu`。

### 修复
- 启动失败计数器只在第一次从 fd 0 读取键盘时清零。默认条目打开 Raster，而 Raster 读取的是输入事件，因此停留在 Raster 的启动被算作失败启动，连续三次会导致下一次进入 Safe Mode。现在第一次读取输入事件也算数（`boot_menu` 在 Raster 打开时检查该计数器）。
- 测试驱动可能在 GRUB 还在绘制菜单时就读取它（某个条目被截断在 "(previous rel"）；现在它会等待最后绘制的倒计时行。
- `BooleOS (text mode)` 和 Safe Mode 启动条目进入了帧缓冲：GRUB 的 multiboot2 加载器在 `gfxpayload=text` 之后又根据内核的帧缓冲请求设置了图形模式。现在 `gfxpayload=text` 放在 `multiboot2` 和 `module2` 行之后。

<!-- entry-sha256: 0ed9500109020fb2 -->
## [0.27.0] - 2026-12-12 - 第 27 阶段：内核内存和 arch/x86

内核现在可以使用 8 MB 以上的内存并运行最大 16 MB 的程序，x86 专有代码放在独立目录中，为 1.0 之后的其他架构做好准备。

### 新增
- **8 MB 以上的内核内存（第 27-A 阶段）。** 内核现在在 `0xC0000000` 处有物理内存的直接映射（4 MB 页，最多 512 MB），在 `0xE0000000` 处有 64 MB 的堆，在 `0xE4000000` 处有 MMIO 窗口（`vmm_map_mmio()`）。PMM 管理最多 512 MB 并优先分配高端页框；`pmm_alloc_page_low()` 为有需要的驱动（e1000 环）提供 16 MB 以下的页框。地址空间表见 `docs/memory.md`。
- `exec()` 接受最大 16 MB 的程序（此前上限为 192 KB）。测试用例 `bigprog`：一个带 1 MB 已初始化数据和 4 MB `.bss` 的程序复制到磁盘上运行四次；逐字节检查，且首次运行后 `Heap`/`PMM` 不得变化。测试用例 `heap`：运行一次后 `Heap` 空闲超过 1 MB，多轮短程序加另一个大程序后 `Heap` 和 `PMM` 保持不变。
- `LICENSES/GPL-3.0-or-later.txt`，即以 SPDX 名称保存的 `COPYING` 副本，使源码树符合 REUSE 布局（`reuse lint`）。`release_checklist` 用例检查每个许可证在 `LICENSES/` 中都有对应文件且副本一致。
- `docs/arch.md`：哪些内容是 x86 专有的，以及移植需要实现的接口。
- selftest 测试 35-41（第 27 阶段），共 41 项：一个 12 MB 的程序（`bigmem`，ramfs 中新增）在 8 MB 以上运行并归还其页；200 轮 `fork()`+`exec()`+退出不泄漏任何页、堆字节或进程槽位；无效系统调用号返回 -1；系统调用拒绝内核地址和跨入内核空间的缓冲区；对不存在的程序执行 `exec()` 会干净地失败；一次 50 节拍的定时等待，测试框架同时用宿主机时钟计时；以及磁盘写满测试，两次填满磁盘，检查写入干净地失败、文件保持完好、空间能收回。磁盘写满测试只在带标记文件 `FULLTEST.OK` 的磁盘上运行，测试框架在其测试磁盘上放置该文件。
- 测试用例 `input_queue`：`make test-input` 在宿主机上用 `tools/test_input_queue.c` 构建真正的 `kernel/input.c`（事件顺序、设备 id、修饰键、按键产生的文本、队列已满、回绕）。用户空间无法注入输入事件，这样避免了一个仅供测试的系统调用。
- 测试用例 `mem_sizes`：分别用 32 MB 和 1 GB 内存启动；PMM 在 512 MB 上限内管理现有内存，`bigprog` 在两者上都能运行。
- 测试驱动中的 `Vm(disk_files=...)` 在启动前把宿主机文件复制到虚拟机的 FAT16 磁盘上，`Vm(mem=...)` 设置内存大小。

### 变更
- **从本版本起，`user/lib/`（libnos：系统调用封装、printf 系列函数、消息表）采用 MIT 许可证**，与 `sdk/` 一样；在 0.25.0 和 0.26.0 中它是 LGPL-3.0-or-later，那些版本保持原许可证。程序静态链接这些库，在 LGPL 下闭源程序必须提供目标文件以便能重新链接库；在 MIT 下只需附带声明。内核、工具和用户程序仍为带系统调用例外的 GPL-3.0-or-later。`COPYING.LESSER` 已删除，因为不再有任何 LGPL 文件；`LICENSE`、系统调用例外文本、`README.md`、`CONTRIBUTING.md`、`CLAUDE.md`、`PROGRESS.md`、`docs/quickstart.md`、发布版 `README.txt` 模板和 `release_checklist` 随之更新。
- `kernel/version.h` 为 `0.27.0`，第 27 阶段。
- `tools/prev/` 保存 v0.26.0 的快照（内核和 ramfs 在干净的工作树中从 `v0.26.0` 标签构建），因此下一版本的 GRUB“上一版本”条目是 v0.26.0。
- `tools/verify_release.sh` 通过 GitHub 的 REST API（`gh api`）读取 Release 并下载其 zip，而不是用 `gh release view`/`gh release download`，因此在没有 GraphQL API 的环境中也能运行。
- `CLAUDE.md`：发布 Release 后，发布清单会运行网站的 `update.yml` 工作流，使网站显示新版本。
- 页表、用户页框、AHCI 和 xHCI 环以及 ELF 加载器通过 `phys_to_virt()` 访问物理内存，而不是依赖恒等映射的页框。恒等映射现在只覆盖前 8 MB，供启动代码和旧式驱动使用。
- **x86 代码移到 `arch/x86/`（第 27-B 阶段）。** 启动代码、GDT/IDT/PIC/TSS/PIT、上下文切换、用户态入口、Multiboot2 解析和分页代码现在位于 `arch/x86/`。内核其余部分使用 `include/arch/` 中小型的中立接口（`cpu.h`、`io.h`、`interrupts.h`、`timer.h`、`context.h`），而不是内联的 `cli`/`sti`/`hlt`、到处复制的端口 I/O 辅助函数和 `process.c` 中手工构造的 x86 栈帧。行为没有变化。现在当在 `arch/` 之外使用汇编或某个 `arch/` 头文件时，`source_rules` 测试用例会失败。
- `make test-elf` 用更粗的截断步长和更少的模糊测试轮次检查大程序（按文件大小或内存大小），因此仍能在几秒内跑完。

### 修复
- 在写满的 FAT16 磁盘上改写文件（`SYS_WRITE_FILE`）会损坏它并丢失空间：`fat16_write_file()` 先释放旧簇、写入其中，然后在新内容放不下时失败。现在它先检查空间，尽可能写入新簇，之后才释放旧链，当内容放不下时返回 -1 且什么都不改变。由新的磁盘写满 selftest 发现。
- 测试驱动用错误的记录大小读取进程表，因此状态转储中第一个之后的每个槽位都是垃圾数据。
- 新程序的用户栈没有清零，因此它启动时可能带有之前某个进程在相同页框中留下的字节。`exec()` 现在像 ELF 加载器对代码和数据所做的那样，把栈页框清零。
- shell 的欢迎行在破折号位置显示了三个错误字符：消息中含有 UTF-8 的长破折号，VGA 文本模式（代码页 437）将其画成另外三个字符。该行、`help` 文本和内核的 "no module" 启动行现在使用纯 ASCII，当 `kernel/`、`user/` 或 `sdk/` 中的字符串字面量含有非 ASCII 字符时，新的宿主机用例 `source_rules` 会失败。

<!-- entry-sha256: d341cb8bd71ae3a6 -->
## [0.26.0] - 2026-12-12 - 第 26 阶段：通过 xHCI 的 USB HID

BooleOS 现在通过 xHCI 控制器驱动 USB 键盘和鼠标，每个输入设备都汇入一个程序可读取的事件队列。

### 新增
- **通过 xHCI 的 USB 键盘和鼠标（第 26-A 到 26-E 阶段）。** `kernel/drivers/xhci.c`：按 PCI 类别找到控制器，从 BIOS 接管它，复位，建立命令环、事件环和设备上下文数组（8 MB 以下的静态内存），复位接有设备的根集线器端口，并逐一枚举（Enable Slot、Address Device、描述符、SET_CONFIGURATION；对 HID 启动键盘或鼠标还有 SET_PROTOCOL、SET_IDLE，以及为其中断端点执行 Configure Endpoint）。启动枚举之后，事件环由定时器中断排空。`kernel/drivers/usb_hid.c` 把启动报告转换为输入事件，并在主机端实现按键重复（500 ms 后开始，之后每 40 ms 一次）。尚不支持热插拔、集线器或中断；Safe Mode 仍只支持 PS/2。详见 `docs/usb.md`。
- **Deflection，所有设备共用一个输入队列（第 26-F 阶段）。** `kernel/input.c`，带有 `input_event_t` 以及 `kernel/input_event.h` 中的 BooleOS 键码。PS/2 驱动和 USB HID 驱动推送按键、移动和按钮事件；`SYS_READ`、`SYS_READ_RAW`（编辑器）、崩溃画面和 Safe Mode 从中读取，因此 USB 键盘在 PS/2 键盘能用的任何地方都能用。详见 `docs/input.md`。
- `SYS_USB_LIST` (38) 配 shell 命令 `lsusb`，以及 `SYS_INPUT_EVENT` (39) 配程序 `inputmon`，它持续打印事件直到按下 Esc。libnos 封装 `nos_usb_list()` 和 `nos_input_event()`。
- 测试用例 `usb_hid`：用 `qemu-xhci`、`usb-kbd` 和 `usb-mouse` 启动；检查枚举、`lsusb`、在 USB 键盘上输入的 shell 命令、`inputmon` 中的设备 id、按键重复、鼠标移动和单击，以及被 `inputmon` 读走的按键不会到达 shell。测试驱动中新增 `Vm(usb=True)`、`press(..., device=USB)` 和 `mouse_move()`/`mouse_button()`。
- `kernel/drivers/pci.c` 中新增 `pci_find_class()`。

### 变更
- `kernel/keyboard.c` 不再保留字符缓冲区：它把扫描码转换为键码并推入输入队列。
- `kernel/version.h` 为 `0.26.0`，第 26 阶段。
- `tools/prev/` 保存 v0.25.0 的快照（内核和 ramfs 在干净的工作树中从 `v0.25.0` 标签构建），因此下一版本的 GRUB“上一版本”条目是 v0.25.0。
- 发布门禁的 `stability` 用例现在把每台虚拟机启动到 shell 提示符，而不只是到 FAT16 那一行，并且每隔一次启动带有 USB 控制器、键盘和鼠标。

### 修复
- **在 "Shell started!" 之后立即三重故障，高负载下大约每 200 次启动出现一次。** `scheduler_run_once()` 在 `context_switch()` 保存调度器栈指针之前的几条指令处，就把进程标记为当前且运行中。在这个间隙中发生的定时器节拍如果发现时间片已用完，就会通过一个尚未保存的栈指针（首次切换时为 0）切回调度器。时间片之所以可能看起来已用完，是因为当宿主机繁忙时，QEMU 会把延迟的节拍成批投递。现在只有当节拍打断的正是该进程（即处理程序运行在该进程自己的内核栈上）时，定时器才抢占进程。由发布门禁发现（`usb_hid` 卡住过一次）；一个把该间隙保持 12 个节拍的构建在修复前每次启动都卡住，修复后能正常启动。详见 `docs/scheduler.md`。

<!-- entry-sha256: 5467e74dc718f5ad -->
## [0.25.0] - 2026-12-12 - 第 25 阶段：AHCI 磁盘驱动

BooleOS 现在可以使用 AHCI 控制器后面的 SATA 磁盘。本版本还加入了 `stable` 发布必须通过的检查、从本版本起代码采用的新许可证，以及更长的路线图。

### 新增
- **AHCI (SATA) 磁盘驱动（第 25 阶段）。** `kernel/drivers/ahci.c`：按 PCI 类别找到控制器，启动第一个 SATA 端口，读取 IDENTIFY（LBA48 和容量），并以轮询方式逐扇区执行 `READ DMA EXT`/`WRITE DMA EXT`，在单条命令期间关中断，只使用静态缓冲区（因此在 Safe Mode 中以及 PMM/堆/调度器就绪之前都能工作），每个等待都有上限，失败时复位端口。后端由 HAL 选择：`block_init()` 有 IDE 磁盘就用它，否则用 AHCI 磁盘；`block_vmm_ready()` 在 `vmm_init()` 之后（在 `kmain` 和 Safe Mode 自己的初始化中）映射控制器寄存器。同一内核现在也能在 QEMU 的 `-machine q35` 上启动。详见 `docs/ahci.md`。新增用例 `ahci_disk`（仅 AHCI 启动，在其上 selftest 34/34 和持久化检查，两者并存时优先 IDE，`-machine q35`），`safemode` 现在也会在仅有 AHCI 的机器上走一遍 Safe Mode。
- **`stable` 的发布门禁：`make test-stable`。** 它用新的 `tools/make_release.sh` 构建发布 zip（ISO、空白磁盘、来自 `tools/release_readme.txt` 的 `README.txt`），并针对 zip 自身的 ISO 和磁盘（`BOOLEOS_TEST_ISO`、`TEST_DISK`）运行每个 `make test` 用例，因此 Safe Mode、上一版本 GRUB 条目、selftest 和网络用例测试的都是将要发布的制品。四个新用例标记为 `STAGE = "stable"`，普通 `make test` 会跳过：`zip_artifact`（zip 内容、空白磁盘、BIOS 和 UEFI 条目、README 命令）、`zip_uefi`（ISO 在 OVMF 下启动）、`stability`（300 次启动，任一次没有磁盘即失败）和 `release_checklist`（版本、CHANGELOG、横幅、`SECURITY.md`、`PROGRESS.md`、系统调用表、`tools/prev`、文档链接、英文文本、SPDX 头、干净的工作树；它也在没有 git 检出的 CI 容器中运行）。
- `tools/verify_release.sh vX.Y.Z`：检查已发布的标签和 Release（`stable` 上的附注标签、非草稿、标题和正文格式、zip 内容）。
- **从 0.25.0 开发版起采用新许可证。** 内核、工具和用户程序：带系统调用例外的 GPL-3.0-or-later（只使用系统调用的程序不受 GPL 约束，类似 Linux 的 syscall note）。`user/lib/`（程序链接的库）：LGPL-3.0-or-later。`sdk/`（新程序模板）：MIT。0.24.2 及之前的版本以 MIT 发布并保持 MIT。新文件：`COPYING` (GPLv3)、`COPYING.LESSER` (LGPLv3)、`LICENSES/MIT.txt`、`LICENSES/LicenseRef-BooleOS-syscall-exception.txt`；`LICENSE` 现在是总览。每个源文件都加上了一行 `SPDX-License-Identifier:`（119 个文件）；`README.md`、`CONTRIBUTING.md`、`docs/quickstart.md`、发布版 `README.txt` 模板和 `CLAUDE.md`（新增 "License" 一节）随之更新，`release_checklist` 会让缺少该行的源文件失败。
- 测试驱动中的 `Vm(ahci=True)` 把磁盘放在 ICH9 AHCI 控制器后面（`ahci="both"`：IDE 外加第二块 AHCI 磁盘）。

### 变更
- **分支从两个变为三个。** `nightly` 接受一切，无论是否测试过。新增的 `current` 只接受通过了 `make test` 且在 `nightly` 上 CI 通过的提交，快进到该确切提交。`main` 更名为 `stable`（默认分支）：只有已发布版本，每个标签和 zip 都出自它，且只接收来自 `current` 的合并。没有删除任何东西，发布标签保持不变。`CLAUDE.md`（分支策略、发布清单、推送规则、Safe Mode 回退说明）、`docs/setup.md` 和 `SECURITY.md` 随之更新。
- CI 在推送到 `nightly` 和 `current` 时运行 `make test`，在 `stable` 上运行 `make test-stable`（`tools/ci_test.sh` 接受 `STAGE=stable`，安装 `grub-efi-amd64-bin`、`ovmf`、`zip`、`unzip`；任务超时为 60 分钟）。`current` 和 `stable` 上的运行用于确认晋升。
- `CLAUDE.md`：新增 "Promotion gates" 一节（`current` 和 `stable` 各自需要什么），发布清单要求运行 `make test-stable` 并发布它构建的 zip，另有一条长期规则：在结束任何版本之前，完整阅读 CLAUDE.md，完成整个清单并逐项对照文件核实。
- **ROADMAP.md：新的第 27 阶段，堆与恒等映射重新设计 + 架构分离（`arch/x86`）。** 原第 27 到 31 阶段现在是 28 到 31 和 34（图形界面、系统调用兼容性、审计修复、打磨、DOOM）；`README.md`、`PROGRESS.md`、`SECURITY.md`、`docs/` 和源码注释中的引用随之更新，较早的 CHANGELOG 条目保持原样。第 29 阶段（系统调用兼容性）增加一项：在冻结之前让系统调用 ABI 与架构无关；简短的 "After 1.0" 一节列出移植计划（x86-64、ARM、LoongArch、RISC-V）、接近 0.x 末期的最小 x86-64 启动测试和冻结的 32 位 LTS。路线图中的第 25 阶段不再说必须使用 `-machine q35`（见 `docs/ahci.md`）。路线图中还有：第 29 阶段增加二进制兼容性测试（每个版本编译好的程序在 CI 中对每次改动运行）；新的第 32 阶段（FAT32，FAT16 继续可用，外加把系统装到磁盘并从中启动的安装程序）和新的第 33 阶段（除 QEMU 外，在无界面的 Bochs 和 VirtualBox 上运行测试套件），两者都在 DOOM 移植之前，后者现在是第 34 阶段。
- `tools/prev/` 保存 v0.24.2 的快照（内核和 ramfs 在干净的工作树中从 `v0.24.2` 标签构建），因此本版本的 GRUB“上一版本”条目是 v0.24.2。
- `kernel/version.h` 为 `0.25.0`，第 25 阶段。

### 修复
- 0.24.1 之后 `boot/linker.ld` 仍有葡萄牙语注释（由在 `v0.24.2` 源码树上运行 `release_checklist` 发现）；已翻译，文件头现在写的是 `i686-elf` 而不是 `x86_64-elf`。

<!-- entry-sha256: b593d52c9ad548fe -->
## [0.24.2] - 2026-12-12 - 补丁：修复 0.24.0 的已知缺陷

0.24.0 在 `docs/TODO.md` 中遗留的缺陷，每个都先复现或追踪，从根因修复，并在测试能触及的地方用 `make test` 用例覆盖。

### 修复
- **ATA `probe()` 在大约每 100 次启动中有 1 次报告“没有磁盘”**（`kernel/drivers/ata.c`）。失败启动的跟踪记录揭示了原因：软复位后 BSY 立即清除，但主盘仍读到状态 `0x00`（正常启动读到 `0x50`），此时发送的 IDENTIFY 被忽略，因此四个槽位都是空的。`probe()` 现在让 SRST 保持一段真实的延时，之后等待 2 ms（一个节拍），并在 IDENTIFY 前轮询状态等待 DRDY（最多 300 ms）；如果没有设备应答，`ata_init()` 会重新扫描，最多 3 轮。实测：此前 120 次启动失败 1 次，修复后 300 次启动 0 次失败（4 台虚拟机并行）。删除了 `TEMP-DEBUG(ata-probe)` 跟踪，`boot_flake` 用例不再标记 XFAIL，`booted_vm()` 和 `safemode` 用例不再重试没有磁盘的启动。详见 `docs/filesystem.md` 的 "Disk detection"。
- **在 ATA 命令中途被终止的进程会让磁盘失效或唤醒错误的进程**（`kernel/drivers/ata.c`、`kernel/process.c`）。`process_exit()` 现在调用 `ata_process_exited()`：把该进程从 IRQ 等待者和门等待者记录中移除，如果它持有该门，则复位通道并释放门。此前门一直被占用，之后的每次磁盘访问都永远阻塞，而被复用的槽位可能被一个不属于它的 IRQ 唤醒。新的 `ata_kill` 用例终止 `selftest` 12 次，每次都在磁盘操作中，并要求每次终止后 `ls` 仍能工作：在旧内核上失败（终止后的 `ls` 永不返回），现在通过。
- **在 "file create" 期间终止 `selftest` 时内核堆丢失 44 字节**（`kernel/syscall.c`、`kernel/exec.c`、`kernel/process.c`）。这 44 字节是 `sys_write_file()` 对用户数据的副本（27 字节加分配器头部），在进程阻塞于磁盘时持有；被终止的进程永远不会释放它。`sys_write_file()` 和 `exec()` 现在用 `process_track_kbuf()` 登记其缓冲区，`process_exit()` 释放仍登记着的内容。`pmm_leak` 现在要求终止后 Heap 和 PMM 不变（在旧内核上以 `Heap -44 B` 失败）。当 `vmm_create_directory()` 失败时 `exec()` 还会泄漏其程序副本；已修复。
- **如果父进程先结束，由 `SYS_EXEC_PIPE` 预留的子进程会永远阻塞**（`kernel/syscall.c`、`kernel/process.c`）。`process_t.reserved_by` 在子进程处于预留状态时记录父进程；父进程退出或被终止时，`reap_reserved_children()` 回收这类子进程。这个窗口只有几条指令长，因此没有测试框架用例能触及；这一项是通过阅读代码修复的，没有测试证明（`docs/scheduler.md`）。
- **当两个 `PT_LOAD` 段共享一页时 `elf_load()` 泄漏一个页框**（`kernel/elf.c`）：它为每个段的每一页分配新页框并覆盖映射到前一个上面。现在已映射的页会被复用。宿主机测试（`tools/test_elf_load.c`）有一个手工构造、两个段在同一页上的映像，并统计存活页框；在旧加载器上失败，现在通过。源码树中没有程序有这样的段。

### 新增
- 测试框架用例 `ata_kill` 和 `elf_load`（共 12 个用例）。`elf_load` 在测试框架自己的构建目录中运行 `make test-elf`。

### 变更
- `kernel/version.h` 为 `0.24.2`；阶段仍为 24。README 横幅和 `SECURITY.md` 随之更新。
- `tools/prev/` 仍保存 v0.24.1 的快照，因此本版本的 GRUB“上一版本”条目是 v0.24.1。
- `docs/TODO.md` 只保留 selftest 卡死问题，它无法复现（自空闲循环修复以来 280 次运行中 0 次，之后的 `make test` 运行中也没有），并写明未修复的原因。
- `PROGRESS.md`：ATA 探测的技术债已清除，并新增两条架构说明（跨阻塞系统调用持有的状态必须由 `process_exit()` 释放；`probe()` 要等待就绪）。

### 变更
- `kernel/version.h` 为 `0.25.0-nightly`。
- `tools/prev/` 现在保存 v0.24.1 的快照（内核 + ramfs 在干净的工作树中从 `v0.24.1` 标签构建），因此下一版本的 GRUB“上一版本”条目是 v0.24.1。

<!-- entry-sha256: 114776b9c71a0545 -->
## [0.24.1] - 2026-12-12 - 补丁：审计 0.24.0，CLAUDE.md 改为英文

内核和用户态行为没有变化。本补丁修复 0.24.0（有两处是更早版本）遗留的过时文档，并刷新上一版本快照。

### 变更
- 开发从 Claude Code 转到 Claude Duet，项目正处于过渡中。`PROGRESS.md` 为下一次会话写明了这一点。
- `tools/prev/` 保存 v0.24.0 的快照（内核 + ramfs 在干净的工作树中从 `v0.24.0` 标签构建），因此本版本的 GRUB“上一版本”条目是 v0.24.0。0.24.0 的包里那里是 v0.23.0。
- `CLAUDE.md` 现在是英文，因为自 v0.10.1 起项目规则要求所有提交内容必须是英文。它是唯一还是葡萄牙语的大文件。章节和规则相同，只改了语言；其他文件引用的章节名称也随之改变（`docs/syscalls.md` 现在指向 "End-of-phase conventions (syscall numbers)"）。该规则本身现在写明文档和本文件也用英文。
- 对仓库其余部分做了葡萄牙语审查：`boot/linker.ld`（两条注释）和 `tools/readme.txt`（每块空白磁盘初始带的 `readme.txt`；它还只列出了第 7 阶段的命令，现在列出当前命令）已翻译。没有其他遗留：`CHANGELOG.md` 中剩下的带重音文本是在过去条目里引用 `CLAUDE.md` 旧的葡萄牙语章节名，`.claude/skills/de-ai-writing/` 只在示例中使用重音字符。
- `kernel/version.h` 为 `0.24.1`；阶段仍为 24。README 横幅随之更新。

### 修复
- `SECURITY.md` 把 `v0.21.0` 列为受支持版本；自 0.21.0 起就没更新过。现在写的是 `v0.24.1`。
- `README.md`：构建一节没有列出 `make test`、`make test-fast` 或 `make run-net`，结构清单中缺少 `.github/workflows/test.yml`、`tools/ci_test.sh` 和 `tools/prev/`。已全部补上。
- `README.md` 和 `docs/setup.md` 称在第 19 阶段之前内核无法从 FAT16 执行 `exec()`。第 19 阶段已结束；文本现在说明实际可用的功能。
- `docs/setup.md` 没有关于 `make test`、`make test-fast` 或 `make run-net` 的章节。
- `docs/testing.md` 称 CI 工作流尚未在 GitHub 上运行过。自 0.24.0 起每次推送到 `nightly` 它都在运行。

<!-- entry-sha256: 197d217e2e68f67f -->
## [0.24.0] - 2026-12-12 - 第 24 阶段：e1000 网络驱动和 ping

### 新增
- **网络：Intel e1000 驱动和最小的 IPv4 协议栈，足以应答 ping 并发起 ping（第 24 阶段）。** 在 QEMU 中由测试框架用例 `net_ping_out`、`net_ping_in` 和 `net_malformed` 验证。固定地址，即 QEMU 用户模式默认值：10.0.2.15/24，网关 10.0.2.2。完整说明见 `docs/network.md`。
  - **驱动（24-A），`kernel/drivers/e1000.c/h`。** 查找 82540EM（`8086:100E`，取自可接受 ID 表），开启 Memory Space 和 Bus Master，把其 128 KB 寄存器窗口以非缓存方式映射进内核，在屏蔽所有中断的情况下复位，读取 MAC（从 `RAL0`/`RAH0`，或通过 `EERD` 从 EEPROM），拉起链路，并在 PMM 页中建立 16 个描述符的 RX 和 TX 环。`e1000_send()` 和 `e1000_poll_rx()` 以轮询方式传送原始帧。每个等待都有超时，初始化失败会释放已占用的资源（包括 PCI 命令寄存器），并让启动在无网络的情况下继续。该驱动占用 11 个 PMM 页（44 KB）。
  - **ARP（24-B），`kernel/net/arp.c/h`。** 8 条目的缓存，生存期 60 s（满时替换最旧条目），`arp_lookup()`（只查缓存）、`arp_request()`（发一次 who-has）和 `arp_input()`，后者检查 28 个 ARP 字节，以单播应答对本机 IP 的请求并学习发送方。
  - **IPv4（24-C），`kernel/net/ip.c/h`。** `ip_input()` 按顺序丢弃：小于 34 字节的帧、版本不是 4、IHL 小于 5（选项被跳过）、总长度小于头部或超出帧、头部校验和错误、任何分片，以及目的地址不是 10.0.2.15 的包。`ip_next_hop()`（10.0.2.0/24 内或网关）和 `ip_send_to()`（TTL 64，不分片，载荷最大 1480 字节）。
  - **ICMP（24-C），`kernel/net/icmp.c/h`。** 发给本机的 echo 请求得到带相同 id、seq 和数据的 echo 应答（检查了 0 到 1472 字节数据）。只有当来源、id `0x424F`、seq 和 32 字节数据全部匹配时，echo 应答才完成挂起的 ping；其他一律丢弃。
  - `kernel/net/net.c`：地址配置、大端辅助函数、`net_checksum()`（RFC 1071）、`net_is_local()` 和 `net_service()`，后者取出接收到的帧，按 ethertype 分发，并推进挂起的 ping。
- `SYS_PING` (37)，libnos 的 `nos_ping(ip, seq, timeout_ticks)`：发送一个 echo 请求，返回以节拍计的 RTT，或 -1（没有网卡）、-2（间隔 500 ms 发 3 次 who-has 后无 ARP 应答）、-3（超时）、-4（另一个 ping 挂起中）、-5（发送失败）。
- shell 命令 `ping <a.b.c.d>`：四个请求，`Reply from A: seq=N time=T ms` 或 `Request timed out: seq=N`，然后 `Packets: S sent, R received`。列在 `help`、docs/shell.md 和 docs/quickstart.md 中。
- `kernel/drivers/pci.c` 中新增 `pci_config_write32()`/`pci_config_write16()`（16 位写入不影响状态寄存器）和 `pci_bar_size()`。
- `tools/Makefile` 中的 `make run-net`：`make run` 外加用户模式后端上的显式 e1000 和写到 `build/net.pcap` 的抓包。`make run` 不变，已带 QEMU 默认的 e1000。
- 无界面 QEMU 测试框架 `make test`（docs/testing.md）。`tools/test/qemu_driver.py`（Python 3，仅标准库）用 `make run` 的参数启动 QEMU，但加上 `-display none`、一个 QMP 套接字、写到文件的串口和 e1000 的 pcap。它用 QMP `send-key` 向 shell 输入，从 0xB8000 读取屏幕，为每个等待设置硬超时，并保留失败用例的日志。`tools/test/netpkt.py` 构造和解析以太网、ARP、IPv4 和 ICMP 帧，并让用例通过 QEMU 的 `dgram` netdev 注入原始帧。十个用例：`boot_ok`、`selftest`、`pmm_leak`、`net_ping_out`、`net_ping_in`、`net_malformed`、`ata_timeout`、`boot_flake`（一个已知的偶发失败，见下文）、`safemode`（GRUB 的 Safe Mode 条目，然后逐键走遍每个 Safe Mode 界面和受限 shell）和 `prev_release`（GRUB 的上一版本条目启动 v0.23.0 进入其 shell）。`make test` 构建到它自己的 `build-test/`，从不碰 `build/`；`make test-fast` 加上 `-icount`（快但不忠实）；`make test CASE=selftest RUNS=N` 在 N 台全新虚拟机中运行 selftest，并保存运行缓慢时的客户机状态。
- CI：`.github/workflows/test.yml` 在推送到 `nightly` 时运行 `make test`（`tools/ci_test.sh`，在 `randomdude/gcc-cross-i686-elf` 镜像中）。不是必需检查。
- `ata_wait_irq()` 安全网（`kernel/drivers/ata.c`）：等待 500 个节拍（5 s）后放弃，在串口记录 `[ATA] IRQ timeout: <read|write|flush> after N ticks`，软复位通道（停留在 BSY 或 DRQ 的驱动器会忽略所有新命令，否则丢失一个 IRQ 就会让磁盘直到重启前都失效）并返回错误。等待的进程以超时时间作为唤醒节拍睡眠，因此即使 IRQ 不来定时器也会唤醒它。由 `ata_timeout` 用例检查，它通过 QEMU monitor 屏蔽 IRQ14。
- `tools/Makefile`：`user` 目标把 `BUILD` 传给 `user/`，因此整个源码树可以用 `make BUILD=...` 构建到别处。`.gitignore` 忽略 `*.img` 和 `*.iso`（`tools/prev/ramfs.img` 仍被跟踪）。
- 文档：`docs/network.md`；`docs/pci.md`、`docs/memory.md`（8 MB 以上的内核映射）、`docs/scheduler.md`（"Idle loop"）、`docs/filesystem.md`（ATA 超时）和 `docs/testing.md`（测试框架）中的新章节。CLAUDE.md 把 `make test` 纳入 Definition of Done。

### 变更
- 网络协议栈在 kmain 空闲循环中运行（`scheduler_run_once()` 之后调用 `net_service()`），定时器从不把它抢占给进程，因此其中没有任何加锁。处于 `SYS_PING` 中的进程只在 `irq_save()`/`irq_restore()` 下把请求投递到一个状态块并读取结果，两次读取之间睡一个节拍。e1000 的 IRQ 保持屏蔽。
- `vmm_create_directory()` 复制当时存在的每个内核 PDE，而不只是 PDE 0/1，因此启动时建立的 8 MB 以上内核映射（e1000 寄存器）能到达每个进程。`process_fork()` 跳过没有 `VMM_USER` 的 PDE，`vmm_map_user_page_flags()` 拒绝 PDE 属于内核的地址。
- 启动后 PMM 空闲为 3756 KB：驱动的 11 页，加上 shell 的第四页，其 `ping` 代码让 `shell.elf` 从 10642 字节变为 12290 字节。执行 ping 不分配任何内存。
- `tools/prev/` 现在保存 v0.23.0 的快照（内核 + ramfs 在干净的工作树中从 `v0.23.0` 标签构建），因此本版本的 GRUB“上一版本”条目是 v0.23.0。
- `kernel/version.h` 为 `0.24.0`，阶段 `24` "e1000 network driver and ping"；README 横幅、阶段表和文档列表随之更新，ROADMAP.md 把第 24 阶段及 24-A 到 24-C 标为完成。

### 修复
- 空闲循环丢失唤醒（`kernel/main.c`、`kernel/scheduler.c`）：它什么都不检查就在开中断状态下 halt，因此在阻塞与 `hlt` 之间被 IRQ 唤醒的进程（ATA 完成几乎每次都是如此）要等到下一个 PIT 节拍，并且循环在运行一个进程后即使还有其他进程处于 READY 也会 halt。现在它在关中断状态下检查 `scheduler_has_ready()`，只有当没有 READY 进程时才以一条 asm 语句执行 `sti; hlt`。无界面 selftest：约 120 s 降到约 7 s。同样的先检查后 `hlt` 窗口在 Safe Mode 的 `read_key()`、`keyboard_getchar()` 和 `timer_sleep()` 中也已关闭（那些最多只会增加一个节拍的延迟）。
- `kernel/drivers/ata.c`：读、写和刷新时，`g_irq_fired` 现在在 `outb(REG_CMD)` 之前复位（读和刷新此前是之后复位），因此命令写入后立即产生的完成 IRQ 不再会被抹掉而让 `ata_wait_irq()` 永久阻塞。`ata_wait_irq()` 使用 `irq_save()`/`irq_restore()` 而不是裸的 `cli`/`sti`。
- `timer_poll_delay_ms()` 只等了要求时间的一半：通道 0 工作在模式 3（方波），计数器每个 10 ms 周期回绕两次，而它只数了一次回绕。现在数两次。崩溃处理程序的红屏和复位等待（`kernel/crashdump.c`）使用它，现在持续时间与文档一致。
- `kernel/memory/vmm.c` 中的 `pt_next` 起始于两个恒等映射页表之上，因此第一个新的内核页表会覆盖 0–4 MB 的映射。在 e1000 映射（第一个 0–8 MB 之外的内核映射）之前没有任何东西触发它。

### 已知问题
- `kernel/drivers/ata.c` 中的 `probe()` 有时在启动时报告“没有磁盘”：约 3% 的无界面启动，宿主机繁忙时更多，v0.23.0 上也有。`boot_flake` 用例标记为预期失败，直到修复（`docs/TODO.md`）。
- 网络一次只做一个 ping（第二个调用方得到 -4），RTT 的分辨率为 PIT 的 10 ms，不发送 ICMP 错误，分片会被丢弃。QEMU 的 e1000 在接收器开启后会把接收到的帧扣住约 1 s，因此启动后立即输入的 ping 可能需要第二次 who-has。详见 `docs/network.md` 的 "Limits"。
- `docs/TODO.md` 中列出的较早问题仍未解决：只在空闲循环修复前见过的 selftest 卡死（之后 280 次运行中没有）、进程在命令中途被终止后残留的 ATA 等待者、父进程先结束时一直阻塞的预留子进程、可能的 `elf_load()` 页框泄漏，以及在 "file create" 期间终止 `selftest` 时丢失的 44 字节内核堆。

<!-- entry-sha256: c5f888aa2eea2dbd -->
## [0.23.0] - 2026-10-02 - 第 23 阶段：释放进程内存

### 新增
- **进程退出时释放其页目录和页表（第 23-B 阶段）。** 此前 `process_exit()` 会释放用户数据页（自第 21 阶段起），但保留页目录和每个进程的页表，每个进程 3 到 4 页，因此每个结束的 `run`、`fork()` 和 `exec()` 都永久从内存池中拿走内存。`kernel/memory/vmm.c` 中新的 `vmm_destroy_directory()` 在一个关中断区段内完成全部拆除：
  1. 如果要释放的目录正是 CR3 中加载的那个，它先加载内核目录。该目录有相同的 PDE 0 和 1（0–8 MB 的恒等映射），因此正在自行退出的进程会继续在其静态内核栈上运行直到 `scheduler_yield()`，只失去其用户映射。
  2. 对从 2 起每个带 `VMM_USER` 的 PDE，它对每个存在的用户页减一次引用，并释放页表。仍与另一个进程以写时复制共享的页会保持分配，直到最后一个持有者放手。
  3. 它释放目录页。
  - PDE 0 和 1 指向两个静态内核页表，所有目录共享它们；从不触碰它们，没有 `VMM_USER` 的 PDE 会被跳过。内核目录本身和 0 会被拒绝。
  - 没有僵尸状态，也没有延迟回收器，因为内核栈是按槽位的静态数组，没有其他东西需要在退出后继续存在。`process_exit()` 在同一区段内复制并清零 `cr3`、释放目录并把槽位标为未使用，因此同一进程的第二次退出会发现槽位未使用，什么也不做。
  - 在阻塞于 `waitpid`、管道或 ATA 命令时被终止的进程不会再被调度，因此没有任何东西会遍历其已释放的目录。
- selftest 测试 33 和 34（共 34 项，原为 32）：30 轮 `fork()`+退出（每个子进程强制做一次写时复制）和 20 轮对 `cat` 的 `exec()`+退出，必须让 PMM 空闲页数与之前完全一致。
- 对未分配页（已空闲或超出范围）调用 `pmm_free_page()` 会在串口打印 `pmm: ERROR free of a page that is not allocated (double free?): 0x...`。此前它一声不吭地返回。这种情况下其他行为不变。
- 文档：`docs/memory.md` 中的 "Freeing a process's address space" 和 "Double frees"，`docs/scheduler.md` 中的 "Exit and the CR3 in use"，`docs/testing.md` 中的测试 33 和 34。

### 变更
- `fork()` 和 `exec()` 的失败路径（ELF 加载、用户栈、没有空槽位）现在释放半成品目录、其页表和已映射的页。此前它们会泄漏。
- 对调用方自己的 pid 执行 `sys_kill()` 现在像 `sys_exit()` 一样让出 CPU。此前它会返回用户态，之所以能工作只是因为目录泄漏了。
- ROADMAP.md：第 23 阶段及子阶段 23-A 到 23-C 标为完成。此前关于第 23 阶段会修复堆/恒等映射设计的说明是错的：固定的 256 KB 内核堆、由此产生的 FAT16 程序 192 KB 上限，以及内核只能通过 0–8 MB 恒等映射访问物理页框的方式都没有改动。这项工作还没有排进任何阶段，必须在 DOOM 移植（第 31 阶段）之前完成。ROADMAP.md、`PROGRESS.md` 和 `docs/memory.md` 现在写明了这一点。
- `docs/kernel.md`、`docs/testing.md`、`docs/security.md` 和 `docs/pipes.md` 不再把目录泄漏描述为仍然存在，`docs/kernel.md` 把系统调用弃用指向第 28 阶段（而不是 23）。
- `tools/prev/` 现在保存 v0.22.1 的快照（内核 + ramfs 在干净的工作树中从 `v0.22.1` 标签构建），因此本版本的 GRUB“上一版本”条目是 v0.22.1。
- `kernel/version.h` 为 `0.23.0`，阶段 `23` "process memory release"；README 横幅和阶段表随之更新。

### 已知问题
- `docs/TODO.md` 记录了四个较早的问题，尚未修复。第一个是在验证本版本时发现的：在 "file create" 测试中用 Ctrl+C 终止 `selftest` 后，内核堆缩小了 44 字节（229344 B 到 229300 B）并保持如此；原因未知。另外三个是在做这项工作时发现的：在 ATA 命令中途被终止的进程在 `kernel/drivers/ata.c` 中留下一个过时的等待者指针（如果槽位被复用，可能唤醒错误的进程；若该进程持有 ATA 门，门永远不会释放）；由 `fork()` 或 `SYS_EXEC_PIPE` 预留的子进程，如果父进程在让它就绪之前被终止，会永远阻塞；如果一个程序的两个段共享一页，`elf_load()` 会泄漏一个页框，不过源码树中没有这样的程序。

<!-- entry-sha256: 8e835caeb0778a2c -->
## [0.22.1] - 2026-10-02 - 补丁：修复控制台输出竞争

### 修复
- **控制台输出竞争，在验证第 22 阶段时发现。** 当后台 `run` 程序持续打印时在 shell 中输入会破坏屏幕：字符丢失或重复、命令名被打乱，最糟的情况看起来像某条命令自己又运行了一遍。
  - 原因：`kernel/drivers/vga.c` 中的 `vga_putchar()`、`vga_clear()` 和 `vga_set_cursor()` 在读写 `term_col`、`term_row` 和 VGA 缓冲区时没有任何措施阻止抢占。任何进程都能通过 `SYS_WRITE`（包括 shell 的按键回显）、`SYS_CLEAR` 和 `SYS_GOTOXY` 到达它们。写入中途到来的定时器节拍会让这个共享状态对下一个运行的进程处于半更新状态。在 `vga_scroll()` 约 2000 个单元的复制循环中到来的节拍可能撕裂整次滚动，导致某行重复或丢失；这就是“命令自己又运行了一遍”的现象。
  - shell 的行缓冲区和键盘环形缓冲区经检查与此无关：前者是每个进程私有的，后者只有一个生产者和一个消费者。
  - 修复：这三个函数的整个函数体现在都运行在 `irq_save()` 和 `irq_restore()` 之间，与 `fat16.c` 使用的模式相同。这里这样做是安全的，因为 `vga.c` 中没有任何东西像磁盘 I/O 那样等待 IRQ。
  - 未改变：两个同时打印的进程仍会逐行交错输出，你输入内容的回显会与另一个进程的输出混在一起。共享终端就是这样。跨阻塞磁盘写入持有的 FAT16 缓冲区（计划在第 29 阶段加锁）是另一个问题，没有改动。

### 新增
- selftest 测试 32（共 32 项测试，原为 31）：四个子进程和父进程同时各写约 4000 字节，强制触发上述竞争。没有系统调用能读回屏幕，因此该测试检查它能检查的：每个子进程都被回收，之后一个无关的系统调用仍正常工作。
- `docs/testing.md` 中的一项手动测试：在 `run selftest` 仍在打印时输入命令，目测确认没有行重复或丢失，没有命令运行两次。

### 变更
- `kernel/version.h` 升到 `0.22.1`（PATCH：没有新阶段，`BOOLEOS_PHASE` 保持 `22`）；README 横幅随之更新。
- `docs/hal.md` 和 `PROGRESS.md` 描述了 `vga.c` 中的关中断区段；关于程序打印时输入的已知问题已从 `docs/TODO.md` 删除。

<!-- entry-sha256: 49211af4fe9065fc -->
## [0.22.0] - 2026-09-28 - 第 22 阶段：unlink()/rmdir()

### 新增
- **`unlink()`/`rmdir()`（第 22 阶段）。** `fat16_unlink()`/`fat16_rmdir()` 把目录项标记为 `0xE5` 并在每份 FAT 副本中释放簇链，先写目录项再写 FAT（两者之间崩溃只会丢失空间，绝不会留下指向已释放簇的有效条目）。`rmdir` 拒绝非空目录（不递归），两者都拒绝任何存活进程打开着的文件或作为任何进程当前目录的目录，这通过 `fat16_busy_fn` 回调检查，因此 `fat16.c` 不需要了解进程。`SYS_UNLINK` (35) 和 `SYS_RMDIR` (36)；libnos 封装 `nos_unlink()`/`nos_rmdir()`。释放和分配 FAT 簇现在在关中断状态下进行（磁盘 I/O 不行：`ata_wait_irq()` 要在开中断下阻塞等待 IRQ）。
- selftest 测试 25–31（共 31 项，原为 24）：对文件执行 `unlink()` 且第二次 `unlink()` 失败；`unlink()` 拒绝打开中的文件，关闭后成功；对空目录执行 `rmdir()` 且第二次 `rmdir()` 失败；`rmdir()` 拒绝非空目录，清空后成功；`unlink()`/`rmdir()` 拒绝类型错误的对象以及根目录/`.`/`..`；`rmdir()` 拒绝作为存活进程当前目录（包括自己）的目录；以及一个计数清理步骤，删除测试套件创建的所有文件和目录。关于磁盘上残留文件的旧 `[INFO]` 提示已去掉。
- 本阶段的文档：`docs/filesystem.md` 中的 "Deleting files and directories" 一节（删除步骤、为何先写目录项再写 FAT、占用检查，以及作为第 29 阶段技术债遗留的目录扇区竞争，附一个复现案例：同时运行两个 `run selftest` 可能导致清理失败，不过共享的测试名称和对当前目录的拒绝本身就可能导致这一点，因此它本身并不能证明存在竞争）；`docs/syscalls.md` 的第 35/36 行；`docs/sdk.md` 列出了新封装。
- `SECURITY.md`（仓库根目录，即 GitHub Security 标签页显示的文件）：受支持版本（仅最新标签，当时为 `v0.21.0`）、如何报告漏洞（发邮件到 `theshannondev@gmail.com`，尽力处理，无 SLA，无赏金，会确认收到报告），以及 "Phase 21: Copy-on-write fork() hardening" 一节（按页引用计数、`user_kptr_write()` 在内核写入前打破写时复制、`CR0.WP`、已知限制）。第 14 和第 19 阶段的内容保留在 `docs/security.md` 中并加链接，而不是复制。

### 变更
- `sys_kill()` 现在在 `process_exit()` 之前关闭被终止进程的 fd 和管道端（此前只有 `sys_exit()` 这样做），因此 `unlink()` 不再仅仅因为打开某文件的进程是被终止而非退出就永远拒绝该文件。
- 验证本阶段时发现两个已知问题，记录但未修复：两个并发的 `run selftest` 可能让清理测试失败（30/31，原因未定位，见 `docs/filesystem.md`）；当 `run` 启动的程序仍在打印时在 shell 中输入会打乱输入（字符丢失/重复、命令自己重新运行；`run` 不等待程序结束，因此 shell 读行与程序输出同时进行），记录在 `docs/TODO.md`。
- `CLAUDE.md` 的 "Regra de push"：新增一行范围说明，明确该节（包括纯文档例外）只决定什么可以推送到 `main`；在一项完成的工作或一次会话结束时，`nightly` 总是接受推送，纯文档也包括在内。原先唯一一条在括号里提到 `nightly` 的条目现在正确地写为 `main`。
- `docs/security.md`：简短的第 21 阶段说明扩展为完整章节 "Copy-on-write fork() and memory safety (Phase 21)"，"Relevant files" 块列出第 21 阶段的文件。
- `docs/syscalls.md` 第 25 行不再把 `fork()` 描述为“非写时复制”（自第 21 阶段起已过时）。
- `tools/prev/` 现在保存 v0.21.0 的快照（内核 + ramfs 在干净的工作树中从 `v0.21.0` 标签构建），因此本版本的 GRUB“上一版本”条目是 v0.21.0。

<!-- entry-sha256: 13f10396c6ac04ac -->
## [0.21.0] - 2026-09-27 - 第 21 阶段：写时复制 fork()

### 新增
- **写时复制 `fork()`（第 21 阶段）。** `process_fork()` 不再复制父进程的页。每个用户页以相同物理页框映射进子进程，可写页在两个进程中都变为只读并带上新的 `VMM_COW` PTE 位（第 9 位，CPU 留给操作系统使用的位之一），页框引用计数加一。父进程的 TLB 条目在其 PTE 改变后立即用 `invlpg` 刷新。整个过程在关中断状态下进行。原本就只读且没有 `VMM_COW` 的页在两边都保持只读，对它的写入仍是真正的故障。
- PMM 中的按页引用计数（`pmm_refcount[]`，每页一个 `uint16_t`，在 `.bss` 中占 4 KB；`PROCESS_MAX` 为 16，若它达到该类型的上限，编译期检查会让构建失败）。每次分配从 1 开始；`pmm_page_ref()` 加一，`pmm_free_page()` 现在减一，只有减到 0 才把页归还内存池。没有计数的已映射页（用 `pmm_mark_used()` 保留的）算作有一个所有者，因此共享它绝不会让它看起来空闲。分配、引用和释放都在关中断状态下进行。
- `vmm_cow_break()`：让写时复制页变为私有可写。最后一个所有者直接原地拿回可写的页，无需复制；其他所有者得到一份新副本并放弃对共享页的引用。缺页处理程序在对存在页的写入时调用它（`exception_handler()`，错误码第 0 和第 1 位），返回后 CPU 重试写入；若没有内存做副本，该故障像以前一样走致命路径。
- 内核对用户内存的写入（`copy_to_user()`、`SYS_GETARG`）现在经过新的 `user_kptr_write()`，它先打破写时复制。内核通过物理地址写入，因此仅靠只读 PTE 无法阻止它写进另一个进程仍在映射的页框。
- `SYS_PAGEREF` (34) / `nos_pageref(addr)`：用户地址背后页的引用计数（1 = 私有，N = 由 N 个进程共享），用于测试。
- `kernel/irq.h`：`irq_save()`/`irq_restore()`，从 `process.c` 移出，与 `pmm.c`/`vmm.c` 共用。
- selftest 测试 22–24（共 24 项测试）：父子进程的写入在两种顺序下都保持私有，`fork()` 后引用计数为 2，首次写入后为 1；三代进程共享一页，最年轻和中间的进程未写入就退出时引用计数从 3 → 2 → 1，页内容保持完好；四个子进程在定时器抢占下各花约 300 ms 改写四个共享页，父进程最终保留自己的内容，每页引用计数为 1。
- 本阶段的文档：`docs/memory.md` 中的 "Copy-on-write fork()" 一节（`VMM_COW` 位、引用计数、`fork()` 和缺页处理程序的行为、`CR0.WP`、`process_exit()` 释放什么以及还泄漏什么），`docs/syscalls.md` 中的 `SYS_PAGEREF`，以及对 `docs/scheduler.md`、`docs/security.md` 和 `docs/testing.md`（测试 22 到 24，共 24 项）的更新。
- `.claude/skills/de-ai-writing/`：项目技能，用于改写文本，去掉维基百科 "Signs of AI writing" 指南中归纳的 AI 写作痕迹（`SKILL.md` 描述工作流程，`references/signs.md` 是完整目录及每种痕迹的改法）。`CLAUDE.md` 新增一节，要求公开文本（README、CHANGELOG、CONTRIBUTING、代码注释、社交帖子、issue 模板）都经过它处理；事实、数字和论断保持不变。未添加可选的 `scripts/check_ai_signs.py` 扫描器；对照 `references/signs.md` 人工检查是替代办法。尚未对现有文档运行。
- `.github/ISSUE_TEMPLATE/` 中的 GitHub issue 模板（缺陷报告、功能请求、启动/兼容性报告）。
- `CONTRIBUTING.md`：带拉取请求政策的贡献指南。PR 必须由 AI 生成，提交必须用注明 AI 工具的 `Co-Authored-By` 尾注证明（Claude Code 会自动添加）；没有该尾注的 PR 会被关闭，即使带尾注但读起来像手写的代码也会被退回重做。它还列出开 PR 前应阅读的内容（`CLAUDE.md`、`ROADMAP.md`）、本地构建并启动的要求，以及欢迎哪类贡献。

### 变更
- `process_exit()` 现在放弃退出进程对其每个用户页的引用，因此当没有进程再映射某页时它会被释放（ROADMAP 23-A/23-C 中的数据页部分，提前到第 21 阶段）。页目录和页表仍会泄漏（23-B）。释放、清除 `cr3` 和把槽位标为未使用在同一个关中断区段内完成，被 `fork()`/spawn 认领的槽位从 `cr3 = 0` 开始，因此终止半成品进程永远不会遍历前一个占用者的目录。
- CR0.WP 与分页一起设置，因此 ring 0 通过只读用户 PTE 写入会触发故障（如果是写时复制则予以解决），而不是写进共享页框。
- `vmm_map_user_page()` 现在是 `vmm_map_user_page_flags()` 的封装；新增 `vmm_get_user_pte()`。
- ROADMAP.md：第 26 阶段增加子阶段 26-E（USB HID 键盘驱动），原为 26-E 的规范输入事件变为 26-F 并命名为 **Deflection**；第 27 阶段拆分为 27-A **Cathode**（图形 API / 帧缓冲驱动）和 27-B **Raster**（启动器/网格，即该阶段交付的、建立在 Cathode 之上的图形界面）。
- `tools/prev/` 现在保存 v0.20.1 的快照（内核 + ramfs 从 `v0.20.1` 标签构建），因此下一版本的 GRUB“上一版本”条目是一个真正的发布版本。
- ROADMAP.md：第 21 阶段标为已结束；23-A 和 23-C 的数据页部分标为在第 21 阶段的工作中完成。
- `kernel/version.h` 升到 `0.21.0`，阶段 `21` "Copy-on-write fork()"。

### 修复
- `selftest.elf` 变大后（新增了页对齐的测试缓冲区），`make test-elf` 在它最后加载的任意程序上失败：`tools/test_elf_load.c` 从不取消映射早先加载的页和映像缓冲区，数千次模糊测试加载耗尽了宿主机 32 位的 `mmap` 空间。现在每次加载在下一次之前释放。内核的 ELF 加载器与此无关。
- `CONTRIBUTING.md`：删除了对 BooleOS 内核中不存在的组件（`cathode_host`，SDL2）的引用。
- `README.md`、`docs/quickstart.md` 和 `docs/setup.md` 中的仓库链接（发布页面、源码链接、`git clone` URL）现在指向 `github.com/BooleSystems/BooleOS`；此前仍是迁移前的路径。

<!-- entry-sha256: bb97f4bb4eff5345 -->
## [0.20.1] - 2026-09-25 - 补丁：`debug` 启动参数生效；BooleOS 改名和仓库迁移

### 新增
- ROADMAP.md：新增子阶段 26-E（统一 PS/2 和 USB HID 输入的规范 `input_event_t`），作为第 26 阶段的收尾。
- 为本更新日志中的每个版本打发布标签：`v0.2.0` 到 `v0.16.0` 是事后补建的（附注标签，打在结束各版本的提交上，带原提交日期），加上已有的 `v0.0.1`、`v0.1.0` 和 `v0.17.0`–`v0.20.0`。现在 `v0.0.1`–`v0.20.0` 全部 26 个标签都存在。
- `v0.0.1`–`v0.20.0` 的事后发布包，每个都从其标签的干净检出构建：可启动 ISO（按构建产出的名称 `nullos.iso`）、有磁盘的版本（0.10.0 及以后）的空白 FAT16 `disk.img`、描述该 ISO 具体做什么以及如何在 QEMU 中运行的每版本 `README.txt`、该版本未改动的原始文档，以及葡萄牙语版本（0.0.1–0.10.0）文档的英文翻译。

### 变更
- **项目从 NullOS 改名为 BooleOS。** 旧名称太泛，在 GitHub 上已经饱和（有好几个无关项目叫 "NullOS"）。新名称致敬 George Boole 和布尔代数，即所有数字电路的数学基础。
  - 正文和界面文本（启动横幅、ASCII 徽标、`fetch`、GRUB 条目、README、ROADMAP、`docs/*.md`、`CLAUDE.md`）现在写 "BooleOS"。
  - 宏/前缀 `NULLOS_*` -> `BOOLEOS_*`（`kernel/version.h`、构建环境变量、`tools/grub.cfg.in` 中的 `@BOOLEOS_VERSION@`）。
  - 构建产物：`nullos.elf` -> `booleos.elf`，`nullos.iso` -> `booleos.iso`，`/boot/prev-booleos.elf`，发布 zip `booleos-X.Y.Z.zip`，FAT 卷标 `BOOLEOS`；`user/lib/nullos.{c,h}` -> `user/lib/booleos.{c,h}`；`tools/prev/nullos.elf` 仅改名（v0.20.0 快照内容未动）。
  - 有意保持不变：`nos_*`/`libnos`/`nosstdio` API 前缀、文档中的仓库链接（仍需指向新仓库位置）、C 的 `NULL` 和 "null-terminated" 术语，以及本更新日志的历史条目。
- 仓库迁移到 BooleSystems 组织（`github.com/BooleSystems/BooleOS`）；项目历史和标签一并迁移。
- 版权和许可证归属更新为当前维护者。
- 为迁移重写了 Git 历史：作者、提交者和打标签者身份、`LICENSE` 中的版权持有人以及历史文档中的仓库链接已统一。所有提交哈希都变了，因此旧笔记或 issue 中引用的哈希不再能解析；提交信息、日期和标签名称在实质上未变。
- `.gitignore` 增加 `*.log`（用 `make run ... | tee boot_serial.log` 手工抓取的串口日志不应被跟踪，见“移除”）。
- `kernel/version.h` 升到 `0.20.1`（PATCH：没有新阶段，只有下面的 `debug` 启动参数修复）；README 横幅随之更新。

### 修复
- **"serial debug mode" GRUB 条目的 `debug` 启动参数毫无作用。** GRUB 传了它，内核也能读命令行，但没有任何代码查找它，因此该条目与默认条目启动效果完全一样。现在当命令行上有单词 `debug` 时，`hal_boot_init()` 设置全局标志 `g_debug_boot`。该标志置位时，`kmain` 只向串口写额外的 `[DEBUG]` 详细信息（屏幕上没有变化）：命令行和逐区域的引导加载程序内存映射、决定 Safe Mode 的启动配置值（`fail_count`、阈值、`safemode` 标志、挂起的崩溃），以及每个启动步骤一行（ATA、启动配置、PMM、分页、堆、调度器、FAT16、PCI、ramfs/shell）并附 PIT 节拍数。没有新子系统，没有内存分配。不带该参数时启动输出不变。文档：`docs/setup.md`（"Debug via serial"）、`docs/quickstart.md`、`docs/safemode.md`。

### 移除
- `kernel/main.c.save`：误提交的编辑器备份文件。
- `tools/boot_serial.log`：测试 v0.20.0 崩溃处理程序时手工抓取的 491 行串口记录，在该版本打磨时误提交；现在 `.gitignore` 排除了 `*.log`，它不再被跟踪。
- 一个多余的 `Untagged` 标签（来自一个草稿发布），它不对应任何版本。

<!-- entry-sha256: 5ecea46838deda15 -->
## [0.20.0] - 2026-09-20 - 第 20 阶段：崩溃处理程序引向 Safe Mode

### 新增

- **崩溃后重启进入 Safe Mode。** 未处理的 CPU 异常过去以红屏和 `hlt` 循环结束；现在 `exception_handler()` 把崩溃记录保存到启动配置扇区（LBA 1，与 `boot_fail_count` 所在扇区相同），显示红屏约 3 s，然后复位机器（8042 脉冲；若按原始 PIT 计约 0.5 s 内无响应，则触发三重故障）。下一次启动直接进入 Safe Mode，带崩溃横幅（`system crashed: #PF Page Fault at EIP 0x...`）和新菜单项 "6. View last crash details"（异常、EIP、错误码、缺页时的 CR2 和解码后的标志、运行时间）。该记录（键 `crash_pending`、`crash_type`、`crash_eip`、`crash_err`、`crash_cr2`、`crash_ticks`）由 "Reboot normally" 确认，并在下一次完整的正常启动后删除，因此进出 Safe Mode 永远不会丢失它。无法保存的崩溃（尚无磁盘、没有配置扇区）像以前一样停在可读的画面上，而不是重启。处理过程中的第二个异常会跳过转储，直接复位。新的 `kernel/crashdump.c/h` 包含记录格式和保存/加载/清除逻辑。
- 保存路径不依赖任何可能已损坏的东西：仅轮询的 ATA I/O（`ata_crash_read_sector`/`ata_crash_write_sector`，HAL 中的 `block_*_polled()`：无锁、无 IRQ、无调度器、有限等待、对停在命令中途的通道做软复位）、一个静态缓冲区、不用堆。新增 `bootcfg_buf_*` 函数（在显式缓冲区上操作的文本存储、十六进制数、`bootcfg_remove()`）、`timer_poll_delay_ms()`（新的 `kernel/timer.c/h`）、`power_reboot_request()`（从 `power_reboot()` 拆出）、`exception_name()`。
- 内核中保留了一个仅写串口的临时跟踪，记录 ATA `probe()` 的每一步（`[ATADBG]`，在 `kernel/drivers/ata.c` 中标记为 `TEMP-DEBUG(ata-probe)`），用于捕捉启动时罕见的偶发“没有磁盘”（见 `PROGRESS.md`）；它只写串口。
- **`crash <de|pf|gpf>` shell 命令**，一个故意触发故障（#DE、读取 `0xDEADBEEF`、#GP）的调试工具，让整个流程可以用 `make run-reboot-test` 反复测试。文档见 `docs/safemode.md`。
- `tools/boot_serial.log`：手工抓取的 `crash` 命令串口记录，覆盖全部三种故障类型，在本阶段测试中加入源码树，后来发现是误提交（在 0.20.1 中移除）。

### 变更

- **路线图重新编号：** 崩溃处理程序阶段占用编号 20，因此之后所有计划阶段后移一位（写时复制 `fork()` 现在是 21，`unlink()` 22，内存释放 23，`e1000` 24，AHCI 25，xHCI 26，帧缓冲/图形界面 27，系统调用弃用 28，第二轮审计 29，打磨 30，DOOM 移植 31）。`ROADMAP.md`、`PROGRESS.md`、文档和代码注释中的引用已更新；较早的 CHANGELOG 条目保留当时的编号。
- `power_reboot()` 被拆分：`power_reboot_request()` 只脉冲复位线。
- 文档：`docs/safemode.md`（崩溃处理程序、记录格式、流程、如何测试）、`docs/kernel.md`、`docs/hal.md`（轮询块 I/O）、`docs/shell.md`（`crash`）、`docs/testing.md`（手动崩溃测试）、`docs/setup.md`（用于崩溃测试的 `make run-reboot-test`）和 README。

<!-- entry-sha256: 0420fa271fe0f626 -->
## [0.19.0] - 2026-09-20 - 第 19 阶段：SDK / 应用开发体验

### 新增

- **`exec()` 可以运行 FAT16 上的程序**，而不只是 ISO 内置 ramfs 中的程序。用 `vfs_open()`（每次打开文件使用的查找）查找程序：先查 ramfs（因此磁盘文件永远无法遮蔽系统程序），再相对调用方当前目录解析 FAT16，因此 `run dir/prog.elf` 可用。FAT16 程序按目录项记录的大小（最多 192 KB）整个从磁盘读入临时堆缓冲区，加载后释放；ramfs 路径保持零拷贝。磁盘格式没有变化。
- **用于在内核源码树之外编写程序的 SDK：** `sdk/hello.c`（模板）和 `sdk/Makefile`，后者把每个 `*.c` 构建为 `build/<name>.elf`，复用系统自身的编译器标志、链接脚本（`user/link.ld`）和库源码；`make inject PROG=<name>` 把结果复制进 `build/disk.img` 而无需重新构建 ISO。面向程序编写者的新指南 `docs/sdk.md`（规则、构建、运行、库、`printf`）。
- **libnos 中的 `printf` 系列**（`user/lib/nosstdio.c`，新增 253 行）：`printf`、`vprintf`、`sprintf`、`snprintf`、`vsnprintf`，使用标准 libc 名称：`%d %i %u %x %X %c %s %p %%`，标志 `- 0 + space`，宽度和精度（也支持 `*`），`h`/`hh`/`l`。不支持浮点、64 位和 `#`。单独的目标文件，只链接进使用它的程序。
- **`make test-elf`**（`tools/test_elf_load.c`，新增 151 行）：在宿主机上对真正的 `kernel/elf.c` 进行测试，覆盖每个构建出的用户程序，外加截断、头部模糊测试和精心构造的恶意头部。
- selftest：三项新测试（执行一个只存在于 FAT16 的程序；拒绝格式错误、截断和缺失的程序；printf 系列），`user/selftest.c` 新增 154 行，共 21 项测试。
- `docs/quickstart.md`（新增 124 行）和 `docs/sdk.md`（新增 103 行）。

### 变更

- `elf_load()`（`kernel/elf.c`/`elf.h`）接受文件大小，不再信任映像：程序头表和每个段的文件数据都据此检查，段必须位于 `[0x00800000, 0x02000000)`，所有检查使用 64 位运算，因此 32 位字段无法回绕。在映射任何内容之前验证全部头部。这也完成了第 28 阶段计划中的 "`elf_load` never receives the file size / `page_end` overflow" 一项。`exec()`/`exec.h` 把大小一路传递下去。
- 内核堆在初始化时扩展到 256 KB，`heap_expand()` 精确取 `heap_end` 处的物理页（`pmm_alloc_page_at()`，`kernel/memory/pmm.c/h` 中新增），而不是最低的空闲页：堆的虚拟地址就是恒等映射的物理地址（见“修复”）。一旦有了进程，堆就无法再增长，这一限制记录在 `PROGRESS.md` 中，留给第 22 阶段。
- `tools/Makefile`：用户 ELF 把 `user` 目标作为仅顺序依赖，因此任何需要它们的目标都会先构建 `user/`。
- `tools/prev/` 保存 v0.18.0 的构建（本版本的 GRUB“上一版本”条目）。
- 文档按本阶段更新：`docs/testing.md`（21 项 selftest 和 `make test-elf`）、`docs/filesystem.md`（`exec()` 作为 `vfs_open()` 的使用者以及共享缓冲区隐患）、`docs/syscalls.md`（`SYS_EXEC` / `SYS_EXEC_PIPE` 名称解析）、`docs/security.md`（ELF 加载器不信任文件）、`docs/shell.md`（`run` 运行 FAT16 程序）、`docs/setup.md`（`make test-elf`、仅顺序规则）和 README（文件清单、文档清单、`make test-elf`）。
- `CLAUDE.md`：顶部新增 "Definition of Done" 检查清单（照字面执行，不是散文），写明每个子任务提交必须做什么（`docs/TODO.md` 记录、`[Unreleased]` CHANGELOG 条目），以及阶段收尾提交必须做什么（作为阻塞项的合并 CHANGELOG 条目、README、ROADMAP、`version.h`、TODO 落实为正式文档、PROGRESS、系统调用表、selftest），最后要求“对照文件的实际状态逐项阅读本清单”；另有发布约定：每个合并进 `main` 的版本打一个附注 `vX.Y.Z` 标签，在打标签的源码树上运行 `make snapshot` 并把 `tools/prev/` 提交回 `nightly`，发布一个带开箱即用 zip（可启动 ISO、空白磁盘映像、含 QEMU 命令的 README）的 GitHub Release；只有标签的版本不算已发布。
- `ROADMAP.md`：记录一个提议阶段 "Crash handler leads into Safe Mode"（未编号，在获得位置前不在优先级顺序内）：内核崩溃把转储保存到启动配置扇区，自行复位，进入 Safe Mode 并显示原因和 "view last crash" 项。
- 文档按读者拆分：新的 `docs/quickstart.md` 只讲“下载发布 zip、安装 QEMU、运行一条命令”（无需工具链、Docker 或编译），`docs/setup.md` 现在只面向开发者。`setup.md` 对照 `tools/Makefile` 和脚本重新核对：现在写明 Makefile 运行 `grub2-mkrescue`（Fedora 的名称），Docker 脚本既不安装 `dosfstools` 也不安装 `python3`（两者均未验证），记录了 `make disk`、`make snapshot`、确切的 `make run` 参数（包括 `-display sdl`）、四个条目的 GRUB 菜单、`debug` 启动参数已解析但尚未起作用，并新增 "Branches and versions" 一节（`main` = 带附注标签的最新发布，`nightly` = 日常工作，`-nightly` 后缀，`tools/prev/`）。`README.md` 和 `docs/kernel.md` 现在针对每种情况链接正确的文档。后续：quickstart 说明文字中的版本号现在用占位符 `vX.Y.Z`（当前）和 `vA.B.C`（上一版本）代替硬编码的值；QEMU 安装一节均衡覆盖 Linux、macOS（Homebrew、MacPorts）和 Windows；新增一节说明在其他虚拟机中运行 ISO 和磁盘映像（通用要求，外加 VirtualBox 和 VMware Workstation/Player 的分步说明，包括一次性的 raw 到 VDI/VMDK 转换；仅为一般指导，项目未验证）；`setup.md` 现在说明如何切换到 `nightly` 分支构建开发版。

### 修复

- 当进程存在后堆需要增长时发生内核缺页（`vmm_get_user_phys_from_dir` 内的 `#PF`）。`heap_expand()` 把 `heap_end`（恒等映射的 4–8 MB 范围内的地址）映射到最低的空闲物理页，从而改变了内核对该地址处物理页的视图；如果那里是某个进程的页目录或页表，内核读到的就是另一页的内容。自堆和进程共享该范围起就潜伏着；启动后第一个大到需要扩展堆的 `kmalloc`（从 FAT16 执行 `exec()`）暴露了它。
- 在 `make clean` 之后立即运行 `make run`（或任何需要用户程序的目标）会以 "No rule to make target ../build/user/init.elf" 失败；现在会先构建 `user/`。

<!-- entry-sha256: 00a50fed56a209d9 -->
## [0.18.0] - 第 18 阶段：安全/可移植性基础（HAL、msg(ID)、Safe Mode）

### 新增
- **硬件抽象层**（`kernel/hal.h`、`kernel/hal.c`、`docs/hal.md`）：现有驱动之上的架构中立接口，实现为薄的转发封装（驱动没有重写）。
  - 控制台：`console_putc`、`console_puts`、`console_put_hex`、`console_put_dec`、`console_set_color`、`console_clear`、`console_set_cursor`、`console_color_t`（`CONSOLE_*`）。
  - 输入：`input_poll_key`、`input_poll_raw`、`input_flush`。
  - 块设备：`block_read_sector`、`block_write_sector`。
  - 电源：`power_reboot`、`power_shutdown`（可通过 `hal.h` 访问）。
  - 启动信息：`hal_boot_init`、`boot_get_memory_map`、`boot_get_module`、`boot_get_info_region`、`boot_get_cmdline`、`boot_has_flag`，由 `kernel/multiboot2.h` 中新的 Multiboot2 解析器（内存映射、命令行）支撑。内核过去完全忽略命令行（"serial debug mode" GRUB 条目的单词 `debug` 从未被读取）。
- **`msg(ID)`**，所有用户可见文本的中央表（一列英文；不是翻译系统）：内核用 `kernel/messages.h/.c`（新增 279/288 行，启动日志、错误、转储、异常名称、`ps` 状态），shell、编辑器和 `cat` 用 `user/lib/messages.h/.c`（新增 85/98 行，`umsg_id_t`、`UMSG_*`，只链接进这些程序）。`msg()` 从不返回 NULL（错误 ID 返回 `"(?)"`），并可在异常处理程序中使用。输出不变。`selftest`/`forktest` 和 `init`/`spintest` 未迁移。
- **Safe Mode**（`docs/safemode.md`），同一内核二进制内的恢复环境，在 PMM、VMM、堆、调度器、`exec` 和系统调用存在之前运行于 ring 0：
  - 一个位于单个原始扇区的启动配置存储（LBA 1，在 FAT16 保留区内，只通过 HAL 块 I/O 读写，魔数行 `# nullos-config v1`，扇区无效时为空默认值，由引导扇区的 `reserved_sectors` 保护）：`kernel/bootcfg.h/.c`（新增 64/175 行）；
  - 启动失败计数器（`boot_fail_count`）：磁盘就绪后立即递增，首次读取键盘时清零；连续 `BOOTCFG_FAIL_THRESHOLD`（3）次启动失败，或启动命令行带 `safemode` 时，内核进入 Safe Mode 而不是启动；
  - 文本界面（`kernel/safemode.c`，新增 392 行，静态缓冲区，不用堆）：正常重启（清零计数器）、重启子菜单、来自原始引导扇区的磁盘信息和扇区十六进制转储；只能通过重启离开 Safe Mode；
  - 受限的只读 shell（菜单项 5，`kernel/safeshell.c`，新增 180 行），按需初始化 PMM、VMM、堆和 FAT16，每个会话一次，提供 `help`、`ls`、`cat`、`pwd`、`cd`、`back`，直接调用 FAT16：没有进程，没有 `exec`；
  - GRUB 条目 "NullOS (Safe Mode)"（`safemode` 标志）和 "NullOS v<version> (previous release)"，后者启动一起保存在受跟踪的 `tools/prev/` 中的上一版本内核和 ramfs；`make snapshot` 把当前构建记录到那里（打发布标签后手动运行，绝不自动）。`tools/prev/` 保存 v0.17.1 的构建。

### 变更
- 驱动之外的一切都经过 HAL：`kmain`、`syscall.c`、`process.c`、`scheduler.c`、`exec.c`、`power.c`、`memory/{pmm,vmm,heap}.c`、`drivers/pci.c`、`fs/fat16.c` 中的所有磁盘访问，以及 `idt.c` 的异常处理程序和进度行（HAL 控制台本身不保存状态，因此在那里不增加风险）。驱动启动调用仍是直接的。`kmain` 的 Multiboot 魔数检查经由 `hal_boot_init()`。
- `ata_init()` 在开中断后立即运行，早于 PMM（仍只调用一次），因此启动日志中 `[ATA]` 出现在 `[PMM]` 之前。
- `pmm_init()` 使用引导加载程序给出的真实内存映射，而不是一个固定的连续块：只释放可用区域（向内按页取整，支持碎片化映射），前 1 MB 和 1–4 MB 保持保留，`kmain` 按真实地址把 ramfs 模块和 Multiboot2 信息块标记为已用。分配上限是显式的 8 MB（`PMM_LIMIT_ADDR`，2048 页）：内核通过其 0–8 MB 恒等映射访问物理页，因此其上的内存一概不分配。这是对记录在 `PROGRESS.md` 中的一个既有缺陷的缓解（根本修复：第 22 阶段）；启动日志中的 `[PMM] Total` 现在显示可分配的 8192 KB（过去显示旧的编译期 32768 KB 上限）。
- `tools/make_disk.sh` 向 `mkfs.vfat` 传 `-R 8`，使扇区 1 明确位于 FAT16 之外（现有磁盘本已如此：4 个保留扇区）。
- `PROGRESS.md` 记录了本阶段发现的两个既有问题：内核通过恒等映射写物理页而不做检查（`elf.c`、`process.c`；第 22 阶段），以及不带文件名的 `edit` 无法保存（Ctrl+S 报告误导性的 "saved (no disk)"）。
- `kernel/version.h`：`0.18.0`，阶段 `18`，"Safety/portability foundation"。

### 修复
- 自第 2 阶段起 `pmm_free_pages()` 多报了总页数那么多：`pmm_used` 从 0 开始，而位图从全部已用开始，因此释放区域时它变为负数（旧启动日志对 `Total: 32768KB` 显示 `Free: 61440KB`）。现在它从总数开始；启动时空闲为 1024 页（4096 KB），这才是真实数字。

<!-- entry-sha256: 88390aa5d6f86d15 -->
## [0.17.1] - 文档补丁：补齐 v0.17.0 收尾缺口 + ROADMAP 重组

### 修复
- README.md/PROGRESS.md："For planned Phases 17–31" 改为 "17–30"（ROADMAP 重组后在第 30 阶段即 DOOM 移植结束，v1.0.0 紧随其后收尾）。
- README.md：`make run` 记录为保留 `-no-reboot`；在 "Build and run" 一节记录了 `[0.17.0]` 中新增的 `make run-reboot-test`/`make inject` 目标。
- docs/testing.md：预期 selftest 输出块更新为 `[0.17.0]` 引入的真实 18/18 项测试输出（此前仍显示旧的 13/13 块）。

### 变更
- PROGRESS.md：注明 CLAUDE.md 要求每次合并进 `main` 时添加的永久 "NullOS vX.Y.Z (anterior)" GRUB 回退条目，在 `v0.16.0`/`v0.17.0` 合并时实际上从未实现，记为 ROADMAP 第 18-B 阶段的欠项。

<!-- entry-sha256: 0fb74f1393701226 -->
## [0.17.0] - 第 17 阶段：清理 A（审计修复、libnos/shell 工具、测试/构建基础设施）

### 新增
- **电源管理**（`kernel/power.c/h`）：`power_reboot()` 在排空 8042 控制器输入缓冲区后向它发脉冲（`0xFE` → 端口 `0x64`），若机器之后仍在运行则打印失败消息；`power_shutdown()` 通过 `pci_find_device()` 找到 PIIX4 电源管理功能（8086:7113），向其 `PM1a_CNT` I/O 寄存器写入 SLP_EN/SLP_TYP=0（ACPI S5，在 QEMU 下可用）。`SYS_REBOOT (31)`/`SYS_SHUTDOWN (32)` 以及 shell 的 `reboot`/`shutdown` 命令。
- `pci_find_device(vendor, device, &bus, &dev, &fn)` 和 `SYS_PCI_FIND (33)` / `nos_pci_find()`，使 `selftest` 能检查特定设备（Intel 440FX，8086:1237），而不只是“找到 ≥ 1 个”；注明一旦第 24 阶段把 QEMU 换成 `-machine q35`，预计会失效。PCI BAR 现在按头类型读取（类型 0：6 个 BAR，类型 1 桥：2 个，类型 2 CardBus：1 个）。
- `fat16_get_path(cluster, out, size)` / `SYS_GETCWD (30)` / `nos_getcwd()` / shell 的 `pwd`：沿 `..` 条目向上并在父目录中查找每个子目录名称，重建目录的绝对路径，以 `FAT16_PATH_MAX_DEPTH` (16) 为上限防止损坏的链。
- `vfs_write_all()`（整文件替换，支撑 `SYS_WRITE_FILE`）现在与 `vfs_write()`（在 `fd->pos` 处流式写入，支撑 `SYS_WRITE`）分开；`fat16_write_at(parent_cluster, name, pos, ...)` 执行定位写入，按需扩展簇链，每次调用都重新查找目录项，按数据 → FAT → 目录项的顺序写入，使 I/O 失败不会留下声称写入量多于实际的目录项。
- shell：`cat [file]`（`user/cat.c` 扩展为打印指定文件，未指定时复制标准输入），`cmd < file` / `cmd > file`（`run_redirected()`）：文件由 shell 打开，并通过管道操作符所用的同一个 `SYS_EXEC_PIPE` 作为 fd 传递（仅限外部程序，不能与 `|` 组合，内置命令不能重定向）。
- `user/lib/nullos.c/h` 增加标准名称的字符串/内存辅助函数（`memcpy`/`memset`/`memmove`/`memcmp`/`strlen`/`strcmp`/`strncmp`，外加 `nos_uitoa`）。需要它们是因为 GCC 自身可能生成对 `memcpy`/`memset`/`memmove` 的调用（结构体复制、循环惯用法识别）；`mem*` 函数使用 `rep movsb`/`rep stosb`，使 GCC 无法把实现变成对自身的调用。删除了各程序中这些辅助函数的副本。
- `tools/Makefile`：`make run-reboot-test`（与 `make run` 相同但不带 `-no-reboot`，因此 `reboot` 会真正重启客户机，而不是看起来像关机）；`make inject FILE=... [NAME=...]` 用 `mcopy` 把文件复制到 `build/disk.img`，无需重新构建 ISO（仅宿主机侧，`exec()` 仍不能从 FAT16 加载，那是第 19 阶段）。
- `docs/TODO.md`：记录欠着未写文档的持续更新的占位文件，每个版本打磨时清空（按 CLAUDE.md 新的 "Definition of Done" 约定）。
- `user/selftest.c`：新增 6 项测试（共 18 项）：`SYS_WRITE` 跨簇边界累积超过 128 字节、440FX PCI 检查、一个真实的两进程管道（`fork()` + `SYS_EXEC_PIPE` cat）、3 个同时退出的子进程下 `waitpid` 的正确性，以及 3 层深的 `mkdir`/`cd`/`pwd`。

### 修复
- **`vmm_map_page()`/`vmm_map_user_page()` 过去返回 `void`，悄悄吞掉超范围地址或页表池耗尽。** 现在返回 `int`（0 成功，`VMM_ERR_RANGE`/`VMM_ERR_NOMEM`）；每个调用方（`heap_expand()`、`exec()` 的用户栈循环、`elf_load()`、`process_fork()`）都检查结果，三处 `vmm_map_user_page` 调用点现在在失败时释放已分配的物理页，而不是泄漏它。
- `vmm_map_user_page()` 现在拒绝 `virt < 0x800000`：前 8 MB 是每个进程页目录共享的内核恒等映射，在那里做用户映射会为所有进程改变它。
- **`pmm_init(mem_upper)` 的页数公式 `(1024 + mem_upper) * 1024 / PAGE_SIZE` 在 `mem_upper` 很大时会溢出 `uint32_t` 并回绕成很小的页数。** 改为 `256 + mem_upper / 4`；如果 `total_pages <= 256`，现在跳过释放 1 MB 以上内存并给出警告。
- `alloc_pid()` 用了裸的 `cli`/`sti`，当从 `process_fork()` 自己的 `cli` 区段内调用时会过早重新开中断；改用 `irq_save()`/`irq_restore()`（保存/恢复 EFLAGS）。
- `process_spawn_user()` 现在像 `process_fork()` 那样原子地预留进程表槽位（`cli`/保存 EFLAGS，选槽位，标为 `PROCESS_BLOCKED`，分配 pid），消除了此前记录在案的两个并发 spawn 之间的竞争，以及调度器运行 `esp`/`cr3` 尚未建好的槽位的问题。
- `fat16_init()` 现在在把 `sectors_per_cluster == 0` 的 BPB 用作除数之前就拒绝它。
- `fat16_write_file()` 拒绝目录项，并且不再重新读取 `dir_lookup()` 刚留在 `dir_buf` 中的目录项扇区。
- `sys_read()` 在空行上不再回显退格，此前这会抹掉 shell 自己的 `> ` 提示符。
- `SYS_READ_RAW` 现在除 Ctrl 位（第 8 位）外还打包一个 Shift 位（第 9 位），因为内核在 `user/edit.c` 看到之前就自己消费了 Shift 的按下/松开扫描码；`edit.c` 增加了自己的 `sc_map_shift[]` 表。
- `sys_exec_pipe()` 清除全局 `exec_arg`，因为它本身不带参数；否则之前普通 `exec()` 遗留的 `arg` 可能到达新进程的 `SYS_GETARG`（例如管道中的 `cat` 看到过时的文件名，而不是读取重定向的标准输入）。

### 移除
- 删除了无用的内核任务创建路径 `process_spawn()`/`scheduler_spawn()` 和 `scheduler_task_bootstrap()`（自真正的用户进程取代它以来未再使用）。
- 删除了 `tools/run_qemu.sh`（那个较旧、启动 ISO 但不挂载磁盘的独立脚本），改用 `cd tools && make run`；`tools/setup_env.sh` 打印的后续步骤相应更新。
- 从基础 `QEMU_FLAGS` 中移除 `-no-reboot`（只保留在 `run`/`debug` 使用的新 `QEMU_FLAGS_RUN` 中），使 `run-reboot-test` 可以不带它。

### 变更
- `docs/setup.md`/`docs/kernel.md`/`docs/pipes.md`/`docs/filesystem.md`/`docs/scheduler.md`/`docs/syscalls.md`/`docs/shell.md`/`docs/testing.md`/`docs/pci.md`/`docs/memory.md` 均按上述内容更新；`PROGRESS.md` 按它自己超过 200-300 行即整理的规则重新组织/压缩（已结束阶段的细节各缩为一行，指向 CHANGELOG.md/README.md）。

<!-- entry-sha256: 51454f500582513a -->
## [0.16.0] - 第 16 阶段：管道和真正的 waitpid

### 新增
- **进程间管道**（`kernel/pipe.c/h`）：固定的静态池 `pipe_table[PIPE_MAX]`（`PIPE_MAX=8`，每个 `PIPE_BUF_SIZE=512` 字节），从不用 `kmalloc()` 分配；沿用与 `process_table`/`g_gate_waiters` 相同的固定数组风格，并有意避免在已知的 `process_exit()` 泄漏之上再增加第二种无法回收的堆分配。每个管道单读单写，参照 `ata.c` 的 `g_irq_waiter` 先例。
- `vfs_fd_t` 增加两个后端标签 `VFS_PIPE_READ`/`VFS_PIPE_WRITE`，以及一个新的 `vfs_dup()`，在复制（`fork()`、`SYS_EXEC_PIPE`）时增加管道引用计数。需要它是因为不经它的原始结构体复制会让某个持有者的 `close()` 把管道引用计数降到仍真正打开的副本数以下。
- 管道上的阻塞读写，复用 `PROCESS_BLOCKED`/`scheduler_block_current()`：缓冲区满时写操作阻塞在 `pipe->write_waiter` 上，缓冲区空时读操作阻塞在 `pipe->read_waiter` 上（除非 `write_refs == 0`，此时立即返回 EOF）；每一端在腾出空间/产生数据时在 `cli`/`sti` 下唤醒另一端。写端退出向阻塞的读端传递 EOF；读端退出向阻塞的写端传递管道断开错误（-1）。
- `SYS_PIPE (28)` / `nos_pipe(fds)`：创建管道，返回一个读 fd 和一个写 fd，可像任何其他 fd 一样用于 `SYS_READ`/`SYS_WRITE`。
- `SYS_EXEC_PIPE (29)` / `nos_exec_pipe(name, stdin_fd, stdout_fd)`：启动管道的一个阶段，无需 `fork()`+`dup2()`+`exec()`（这种做法在此不适用：NullOS 的 `exec()` 创建全新进程而不是替换调用方的映像，这也正是第 15 阶段 `cwd_cluster` 缺陷存在的原因）。`process_spawn_user()` 增加 `start_blocked` 参数，像第 15 阶段传递 `cwd_cluster` 那样经 `scheduler_spawn_user()`/`exec()` 传递：新进程保持 `PROCESS_BLOCKED`，直到 `sys_exec_pipe()` 把重定向端填入其 `fd_table` 并设置 `stdin_redirect`/`stdout_redirect`（新的 `process_t` 字段，默认 `-1`），然后调用新的 `process_make_ready()` 把它置为 `PROCESS_READY`。
- 设置了 `stdin_redirect`/`stdout_redirect` 时，`sys_read()`/`sys_write()` 透明地通过它们解析 fd 0/1/2，因此程序（例如 `user/cat.c`，一个读标准输入写标准输出的最小管道接收端）完全不需要知道管道的存在。
- shell：`cmd1 | cmd2`（`user/shell.c` 中的 `run_pipeline()`）：两边都必须是真正的 ramfs 程序而不是内置命令（内置命令直接写 VGA，从不经过 fd 1）。启动两个阶段后，shell 关闭它自己持有的管道读/写 fd 副本（跳过这一步会让写端引用计数即使在真正的写者退出后仍大于 0，使读者永远挂起），并对两个 pid 调用 `nos_wait()`。
- 真正阻塞的 `waitpid`：`process_t.waiting_for_pid` 在阻塞前一刻设置、唤醒后一刻清除（在同一个 `cli`/`sti` 区段内，与 `ata_wait_irq()` 相同的纪律）；`process_exit()` 扫描所有 `waiting_for_pid` 匹配的 `PROCESS_BLOCKED` 进程，只唤醒它们。`SYS_WAIT` 的接口（本来就是指定 pid，而不是“任意子进程”）不变，只替换了此前每 100 ms 轮询的实现（`scheduler_sleep_current(10)`）。
- `docs/pipes.md`：新文件，包含完整的管道设计（存储、阻塞协议、引用计数/EOF、`SYS_EXEC_PIPE`、手动测试）。
- `user/cat.c`：最小管道接收端，专门加入以便有一个真正的第二端点来测试 `forktest | cat`（现有的内置命令如 `ps`/`echo` 完全绕过 fd 1）。

### 修复
- **`kernel/keyboard.c` 完全没有处理 Shift**：因为它让人无法在 shell 中输入 `cmd1 | cmd2` 而被发现（`Shift+\` 从不产生 `|`，`Shift+5` 从不产生 `%`）。没有 Shift 扫描码表，也没有跟踪 Shift 按下/松开（只有 `ctrl_pressed`）；每个字符都来自唯一的无 Shift `scancode_map`。修复方法是跟踪 Shift（按下 `0x2A`/`0x36`，松开 `0xAA`/`0xB6`），并增加第二张按索引对应的 `scancode_map_shift` 表。`user/edit.c` 自己的 `sc_map` 表所用的原始扫描码路径有同样的缺口，有意未修复（超出范围，见下文）。
- `sys_exit()` 的 fd 清理过去直接把 `fd_table[slot][j].used` 置零，绕过了 `vfs_close()`。这对 ramfs/FAT16 无害（除该标志外无操作），但对管道来说，这是进程的管道端引用在退出时唯一被释放的地方。`sys_exit()` 现在对每个使用中的 fd 调用 `vfs_close()`。

### 变更
- `SYS_FORK` 原有的 `fd_table` 原始复制之后，现在对每个复制的条目调用 `vfs_dup()`，使 fork 出的子进程的管道端引用被正确计数（对 ramfs/FAT16 条目无操作）。
- `process_fork()` 还把新的 `stdin_redirect`/`stdout_redirect` 字段从父进程复制到子进程。

### 移除 / 已知限制
- `user/edit.c` 的原始扫描码输入仍不支持 Shift（在编辑器内输入大写字母或 Shift 符号不受本阶段键盘修复影响），记录为已知技术债，需要在 `keyboard.c` 的原始路径和 `edit.c` 的 `sc_map` 表中单独修复。
- `SYS_EXEC_PIPE` 没有 `arg` 参数：3 个系统调用寄存器全用于 `name`+`stdin_fd`+`stdout_fd`，因此在这个初版中管道命令不能接受 `SYS_EXEC` 式的文件名参数。

<!-- entry-sha256: 87a2359938f551e9 -->
## [0.15.1] - libnos：共享的用户空间系统调用封装库

### 新增
- `user/lib/nullos.c/h`（"libnos"）：每个系统调用一个薄的 `nos_*` 封装（`nos_write`、`nos_open`、`nos_fork`、`nos_mkdir` 等），用直接从 `kernel/syscall.h` 引入的对应 `SYS_*` 编号执行 `int $0x80`，并返回内核放在 `eax` 中的值，不添加任何逻辑，不重试。取代此前在 `shell.c`、`edit.c`、`forktest.c`、`selftest.c`、`init.c`、`spintest.c` 中各自手写的六份重复封装。
- `user/Makefile`：`lib/nullos.c` 编译一次为 `$(BUILD)/lib/nullos.o`，现在每个程序的链接行都在自己的 `.c` 文件之外包含它。
- `docs/kernel.md`：新增 "User-space syscall library (libnos)" 一节，说明设计以及为新系统调用添加封装的步骤（在 `nullos.c`/`nullos.h` 中加一个函数，不需要它的程序无需改动）。

### 变更
- `nos_write`/`nos_read` 接受显式的 `fd` 参数。它们取代的封装在某些程序中把 `fd` 硬编码在内联代码里（写为 `1`，读为 `0`），尽管真正的 `SYS_WRITE`/`SYS_READ` 系统调用一直接受 `(fd, buf, len)`；`edit.c` 和 `selftest.c` 已各自独立采用显式形式，因此以此为标准。
- `nos_exec(name, arg)` 以系统调用真正的双参数签名取代 `shell.c` 旧的 `sys_exec(name)` / `sys_exec_arg(name, arg)` 拆分（`arg` 可以为 `NULL`）。

### 修复
- 旧的单参数 `sys_exec(name)` 内联汇编从不约束 `ecx`，因此内核的 `sys_exec` 把 `ecx` 中的任意垃圾当作参数指针读取。实际上无害（无效地址只会让 `copy_user_str` 悄悄失败），但由 `nos_exec` 统一的双参数形式修复，而不是保留。

<!-- entry-sha256: 0cb1dea06eec0fd6 -->
## [0.15.0] - 第 15 阶段：FAT16 子目录

### 新增
- **FAT16 子目录**：`mkdir`/`cd`，以及支持路径的 `touch`/`edit`/`ls`（例如 `edit docs/notes.txt`）。子目录是一个带 `ATTR_DIRECTORY` 的普通目录项，其 `first_cluster` 是一条常规 FAT 链的起点（像文件数据一样增长）；其第一个扇区存放 `.`/`..` 条目。根目录仍是旧的固定大小区域，没有链，也没有 `.`/`..`。
- `kernel/fs/fat16.c` 中共享的查找/插入/路径遍历核心，取代旧的仅根目录扫描，使每条 FAT16 代码路径都走同一套逻辑而不是重复实现：`dir_iter_t`/`dir_iter_next_sector()`（遍历目录扇区，根目录或链）、`dir_lookup()`（唯一构造 11 字节名称并比较的地方）、`dir_insert()`（唯一查找空闲/已删除槽位并写目录项的地方，子目录满时通过 `fat16_alloc_cluster()` 扩展其链）、`resolve_path()`（通过 `dir_lookup()` 遍历以 `"/"` 分隔的路径，停在最后一个组成部分之前）、`fat16_flush_fat()`、`fat16_free_chain()`。`fat16_find`、`fat16_create`、`fat16_mkdir`、`fat16_readdir`、`fat16_resolve_dir` 现在是这个核心之上的薄封装。
- `process_t.cwd_cluster`（`kernel/process.h`）：进程的当前目录（0 = 根目录）。在 `process_fork()` 中从父进程复制到子进程。`exec()` 增加显式的 `cwd_cluster` 参数（`kernel/exec.c/.h`），经 `scheduler_spawn_user()`/`process_spawn_user()` 传递，因此 `run`/`edit`（创建全新进程而不是 fork 调用方）也继承启动进程的当前目录，而不是总从根目录开始。
- `SYS_CHDIR (26)` / `chdir(path)`：仅在确认成功（`fat16_resolve_dir()` 返回 1）时改变调用方的 `cwd_cluster`，每条失败路径都保持不变。
- `SYS_MKDIR (27)` / `mkdir(path)`：创建目录；若同名目录已存在则幂等，若同名文件存在则失败。
- `SYS_READDIR` 的签名改为接受可选的路径参数（NULL/空 = 调用方当前目录）；给定路径在打印任何内容之前经 `fat16_resolve_dir()` 解析，无法解析的路径会报告错误而不回退到当前目录。`ls` 输出现在用 `<DIR>` 代替字节大小来标记目录。
- `user/selftest.c`：四项新测试（`mkdir`、子目录内文件写读往返、`fork()` 继承 `cwd_cluster`、子目录文件不泄漏到根目录），测试套件达到 11/11。测试文件名有意改为具有不同 FAT 8.3 编码（`st_root.txt`/`st_sub.txt`/`st_mark.txt`），因为早先使用 `selftest_*.txt` 名称的版本发生了冲突（见“修复”）。
- `docs/setup.md`：Arch Linux 手动软件包清单，以及记录 `tools/docker_build.sh` 路径的 Windows/macOS 章节（两个平台上均未测试，已注明）。

### 修复
- **`to_8_3()` 丢掉超过 8 个字符的基本名的扩展名**（例如 `"selftest_tmp.txt"` → `"SELFTEST"` 而不是 `"SELFTEST.TXT"`）：基本名循环在 8 字符上限处停止扫描，没有继续向后查找真正的 `.`。现在它超过上限后继续扫描（不写入），直到找到 `.` 或字符串结尾。这已经造成过真实冲突：`selftest_tmp.txt`/`selftest_sub.txt`/`selftest_fork_marker.txt` 都压成同一个磁盘名称 `SELFTESTTXT`，导致 `user/selftest.c` 的子目录隔离检查误报失败（通过重命名测试文件修复，而不是进一步改变截断规则；这是 8.3 固有的限制）。
- `to_8_3(".")`/`to_8_3("..")` 现在在开头特殊处理，而不是走常规的名称/扩展名拆分，后者把开头的 `.` 当作扩展名分隔符，两者都产生错误字节。没有这一处理，`resolve_path()` 永远匹配不到 `fat16_mkdir` 写入的 `.`/`..` 条目，使每个子目录中的 `cd .`/`cd ..` 失效。
- **`g_irq_fired`（`kernel/drivers/ata.c`）现在在发出新 ATA 命令的瞬间复位**（`ata_read_sector`/`ata_write_sector`，针对 `CMD_READ`/`CMD_WRITE`/`CMD_FLUSH`），而不只是在等待结束时复位。由本阶段测试中的一个偶发缺陷发现：`fat16_init()` 启动时约 65 次读取走轮询回退（尚无当前进程），从不消费 `g_irq_fired`，因此其中某次读取的真实完成 IRQ 可能一直残留，直到之后一次真正由 IRQ 驱动的等待把它误认为自己命令的完成，没有实际等待就返回。
- `run`/`edit`（`exec()`/`SYS_EXEC`）此前总是在根目录启动新进程，不管调用方的当前目录，不像已经继承它的 `fork()`；在本阶段的手动测试中发现。
- 新分配的目录簇现在在写入 `.`/`..` 之前逐扇区显式清零，因此复用簇的残留数据不会在首次扫描时被误读为真实目录项。

### 变更
- `fat16_find`/`fat16_create`/`fat16_mkdir`/`fat16_resolve_dir` 现在都接受显式的目录簇（cwd）参数，并据此解析相对路径；`vfs_open`/`vfs_create`（`kernel/fs/vfs.c`）把调用方的 `cwd_cluster` 传下去。`vfs_fd_t` 在打开/创建时缓存 `parent_cluster` + 最后的路径组成部分，而不是完整路径，因此之后的 `vfs_write()` 不依赖写入时进程的当前目录（自打开文件以来可能已通过 `cd` 改变）。
- `fat16_write_file(parent_cluster, name, buf, len)` 现在接受已解析的父簇和单个最终路径组成部分，而不是完整路径。
- 重名策略：若同名目录已存在，`fat16_create` 失败；若同名文件已存在，`fat16_mkdir` 失败（两者对类型匹配的现有条目仍幂等）。
- ROADMAP.md 中 15 及之后的阶段编号顺移一位：FAT16 子目录原计划为 "Phase 17"，但在列表中排在它之前的两个进程相关阶段（管道、写时复制 fork）之前完成，占用下一个可用的已完成阶段编号（15）；那两个重新编号为 16/17。

<!-- entry-sha256: 40385bf3e4721035 -->
## [0.14.2] - 文档审计修复、LICENSE、推送规则约定、`make debug`

### 新增
- `LICENSE`：MIT 许可证文件（此前 README 只写了 "MIT"，仓库中没有实际的许可证文件）。
- `tools/Makefile`：新增 `make debug` 目标，使用 `qemu-system-i386`（而不是 `qemu-system-x86_64`）并带 `-s -S` 供 GDB 使用。x86_64 版 QEMU 的 gdbstub 无论 `-cpu` 如何总是通过线路报告 64 位寄存器集，GDB 会以 "g packet reply is too long" 拒绝；i386 版如预期报告普通 i386。`make run` 不受影响，继续使用 `qemu-system-x86_64`。
- `.gitignore`：编辑器/IDE 产物（`.vscode/`、`.idea/`、`*.swp`/`*.swo`、`*~`、`.DS_Store`、`Thumbs.db`）。
- `CLAUDE.md`：新增 "Regra de push" 一节（推送到工作分支要求本任务至少改动一个 `.c`/`.h`/`.asm` 文件；纯文档改动不触发推送，除非它们追溯修正已推送的版本），并细化 "`[Unreleased]`" CHANGELOG 流程：中间工作累积在 `[Unreleased]` 下，只有用户明确要求结束某版本时才升 `kernel/version.h`，取代此前每个小任务立即升 PATCH 的规则。

### 修复
- `docs/setup.md`：对照实际脚本审计后更正了几处过时/不准确的说法：交叉编译器必须是 `i686-elf-gcc`（32 位），而不是旧文本暗示的 `x86_64-elf-gcc`；Docker 一节现在描述项目实际的 `tools/docker_build.sh`，而不是通用的 `ghcr.io/osdev/osdev-env` 镜像；crosstool-ng 说明的目标是 `i686-unknown-elf` 而不是 `x86_64-unknown-elf`。
- `docs/kernel.md`："Using the ramfs" 一节此前把 `tools/mkramfs` 描述为“待实现”并给出手动构建步骤；已更正为 `tools/make_ramfs.py` 已完全实现并接入 `make`/`make all`，并换成向 ramfs 添加新用户程序的实际步骤。
- `README.md`：许可证一行现在链接到新的 `LICENSE` 文件，而不只是写 "MIT"。

<!-- entry-sha256: d59bcdd63e1fa80c -->
## [0.14.1] - 文档重组 + selftest 工具

### 新增
- `user/selftest.c`：自动化回归测试套件（在 shell 中执行 `run selftest`），覆盖通过 `SYS_CREATE`/`SYS_WRITE_FILE`/`SYS_READ` 创建/写入/读取文件、`fork()`+`SYS_WAIT`，以及 `SYS_PCI_LIST` 的设备数量；以 PASS/FAIL 结果代替每次改内核后手动操作 `touch`/`edit`/`ls`/`fork`。
- `docs/kernel.md`、`docs/memory.md`、`docs/scheduler.md`、`docs/syscalls.md`、`docs/filesystem.md`、`docs/security.md`、`docs/pci.md`、`docs/shell.md`、`docs/testing.md`：从 `README.md` 拆分出的按系统划分的技术文档，每个子系统一个文件。
- `kernel/drivers/pci.c`/`pci.h`：`pci_device_count()`，返回上次 `pci_scan_bus()` 的计数而不重新扫描，使调用方无需解析 VGA 文本输出就能检查“是否找到任何设备”。

### 变更
- `README.md` 重组为精简索引：简短概述、版本横幅、仅列*已完成*阶段的表格、指向 `ROADMAP.md`（新文件，未来阶段规划移到那里）和各 `docs/<subject>.md` 的链接、构建说明、许可证。此前内联在 README 中的第 15-21 阶段详细规划移到 `ROADMAP.md`，内容不变。
- `kernel/syscall.c`：`SYS_PCI_LIST` 现在返回 `pci_device_count()` 而不是总是 `0`。
- `CLAUDE.md`：记录新的 README/ROADMAP/docs 划分以及 `MAJOR.MINOR.PATCH` 版本方案（MINOR 专门保留给已完成阶段的编号；PATCH 用于不触及 MINOR/`NULLOS_PHASE` 的中间工作：文档重组、测试工具、小的增量功能）。
- 本版本本身就是新方案下的一个 PATCH（`0.14.0` → `0.14.1`）：没有新阶段，只有文档拆分和 `selftest.c`/`pci_device_count()`。

<!-- entry-sha256: b7bb4d22c56fc748 -->
## [0.14.0] - 第 14 阶段：内核内存安全加固

### 新增
- `PROGRESS.md`：供之后会话使用的新工作记忆文件：当前阶段状态、不显而易见的架构决策和已知技术债，明确不重复 README 内容。
- `kernel/version.h`：版本字符串的唯一来源（`NULLOS_VERSION`/`NULLOS_PHASE`/`NULLOS_PHASE_DESC`，组合出 `NULLOS_BANNER`/`NULLOS_SHORT_BANNER`）；`kernel/main.c` 的启动横幅、`user/shell.c` 的 `fetch`/`uname`（因为它是不含内核类型的纯文本宏，直接包含）以及 `tools/grub.cfg`（构建时从新的 `tools/grub.cfg.in` 生成）都从它读取，而不是各自硬编码版本字符串。
- `kernel/syscall.c`：`user_ptr_valid()`/`copy_from_user()`/`copy_to_user()`：在触碰任何字节之前，确认整个 `[addr, addr+len)` 范围已映射**并且**带 `VMM_USER`（通过新的、更严格的 `vmm_get_user_phys_from_dir()`）。`sys_write`、`sys_read`、`sys_write_file` 和 `sys_meminfo` 改为经由它们，关闭了 4 个已确认的 ring 3 → ring 0 任意内存读写漏洞：进程可以让系统调用指向内核自己的恒等映射内存（堆、页表）以读取或破坏它。
- `kernel/memory/vmm.c`/`vmm.h`：`vmm_get_user_phys_from_dir()`，类似现有的 `vmm_get_phys_from_dir()`，但要求 PDE 和 PTE 上都有 `VMM_USER`，而不只是“存在”（每个进程的页目录都克隆内核的 PDE0/PDE1，因此该区域在各处总是“存在”但从不带 `VMM_USER`）。
- `kernel/memory/heap.c`：`kmalloc()` 现在在做“按 4 字节对齐”运算（`size + 3`）之前就拒绝任何 `size > HEAP_MAX - HEAP_START`，否则接近 `UINT32_MAX` 的大小会悄悄溢出，返回一个比请求小得多的块。

### 修复
- `kernel/syscall.c`：`user_kptr()`（`sys_open`/`sys_create`/`sys_exec`/`sys_getarg` 复制文件名/参数背后的字节解析辅助函数）现在通过 `vmm_get_user_phys_from_dir()` 而不是更宽松的 `vmm_get_phys_from_dir()` 解析，在这四个系统调用中关闭了同样的内核内存泄露缺口，调用点无需任何改动。
- `sys_open`：删除残留的调试输出。

<!-- entry-sha256: 8f9734d753e2e6cd -->
## [0.13.0] - 第 13 阶段：fork()

### 新增
- `process_fork()`（`kernel/process.c`）：完整（非写时复制）复制地址空间：一个新的页目录，为父进程实际映射的每一页（代码/数据/栈）分配新的物理页，并为每个打开的文件复制 fd 表项。在 `cli`/`sti` 下原子地认领空闲进程表槽位（分配 pid 和把状态设为 `PROCESS_BLOCKED` 在一个不可中断步骤内完成），使两个并发 `fork()` 不会在同一槽位冲突。
- 通过伪造内核栈恢复子进程：从父进程系统调用入口捕获的 13 字帧（8 个 `pusha` 寄存器 + CPU 的 ring3→ring0 陷阱帧）复制到子进程栈上，`eax` 强制为 0，返回地址指向 `isr.asm` 中新的 `isr128_resume` 标签（就在现有 `popa`/`iret` 之前），而不是正常的引导函数。调度器第一次切换进子进程时落在 `isr128_resume`，在 ring 3 中从父进程 `fork()` 调用之后的指令以 `eax=0` 继续执行。
- `g_syscall_frame`（`kernel/syscall.c`）：由 `isr128` 在 `pusha` 之后立即设置；`sys_fork()` 第一件事就是（在任何可抢占操作之前）把它复制到局部缓冲区，使另一个进程的系统调用入口不能在复制中途覆盖它。
- `SYS_FORK` (25)：`fork() → child pid (parent) / 0 (child) / -1`（在父进程中返回子进程 pid，在子进程中返回 0）。`process_fork()` 成功后，把 `fd_table[parent_slot]` 复制到 `fd_table[child_slot]`（浅拷贝：之后每个 fd 独立跟踪自己的读写位置，不是 POSIX 的共享偏移语义）。
- `user/forktest.c`：调用 `fork()` 并打印自己是父进程还是子进程。
- `CLAUDE.md`：新增 "Documentação" 一节，要求每当阶段/功能完成并确认测试通过时，在同一任务中更新 README。

在代码注释中记录的、明确超出范围的已知限制：`process_spawn()`/`process_spawn_user()` 认领空闲槽位时仍没有 `cli`/`sti` 保护；`process_exit()` 从不释放进程的 `cr3` 或其映射页（包括 fork 出的子进程）；页复制假定物理页落在前 8MB 恒等映射内，与 `elf_load()` 已有的假设相同。

<!-- entry-sha256: 20d49e23196a0522 -->
## [0.12.0] - 第 12 阶段：IRQ 驱动的 ATA

### 变更
- `kernel/drivers/ata.c`：当从已调度的进程调用时，`ata_read_sector`/`ata_write_sector` 现在通过 IRQ14/15 等待命令完成，而不是忙等轮询；没有当前进程时保留原来的轮询路径作为回退（启动早期，例如调度器运行任何东西之前 `fat16_init()` 读取 BPB）。`probe()` 和复位/检测路径不变，它们只在启动时运行一次。
- `kernel/isr.asm`/`idt.c`：按现有 IRQ0/IRQ1 模式新增 `irq14`/`irq15` 桩（向量 46/47）；`ata_init()` 注册处理程序并取消屏蔽检测到的通道对应线路，外加主 PIC 的 IRQ2 级联线（任何从 PIC 的 IRQ 到达 CPU 都需要它）。
- `ata_irq_handler()`：有意保持最小：确认驱动器的 IRQ（读 Status 清除该线），并把等待进程翻回 `PROCESS_READY`；自身从不触碰调度器或执行上下文切换。
- `ata_wait_irq()`：检查“IRQ 是否已触发？”标志，若未置位，把进程标为 `PROCESS_BLOCKED` 并调用新的 `scheduler_block_current()`；检查和状态转换在同一个 `cli`/`sti` 区段内完成，因此阻塞完成之前触发的 IRQ 永远不会丢失。
- 新的互斥门（`ata_gate_acquire`/`ata_gate_release`）在进程间串行化 ATA 控制器访问，因为进程不再在整个磁盘操作期间持有 CPU；等待该门的第二个进程同样真正阻塞（不忙等），被唤醒后重新检查门状态。

### 新增
- `PROCESS_BLOCKED`（`kernel/process.h`）：与 `PROCESS_SLEEPING` 不同的新进程状态，使定时器基于节拍的唤醒（`process_wake_sleepers`）永远不会碰到等待磁盘 IRQ 之类外部事件的进程。
- `scheduler_block_current()`（`kernel/scheduler.c`）：`scheduler_yield()` 的姊妹函数，让出 CPU 但不强制把进程状态改回 `READY`，这一转换由调用方（或持有该等待的一方）负责。IRQ 处理程序和门在唤醒之前都会再次确认等待者仍处于 `PROCESS_BLOCKED`，因此在等待时被终止的进程不会复活一个可能已被复用的进程表槽位。

<!-- entry-sha256: 56f108c3679e0540 -->
## [0.11.0] - 第 11 阶段：PCI 总线枚举

### 新增
- `kernel/drivers/pci.c`/`pci.h`：通过旧式配置机制 #1 访问 PCI 配置空间（在 `CONFIG_ADDRESS`/`0xCF8` 和 `CONFIG_DATA`/`0xCFC` 上做 32 位 `outl`/`inl`）；`pci_config_read32/16/8` 总是读取所在的双字，对较窄宽度做移位/掩码。
- `pci_scan_bus()`：遍历总线 0-255 × 设备 0-31 × 功能 0-7（厂商 ID `0xFFFF` = 空槽；只有当功能 0 的头类型通过位 `0x80` 声明自己是多功能时才探测功能 1-7），在静态表中保存最多 64 个设备的厂商/设备 ID、类/子类/prog IF、头类型和全部 6 个原始 BAR。
- `pci_print_list()`：把该表以 `bus:device.function  vendor=XXXX device=XXXX class=XX/XX progif=XX htype=XX` 格式输出到 VGA，对至少有一个非零 BAR 的设备另加一行 `bars:`。
- `SYS_PCI_LIST` (24)：重新打印启动时捕获的表而不重新扫描；`user/shell.c` 增加 `lspci` 命令。
- `kmain` 在 FAT16 初始化之后立即调用 `pci_scan_bus()` + `pci_print_list()`（启动日志中的 `[PCI]`）：独立的硬件发现，不在磁盘挂载关键路径上。

<!-- entry-sha256: 2b8d8c4dfb89533d -->
## [0.10.1] - 第 10 阶段：英文翻译

纯文本/注释翻译，功能无变化。所有带葡萄牙语注释、启动/错误/帮助字符串和标识符的内核、用户态和工具源文件都翻译成英文（`boot/boot.asm`、`docs/setup.md`、`kernel/drivers/`、`kernel/fs/`、`kernel/memory/` 全部、`kernel/{gdt,idt,isr,keyboard,main,pic,process,ramfs,scheduler,syscall,timer,usermode}.*`、`tools/{Makefile,grub.cfg,make_disk.sh,make_ramfs.py,setup_env.sh}`、`user/{edit,init,shell,spintest}.c`），共涉及 46 个文件。`README.md` 完全用英文重写（此前是葡萄牙语和英语混杂）。

### 变更
- `CLAUDE.md`：大幅扩充：新增 "Debug e instrumentação temporária" 一节（调试打印只走串口，绝不重复镜像的 `serial_putchar` 调用，调查结束后删除临时插桩，总是在干净的磁盘状态下复现）和 "Convenções técnicas" 一节（严格 C99，无 libc，不在 `kmalloc`/`kfree` 之外分配内存，小心固定大小的 FAT16 目录项数组和未定义行为，注意 `fat16_find` 和 `fat16_write_file` 之间重复的查找/比较逻辑，在底层磁盘函数中区分“主 I/O 操作失败”和“刷新/确认失败”）。新增 **"Idioma do código"** 规则：从本版本起，所有新代码（注释、启动消息、错误字符串、帮助文本、标识符）必须用英文编写，改动现有文件时顺便翻译范围内附近的葡萄牙语文本；聊天提示仍用葡萄牙语，只有代码/系统输出今后改为英文。

<!-- entry-sha256: 0ca34a204a15062d -->
## [0.10.0] - 第 10 阶段：持久化磁盘（ATA PIO + FAT16）

### 新增
- `kernel/drivers/ata.c`/`ata.h`：仅轮询的 ATA PIO 驱动（无 IRQ/DMA）。`ata_init()` 用 `IDENTIFY`（`0xEC`）探测全部四个可能的驱动器（主/从通道 × 主/从盘），并按 `LBA_MID=0x14`/`LBA_HI=0xEB` 签名拒绝 ATAPI 设备；`ata_read_sector`/`ata_write_sector` 执行 LBA28 的 `READ SECTORS`(`0x20`)/`WRITE SECTORS`(`0x30`)+`CACHE FLUSH`(`0xE7`)，轮询 `BSY`/`DRQ` 状态位（`wait_not_busy`/`wait_drq`），而不是用固定延时。
- `kernel/fs/fat16.c`/`fat16.h`：基于 ATA 驱动的 FAT16 文件系统。从扇区 0 读取 BPB，把整个 FAT 表缓存在内核堆中；`fat16_find`/`fat16_readdir` 扫描根目录（经 `to_8_3` 的 8.3 名称）；`fat16_read_at` 从任意字节偏移沿簇链读取；`fat16_write_file` 释放文件旧簇链，分配新的（`fat16_alloc_cluster`），写数据并把更新后的 FAT 刷回磁盘（`fat16_flush_fat`）；`fat16_create` 查找空闲/已删除的根目录项并写入空目录项（幂等：文件已存在时静默成功）。
- `kernel/fs/vfs.c`/`vfs.h`：文件系统调用使用的单一分发器：`vfs_open` 先试（只读的）ramfs，再试 FAT16；`vfs_create` 先试 `vfs_open`，只有什么都没找到时才创建 FAT16 条目；`vfs_write` 拒绝写入基于 ramfs 的 fd。
- 十一个新系统调用：`SYS_READ_RAW`（13，阻塞读取原始扫描码，无回显，`scancode | (ctrl<<8)`）、`SYS_GOTOXY` (14)、`SYS_CLEAR` (15)、`SYS_GETARG`（16，读取扩展后的 `SYS_EXEC` 传递的参数字符串）、`SYS_KBD_FLUSH` (17)、`SYS_SETCOLOR` (18)、`SYS_SET_RAW_MODE`（19，关闭 `SYS_READ` 的回显）、`SYS_WAIT`（20，阻塞直到某 PID 退出）、`SYS_READDIR`（21，通过 VGA 列出 ramfs + FAT16 条目）、`SYS_WRITE_FILE`（22，写入基于 FAT16 的 fd）、`SYS_CREATE`（23，在 FAT16 上打开或创建）。
- `kernel/keyboard.c`/`.h`：在现有翻译字符缓冲区旁增加第二个并行的原始扫描码环形缓冲区（`kb_raw_buf`），以及支撑 `SYS_READ_RAW`/`SYS_KBD_FLUSH` 的 `keyboard_raw_nowait()` 和 `keyboard_flush()`（清空两个缓冲区）。
- `user/edit.c`：全屏文本编辑器：把文件加载到内存缓冲区（`load_file`，不存在时用 `SYS_CREATE` 创建并保持 fd 打开），用 `SYS_GOTOXY`/`SYS_SETCOLOR`/`SYS_CLEAR` 渲染，在启用 `SYS_SET_RAW_MODE` 下通过 `SYS_READ_RAW` 读取原始按键，Ctrl+S 时用 `SYS_WRITE_FILE` 保存整个缓冲区（状态行显示 "salvo"，若没有后备磁盘则显示 "salvo (sem disco)"）；Ctrl+Q 关闭 fd 并退出。
- `user/shell.c`：新命令 `touch <name>`（通过 `SYS_CREATE`+`SYS_CLOSE` 创建空文件）和 `ls`（通过 `SYS_READDIR` 分别列出 ramfs 和 FAT16 条目）；`run` 现在还通过扩展后的 `SYS_EXEC`/`SYS_GETARG` 传递参数字符串。
- `tools/make_disk.sh`、`tools/Makefile`（`disk` 目标）：仅当 32 MB FAT16 `build/disk.img` 不存在时才用 `mkfs.vfat` 生成，因此磁盘数据在重新构建后保留；`make run` 以 `-drive file=build/disk.img,format=raw,if=ide` 挂载它。
- `tools/readme.txt`：复制到生成的 FAT16 磁盘映像上的模板文件。

### 变更
- `kmain` 现在在调度器启动后立即调用 `ata_init()` 和 `fat16_init()`；如果没有磁盘或不是有效的 FAT16，启动照常继续，对磁盘的文件操作只返回 -1 而不崩溃。
- `SYS_WRITE`（fd 1/2）仍只写 VGA；文件写入走新的专用 `SYS_WRITE_FILE`，经 `vfs_write`/`fat16_write_file`；ramfs 保持只读。

<!-- entry-sha256: a8abbb10570bf610 -->
## [0.9.0] - 第 9 阶段：ramfs 文件的 `SYS_OPEN`/`SYS_CLOSE`/`SYS_READ`

### 新增
- `SYS_OPEN` (11)：`open(name) → fd (≥3) or -1`。从用户态复制名称（与 `SYS_EXEC` 相同的 `user_kptr` 技术），用 `ramfs_find` 查找，并在新的每进程文件描述符表中分配第一个空槽。
- `SYS_CLOSE` (12)：`close(fd) → 0 or -1`，释放 fd 槽位。
- `kernel/syscall.c`：全局 `fd_table[PROCESS_MAX][FD_PER_PROC]`（每进程 8 个描述符，fd 0-2 保留给 stdin/stdout/stderr，文件 fd 从 3 开始），为每个打开的 ramfs 文件记录 `{used, offset, size, pos}`，以 `proc_slot()`（进程在进程表中的下标）为索引。`sys_exit()` 现在把退出进程的每个 fd 槽清零，防止槽位泄漏。
- `kernel/ramfs.h`：导出 `ramfs_base`（此前是 `ramfs.c` 的文件局部变量），使 `syscall.c` 可以直接从挂载的映像中读取文件字节。

### 变更
- `SYS_READ` 现在是多态的：fd 0 仍像以前一样带回显/退格地阻塞在键盘上；fd ≥ 3 对经 `SYS_OPEN` 打开的 fd 从 `ramfs_base + offset + pos` 读取最多 `len` 字节，非阻塞地推进位置，到 EOF 返回 0 而不阻塞。

<!-- entry-sha256: 091a7c6e79d9c804 -->
## [0.8.0] - 第 8 阶段：`SYS_EXEC`、Ctrl+C、前台 PID

### 新增
- `SYS_EXEC` (10)：`exec(name) → pid or -1`。`sys_exec()` 通过 `vmm_get_phys_from_dir(cur->cr3, vaddr)`（新的 `user_kptr()` 辅助函数）从调用进程的虚拟地址空间逐字节复制程序名，然后调用内核的 `exec()` 并返回新进程的 PID。
- `kernel/keyboard.c`：跟踪左 Ctrl 的按下/松开（扫描码 `0x1D`/`0x9D`）；按住 Ctrl 按下 `C`（`0x2E`）时，向环形缓冲区注入 `0x03` 而不是普通字符。
- `kernel/syscall.c`：`sys_read()` 看到该字节时立即以 `buf[0] = 0x03` 返回并回显 `^C\n`，而不是把它当普通按键。
- `user/shell.c`：新命令 `run <program>`（调用 `sys_exec`）；shell 在 `foreground_pid` 中记录启动的 PID，从 `sys_read` 收到 Ctrl+C 时调用 `sys_kill(foreground_pid)` 并清除它。输入其他命令时 `foreground_pid` 复位。

<!-- entry-sha256: 6f08d285118bd613 -->
## [0.7.0] - 第 7 阶段：`SYS_READ` + 交互式用户态 shell

### 新增
- 五个新系统调用：`SYS_READ`（5，`read(fd, buf, len)`，从键盘环形缓冲区读取）、`SYS_UPTIME`（6，启动以来的 PIT 节拍数）、`SYS_MEMINFO`（7，`meminfo(*pmm_pages, *heap_bytes, *nprocs)`）、`SYS_PS`（8，把进程表输出到 VGA）、`SYS_KILL`（9，`kill(pid)`）。
- `kernel/keyboard.c`/`.h`：`keyboard_getchar_nowait()`，非阻塞读取环形缓冲区（为空时返回 -1），供 `sys_read` 的轮询循环使用。
- `kernel/syscall.c`：`sys_read(fd=0, buf, len)` 轮询 `keyboard_getchar_nowait()`，两次尝试之间调用 `scheduler_sleep_current(1)`（因此不会饿死其他进程），把每个字符回显到 VGA，并通过递减写入下标处理退格而不缓存它。
- `kernel/memory/heap.c`/`.h`：`heap_free_bytes()`，累加空闲块大小而不输出 `heap_dump()` 的 VGA 内容，供 `SYS_MEMINFO` 使用。
- `user/shell.c`：第一个交互式 shell。通过 `SYS_READ` 读一行，分发到 `help`、`uname`、`fetch`（带操作系统/架构/运行时间/PMM 空闲/堆空闲/运行进程数的 ASCII 横幅）、`ps`、`mem`、`echo <text>`、`kill <pid>`、`clear`、`exit`。自带手写的 `sh_strlen`/`sh_strcmp`/`sh_strncmp`/`sh_uitoa`（无 libc）。
- `tools/Makefile`、`user/Makefile`：构建并打包 `shell.elf`。

### 变更
- `kernel/keyboard.c`：IRQ1 处理程序不再直接把字符回显到 VGA（从 `keyboard_callback` 删除 `vga_putchar(c)`）；回显现在是 `sys_read` 的职责，因为硬件层的盲目回显会与系统调用层的回显重复。
- `kernel/process.c`：`process_exit()` 现在把进程设回 `PROCESS_UNUSED`（释放其表槽位供复用），而不是调度器从不回收的 `PROCESS_ZOMBIE`。
- `kernel/main.c`：删除第 3 阶段的 `heartbeat_task`/`heap_watch_task` 后台内核调试任务，`kmain` 现在 `exec()` `shell` 而不是 `init`/`spintest`；启动时 shell 独占 VGA/键盘。
- `user/init.c`：简化为 `SYS_WRITE` + `SYS_EXIT`（此前无限循环调用 `SYS_YIELD`）。

<!-- entry-sha256: 526359e0cf1ca11a -->
## [0.6.0] - 第 6 阶段：系统调用返回值 + IRQ0 抢占

### 新增
- `kernel/timer.c`：PIT IRQ0 处理程序现在强制执行抢占时间片：在 `scheduler_tick()` 之后，如果当前运行的进程已占用 CPU `PREEMPT_TICKS`（100 Hz 下 10 节拍 = 100 ms），就代它调用 `scheduler_yield()`，因此从不调用 `yield`/`sleep` 的进程不再独占 CPU。
- `user/spintest.c`：新的用户态测试程序，一个从不让出的紧凑忙循环（每 5,000,000 次迭代打印 "spintest: still spinning"），专门用于检验新的抢占路径。
- 当存在 ramfs 模块时，`kmain` 现在 `exec()` `init` 和 `spintest` 两者。
- `tools/Makefile`、`user/Makefile`：构建 `spintest.elf` 并与 `init.elf` 一起打包进 ramfs 映像。

### 修复
- `kernel/isr.asm`：`isr128` 现在在 `popa` 之前把系统调用返回值写入 `pusha` 帧中保存的 `eax` 槽，使 ring 3 程序在 `int 0x80` 之后确实能在 `eax` 中得到系统调用结果；这在 v0.4.0 中实现过一次，后在 v0.5.0 中被回退。
- `user/init.c`：`sys_write`/`sys_yield` 的内联 `int $0x80` 块增加 `"=a"`/`"0"` 输出/输入约束，使 GCC 不再假定系统调用前后 `eax` 不变（否则 `-O2` 可能为下一个系统调用复用过时的 `eax` 值，而不是重新装载系统调用号）。

<!-- entry-sha256: 851c48f080720cc6 -->
## [0.5.0] - 第 5 阶段：ramfs + ELF32 加载器 + `exec()`

### 新增
- `kernel/multiboot2.h`：最小的 Multiboot2 信息解析器（`multiboot2_find_module()`），遍历 MBI 中 8 字节对齐的标签列表寻找类型 3（模块）标签，若 GRUB 加载了模块则返回其物理起止地址。
- `kernel/ramfs.c`/`ramfs.h`：基于 GRUB 模块的扁平只读 ramfs：`ramfs_init(data, size)` 读取一个 `uint32_t` 条目数，后跟 `ramfs_entry_t` 数组（32 字节名称 + 偏移 + 大小），`ramfs_find(name)` 用手写的 `strcmp`（无 libc）做线性扫描。
- `kernel/elf.c`/`elf.h`：最小的 ELF32 加载器（`elf_load(cr3, elf_data, &entry_point)`）。校验 ELF 魔数、类别（32 位）、字节序（小端）、类型（`ET_EXEC`）和机器（`EM_386`）；遍历 `PT_LOAD` 程序头，为 `[vaddr, vaddr+memsz)` 覆盖的每一页分配并清零一个物理页，通过 `vmm_map_user_page` 映射进目标进程页目录，并把 `p_filesz` 字节文件数据复制到映射页中（由于目标 CR3 尚未激活，每个目标地址经新的 `vmm_get_phys_from_dir()` 解析）。
- `kernel/exec.c`/`exec.h`：`exec(name)` 把 ramfs 查找、ELF 加载和进程创建串起来：在 ramfs 中找到文件，创建新页目录，把 ELF 加载进去，在 `0x02000000` 映射 8 KB（`USER_STACK_PAGES` = 2）用户栈，并用 `scheduler_spawn_user` 启动。
- `tools/make_ramfs.py`：从命令行上的 `name=path` 参数构建 ramfs 映像（`num_entries` 头 + 固定大小条目表 + 拼接的文件数据）。
- `user/Makefile`、`user/link.ld`、`user/init.c`：第一个用户态程序。以 `-nostdlib` 静态链接在 `0x01000000`，通过内联 `int $0x80` 直接调用 `SYS_WRITE`/`SYS_YIELD`，在 `sys_yield()` 循环中打印 `"init: hello from userland!\n"`。
- `tools/Makefile`：新增 `user` 目标经 `user/Makefile` 构建 `user/init.c`；一条 `$(RAMFS_IMG)` 规则对构建出的 `init.elf` 运行 `make_ramfs.py`，ISO 规则现在把 `ramfs.img` 与内核一起复制，并在 `tools/grub.cfg` 中用 `module2` 注册（默认和串口调试两个 GRUB 条目）。

### 变更
- `kernel/main.c`：删除第 3b/4 阶段内嵌的 ring 3 测试代码块（`user_blob`、`spawn_user_test`）和未使用的 `test_heap()` 辅助函数；`kmain` 现在查找 GRUB 模块，若存在则对其调用 `ramfs_init()` 并 `exec("init")`。缺少模块不是致命错误：内核记录日志后在没有用户进程的情况下继续。
- `kernel/isr.asm`：`isr128` 不再在 `popa` 之前把系统调用返回值写入保存的 `eax` 槽；ring 3 程序在 `int 0x80` 之后拿回的是自己原来的 `eax`，而不是系统调用结果。（例如 `SYS_GETPID` 的返回值在此改动后在用户态不再可见；目前没有调用方依赖它。）

<!-- entry-sha256: 0ac8f8c29783e14b -->
## [0.4.0] - 第 3b + 第 4 阶段：上下文切换、异常处理程序、ring 3 用户态、系统调用

本条目中的两个阶段里，项目自身的版本横幅一直停在 `v0.4.0`：第 4 阶段没有单独升版本号就发布了（下面的差异合并记录，而不是拆出一个项目从未实际使用过的虚构中间版本）。

### 新增
- `CLAUDE.md`：项目验证规则的第一版（绝不自动启动 QEMU，不做长时间 sleep，总是给出确切命令让用户手动运行）。
- `kernel/tss.c`/`tss.h`：任务状态段（`tss_entry_t`，完整的 26 字段 x86 TSS 布局）：`tss_init()` 清零并设置 `ss0`/`esp0`（ring 3 → ring 0 转换时 CPU 装载的 ring 0 栈）以及 ring 3 段值；`tss_set_stack()` 在每次上下文切换前按进程更新 `ss0`/`esp0`；新的 GDT 条目（`GDT_TSS`，选择子 `0x28`）在 `gdt_init()` 中用 `ltr` 装载。
- `kernel/usermode.asm`/`usermode.h`：`jump_to_usermode(entry, user_esp)` 构造指向 ring 3 选择子（`CS=0x1B`，`SS/DS/ES/FS/GS=0x23`）的 5 字 `iret` 帧（`ss`、`esp`、强制置 `IF` 的 `eflags`、`cs`、`eip`），执行 `iret` 降到 ring 3。不返回。
- `kernel/syscall.c`/`syscall.h`：系统调用分发器（`syscall_handler(num, arg1, arg2, arg3)`），四个系统调用：`SYS_WRITE`（只写 VGA，还没有真正的 fd 表）、`SYS_EXIT`（退出并让出，从不返回）、`SYS_YIELD`、`SYS_GETPID`。未知系统调用号打印警告并返回 `-1`。
- `kernel/idt.c`/`kernel/isr.asm`：完整的 256 条目 IDT（此前 48 条），通过一对 `ISR_NOERRCODE`/`ISR_ERRCODE` NASM 宏生成 `isr0`-`isr31` 处理向量 0-31 的 CPU 异常，共享的 `isr_exc_common` 桩调用 C 中新的 `exception_handler(int_no, err_code, eip)`，它打印异常名称（32 条名称表）、EIP、错误码，对 `#PF` 还打印 `CR2` 和解码后的缺页标志（保护/写/用户），然后停机。系统调用门（`isr128`，向量 `0x80`）以 DPL=3 安装，使 ring 3 可以直接用 `int 0x80` 调用；它把 `eax`/`ebx`/`ecx`/`edx` 复制为 `syscall_handler` 的 cdecl 调用参数，并在 `iret` 前用 `popa` 恢复寄存器。
- `kernel/serial.c`/`serial.h`：COM1（`0x3F8`）驱动（`serial_init`、`serial_putchar`），把所有 VGA 输出镜像到串口供 `-serial stdio` 捕获；`vga_putchar()` 现在对每个字符也调用 `serial_putchar()`（包括 `\n` 上自动的 `\r`）。
- `kernel/memory/vmm.c`/`vmm.h`：`vmm_create_directory()` 分配新页目录（必须在前 8 MB 内），把两个内核页表项（0-8 MB 恒等映射）克隆进去，其余清零；`vmm_map_user_page(pd_phys, virt, phys)` 通过恒等映射的物理地址遍历任意（非活动）目录，以用户+可写标志映射一页；`vmm_get_kernel_directory()`、`vmm_switch_directory()`。
- `kernel/process.c`/`process.h`：增加 `cr3`、`user_stack`、`user_esp` 字段；`process_spawn()` 现在为每个进程创建私有页目录（创建失败时回退到内核目录）；新的 `process_spawn_user()` 构建一个进程，其 `arg` 字段保存 ring 3 入口 EIP，`user_esp` 保存 ring 3 栈指针。
- `kernel/scheduler.c`/`scheduler.h`：`scheduler_spawn_user()` 用 `user_task_bootstrap` 跳板封装 `process_spawn_user`，该跳板更新 TSS（`tss_set_stack`）并调用 `jump_to_usermode`。`scheduler_run_once()` 现在在切换进任何进程（内核或用户）之前也调用 `tss_set_stack()`，使之后的 `int 0x80`/异常返回到正确的内核栈。
- `kernel/context_switch.asm`：`context_switch()` 增加第三个参数 `new_cr3`：非零时在保存旧栈和切换到新栈之间装入 `CR3`，使每个进程在上下文切换后有自己的地址空间。
- `kernel/main.c`：新增内嵌的 ring 3 测试程序（`user_blob`，原始 x86 机器码，执行 `SYS_WRITE`、`SYS_GETPID`，然后 `SYS_YIELD` 循环）和 `spawn_user_test()`，后者创建隔离页目录，映射代码页和栈页，并用 `scheduler_spawn_user` 启动。
- `tools/Makefile`：加入 `kernel/{serial,syscall,tss}.c` 和 `kernel/usermode.asm`；把 `grub-mkrescue` 换成 `grub2-mkrescue`。

`isr128` 的返回路径还在 `popa` 之前把 `syscall_handler` 的结果写入保存的 `pusha` 帧的 `eax` 槽，使 ring 3 在 `int 0x80` 之后在 `eax` 中收到系统调用返回值（这在 v0.5.0 中被撤销，见该条目）。

<!-- entry-sha256: 6e16088de8d9fef6 -->
## [0.3.0] - 第 3a 阶段：协作式调度器

### 新增
- `kernel/process.c`/`process.h`：固定大小的进程表（`PROCESS_MAX` = 16），每个进程有自己的 4 KB 内核栈（`process_stacks[PROCESS_MAX][PROCESS_STACK_SIZE]`）。`process_spawn()` 通过 `build_initial_stack()` 构造初始栈帧（压入引导入口点外加四个清零的被调用者保存槽，使 `context_switch` 首次运行时的 `pop` 正确落位），分配名称（`copy_name`，默认 `"kernel-task"`）、单调递增的 PID 和 `PROCESS_READY` 状态。状态：`UNUSED`/`READY`/`RUNNING`/`SLEEPING`/`ZOMBIE`。`process_sleep`/`process_wake_sleepers`（基于节拍）、`process_exit`（标记 `ZOMBIE`，尚不回收）、`process_dump()` 输出 PID/状态/运行次数/ESP/名称表。
- `kernel/scheduler.c`/`scheduler.h`：建立在 `process.c` 上的协作式轮转调度器。`scheduler_spawn()` 用 `scheduler_task_bootstrap` 跳板封装 `process_spawn`，该跳板调用任务入口点，任务返回后执行 `process_exit` 和 `scheduler_yield()`。`scheduler_run_once()` 从上次运行下标之后扫描进程表，切换到找到的第一个 `READY` 进程；`scheduler_yield()`/`scheduler_sleep_current(ticks)` 让运行中的任务自愿让出 CPU。`scheduler_tick()`（从 PIT IRQ 调用）唤醒到期的睡眠进程。
- `kernel/context_switch.asm`：`context_switch(uint32_t *old_esp, uint32_t new_esp)`：把 `ebp`/`ebx`/`esi`/`edi` 保存到当前栈，把 `esp` 存入 `*old_esp`，把 `esp` 切换到 `new_esp`，恢复这四个寄存器后返回（此时在新栈上）。
- `kernel/timer.c`：PIT IRQ0 回调现在每个节拍也调用 `scheduler_tick(ticks)`。
- `kernel/main.c`：用 `scheduler_spawn` 启动两个内核任务：`heartbeat_task`（每 100 节拍打印一次心跳计数）和 `heap_watch_task`（每 250 节拍转储堆），主循环现在在每次 `hlt` 之前调用 `scheduler_run_once()`，而不只是停机。
- `tools/docker_build.sh`、`tools/run_qemu.sh`：新的辅助脚本，封装 Docker 交叉编译镜像（`randomdude/gcc-cross-i686-elf`）和 QEMU 调用，取代 `tools/setup_env.sh` 中的手动说明。
- `tools/Makefile`：交叉编译器从 `x86_64-elf-gcc`/`-ld` 换成 `i686-elf-gcc`/`-ld`；把 `kernel/context_switch.asm` 加入 `ASM_SRCS`，把 `kernel/{process,scheduler}.c` 加入 `C_SRCS`。

### 修复
- `kernel/memory/heap.c`：`kmalloc()` 的堆扩展路径现在把新增区域追加到现有空闲块链表（走到尾部，若尾部空闲则合并），而不是用只覆盖最后一页的块覆写 `heap_start_ptr`；v0.2.0 的行为实际上泄漏了第一次扩展之前分配的所有页。
- `kernel/memory/pmm.c`：`pmm_init()` 中为内核映像标记已用的区域从 `0x100000` 起的 `0x10000`（64 KB）增大到 `0x300000`（3 MB）字节，因为进程栈和其他静态放置的结构现在需要保留更多低端内存。
- `boot/boot.asm`：`MB2_CHECKSUM` 现在按 `0x100000000 - (...)` 计算，而不是直接取负，避免依赖 NASM 对无符号 32 位字段中负立即数的处理。
- `boot/linker.ld`：`.multiboot2` 节加上 `ALIGN(8)`，其头部用 `KEEP(...)` 包裹，使链接器不会因未被引用而回收它。

<!-- entry-sha256: ee60a2fcf36cef4d -->
## [0.2.0] - 第 2 阶段：PMM、VMM、内核堆

### 新增
- `kernel/memory/pmm.c`/`pmm.h`：基于位图的物理内存管理器。固定位图位于 `0x202000`（紧接 IDT 之后），最多跟踪 8192 页（32 MB）；`pmm_init(mem_upper)` 默认全部标记已用，释放 1 MB 以上的高端内存，然后重新把内核映像（`0x100000`，64 KB）、IDT 区域（`0x200000`，12 KB）和低端内存（`0x0F0000`，64 KB）标记为已用。`pmm_alloc_page`/`pmm_free_page`/`pmm_mark_used`/`pmm_mark_free`/`pmm_free_pages`/`pmm_total_pages`/`pmm_dump`。
- `kernel/memory/vmm.c`/`vmm.h`：虚拟内存管理器，页目录位于固定物理地址 `0x10A000`，页表从 `0x10B000` 开始。`vmm_init()` 恒等映射前 8 MB（两个页表 `pt0`/`pt1`），设置 `CR3` 和 `CR0.PG` 位开启分页。`vmm_map_page`/`vmm_unmap_page`/`vmm_get_phys`/`vmm_dump`；尚未映射的目录项所需页表按需从指向保留区域 `PAGE_TABLE_START`-`PAGE_TABLE_END` 的递增指针（`pt_next`）分配。
- `kernel/memory/heap.c`/`heap.h`：内核堆（`kmalloc`/`kfree`），从 `0x400000`（4 MB）开始，经 `heap_expand()`（从 PMM 分配物理页并通过 VMM 映射）增长到最多 `0x800000`（8 MB）。块是 `block_header_t` 的双向链表（魔数 `MAGIC_FREE`/`MAGIC_USED`、大小、next/prev），首次适配分配并分裂块，`kfree` 时合并相邻空闲块，`heap_dump()` 输出空闲/已用字节数。（此时的一个已知问题：当没有合适空闲块而增长堆时，会重建一个只覆盖新增页的单一块，而不是追加到现有空闲链表；在 v0.3.0 中修复。）
- `kernel/main.c`：新增 `test_heap()` 辅助函数演练 `kmalloc`/`kfree`/`heap_dump`（分配 64/128/256 字节块，释放中间那个，重新分配，再释放其余），在启动序列中接入 PMM → VMM → 堆初始化并各自输出 `OK`/转储，更新第 2 阶段状态横幅。本次提交中正常启动路径并未调用 `test_heap()` 本身。
- `tools/Makefile`：把 `kernel/memory/{pmm,vmm,heap}.c` 加入 `C_SRCS`，并在 `dirs` 中创建 `build/kernel/memory/`。

<!-- entry-sha256: 8a68b95f099faf9f -->
## [0.1.0] - 第 1 阶段：GDT、IDT、PIC、PIT、PS/2 键盘

### 新增
- `kernel/gdt.c`/`gdt.h`：5 条目 GDT（空、内核代码、内核数据、用户代码、用户数据；ring 3 条目已定义但尚无代码路径使用），用 `gdt_set_entry()` 构建，通过新的 `kernel/gdt_flush.asm` 装载（`lgdt` + 重装段寄存器 + 远跳转重装 `CS`）。
- `kernel/idt.c`/`idt.h`、`kernel/isr.asm`：48 条目 IDT 放在固定物理地址 `0x200000`，`idt_flush`（`lidt`），打印 `*** EXCEPTION N ***` 并停机的通用 `isr_handler()`，`irq_handler()` 分发表（`idt_register_handler`），在调用注册回调前发送 PIC EOI（`0x20`，从片再加 `0xA0`），以及手写汇编的 `irq0`/`irq1` 桩（`pusha`/`call irq_handler`/`popa`/`iret`）。
- `kernel/pic.c`/`pic.h`：8259 PIC 驱动：`pic_init()` 把 IRQ0-7 重映射到中断向量 32-39，IRQ8-15 到 40-47（带 `io_wait()` 延时的 ICW1-ICW4 序列），外加 `pic_mask_irq`/`pic_unmask_irq`。
- `kernel/timer.c`/`timer.h`：可配置频率（`kmain` 中为 100 Hz）的 PIT 驱动，使用通道 0（`0x40`）/命令端口（`0x43`），注册为 IRQ0 处理程序；`timer_get_ticks()` 和忙等 `hlt` 的 `timer_sleep(ms)`。
- `kernel/keyboard.c`/`keyboard.h`：PS/2 键盘驱动：128 条目的美式布局扫描码表、由 IRQ1 处理程序（`keyboard_callback`，端口 `0x60`）填充的 256 字节环形缓冲区、`keyboard_getchar()`（在 `hlt` 上阻塞直到缓冲到按键）和 `keyboard_haschar()`。收到的每个字符也直接回显给 `vga_putchar`。
- `kernel/main.c`：`kmain` 现在依次运行 GDT → PIC（起初 16 个 IRQ 全部屏蔽）→ IDT → PIT（100 Hz）→ 键盘初始化，然后 `sti`，每一步打印 `OK`/`FALHOU` 状态行（`print_tag`/`print_ok`），取代第 0 阶段的输出。
- `tools/Makefile`：为五个新文件扩展 `CFLAGS`/`ASM_SRCS`/`C_SRCS`；第 0 阶段的 `debug`/GDB 目标和 `-nostdinc` 标志在本次被去掉。

### 修复
- 无：这是初始启动骨架之后的第一个阶段，还没有可回归的东西。

注：一个多余的 `kernel/main.c.save` 编辑器备份（会话中途意外复制的 `main.c`，带几处 `#include` 笔误，例如写成 `#include "timer.c"` 而不是 `timer.h`）随本阶段一起提交，并一直留在源码树中，直到在 v0.20.1 中移除。

<!-- entry-sha256: 3a47bd382c94f48d -->
## [0.0.1] - 第 0 阶段：启动 + VGA 驱动

初始提交。该标签处源码树的状态：

### 新增
- `boot/boot.asm`：Multiboot2 头（`mb2_header`，魔数 `0xE85250D6`，i386 架构标签，按负和计算的校验和，一个必需的结束标签）和 `_start`，后者关中断，设置 16 KB 的 `.bss` 栈（`stack_bottom`/`stack_top`），压入 GRUB 留在 `eax`/`ebx` 中的 Multiboot 魔数/信息指针，然后调用 `kmain`。
- `boot/linker.ld`：把内核链接在 `0x100000`（1 MB，GRUB 加载处），依次为 `.multiboot2`、`.text`、`.rodata`、`.data`、`.bss` 节，丢弃 `.comment`/`.note*`/`.eh_frame*`。
- `kernel/drivers/vga.c`/`vga.h`：直接写 `0xB8000` 的 VGA 文本模式 80x25 驱动。`vga_init`/`vga_clear`/`vga_set_color`/`vga_set_cursor`/`vga_putchar`/`vga_puts`/`vga_puthex`/`vga_putdec`；`vga_putchar` 处理 `\n`/`\r`/`\t`/`\b`，超过第 25 行时经 `vga_scroll` 把缓冲区上滚一行，并通过 I/O 端口 `0x3D4`/`0x3D5` 移动硬件光标。
- `kernel/main.c`：`kmain(multiboot_magic, multiboot_info_addr)` 初始化 VGA，打印 ASCII "NullOS" 横幅和一行 "Fase 0" 状态，校验 Multiboot2 魔数（`0x36d76289`），不匹配时打印错误消息并停机，打印内核加载地址并确认 VGA 已启用，然后在 `cli`/`hlt` 循环中挂起（还没有调度器）。
- `tools/Makefile`：用 `x86_64-elf-gcc`/`x86_64-elf-ld`/`nasm` 交叉编译（`-m32 -std=c99 -ffreestanding -fno-stack-protector -fno-builtin -nostdlib -nostdinc -O2 -Wall -Wextra`），用自定义 `linker.ld` 链接，并用 `grub-mkrescue` 打包可启动 ISO。目标：`all`、`run`（带串口 stdio 的 QEMU，不重启/关机）、`debug`（QEMU + 在 `kmain` 处附加 GDB）、`clean`。
- `tools/grub.cfg`、`tools/setup_env.sh`：GRUB 菜单条目和说明交叉编译器安装方式的辅助脚本。
- `docs/setup.md`：构建/工具链安装说明。
- `README.md`：项目简介（"an experimental operating system built entirely with AI assistance"）、阶段路线图表（0 完成，1–9 计划中）和文本架构图（`User Applications` / `Core Apps + GUI` / `libnull` / `System Services` / `NullKernel` / `Hardware`）。

此时所有源码注释、启动消息和 README 都是葡萄牙语或葡英混杂（只用英文的规则到 v0.10.1 才引入）。
