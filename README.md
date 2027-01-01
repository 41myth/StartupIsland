# Startup Island · 开机灵动岛

登录 Windows 后，屏幕顶部的小窗会告诉你桌面、网络和自启动应用是否已就绪。所有检查通过时，小窗收成 **All set** 胶囊。等对勾画完，移动鼠标即可关闭。如果等到超时，窗口会标出还没就绪的项目。

**Windows 11 x64** · [下载 v1.0 程序包](https://github.com/41myth/StartupIsland/releases/download/v1.0/StartupIsland-1.0-Win64.zip) · [版本说明与校验值](https://github.com/41myth/StartupIsland/releases/tag/v1.0) · [完整使用说明](使用说明.txt)

## 第一次使用

1. 解压下载包，打开 `StartupIsland` 文件夹，双击 `StartupIsland.exe`。普通用户权限即可运行。
2. 点击「预览动画」熟悉界面。预览使用示例数据，不会更改登录自启设置。
3. 勾选你希望等待的应用，点击「现在检测」。如果总在等待某个应用，先确认它会随登录启动，或取消勾选。
4. 确认结果符合预期后，点击「开启登录自启」，再点「保存并关闭」。以后可以在开始菜单搜索 **Startup Island** 修改设置或关闭自启。

检测期间可以按 `Esc` 跳过。窗口支持鼠标点击穿透，退出后没有常驻进程。

## 怎样判断已就绪

| 检查项 | 通过条件 |
| --- | --- |
| Windows 桌面 | 桌面外壳与任务栏窗口都已出现 |
| 网络 | 已启用的网卡具有 IPv4 或 IPv6 默认路由，不访问外部网站 |
| 系统负载 | 默认要求 CPU 使用率不超过 35%、磁盘忙碌度不超过 40%，连续保持 3 秒 |
| 自定义项目 | 指定进程已出现、服务已运行，或指定的本机 TCP 端口已开始监听 |

默认最多等待 60 秒，从登录后开始检测时计时。程序只查看所选应用的状态，不负责启动或关闭它们。网络检查通过也不能保证某个网站可访问。

点击「配置和记录」可打开 `%LOCALAPPDATA%\StartupIsland`。该目录保存配置与最近的检测结果。缩放、超时、低负载阈值和自定义检查项的写法见[使用说明](使用说明.txt)。

## 从源码构建

在 Windows 上将 Zig 0.13.0 加入 `PATH`，从仓库根目录运行以下命令。构建成功后会在根目录生成 `StartupIsland.exe`。

```powershell
.\src\build.cmd
```

运行 `StartupIsland.exe` 打开设置。使用 `--demo` 预览动画，`--check` 进行手动检测，`--login` 进行登录检测。

## 运行测试

在 Visual Studio 的 x64 开发人员命令提示符中，从仓库根目录执行以下命令。测试使用模拟数据，覆盖状态变化、配置读写、超时、鼠标触发及中英文界面布局。

```bat
cl /nologo /utf-8 /std:c++17 /EHsc /Fe:StartupIsland-tests.exe src\tests.cpp
StartupIsland-tests.exe
```

第三方组件的许可文本保存在 [src/licenses](src/licenses)。
