# Grand Theft A+：XDU

<img src="docs/icon.png" alt="Grand Theft A+：XDU 项目图标" width="128">

## 游戏介绍

《Grand Theft A+：XDU》（侠盗绩点手）是一款以西安电子科技大学校园为舞台的第一人称校园动作游戏。玩家可以在校园中骑自行车、探索地图、收集补给与武器，与补考小电、查寝督察、教务处保安和摸鱼学长战斗，并在最终章迎战 Boss 西老电。

游戏使用 Unreal Engine 4.27 制作，包含校园地图、武器与战斗、敌人 AI、任务章节、Boss 战、结算与设置、HUD 和地图等完整玩法。玩家通过收集学分金币提升 GPA，挂科后可以复活或重试关卡。

本项目原创代码、文档和原创美术资产采用 Apache-2.0 协议；第三方素材及其授权信息见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。

## 游戏截图

![标题界面](docs/screenshots/title.png)

![游戏 HUD 与雷达](docs/screenshots/hud-radar.png)

![第一人称瞄准](docs/screenshots/first-person-aim.png)

![最终章 Boss 登场](docs/screenshots/boss-entrance.png)

## 下载及运行方法

Windows 64 位可执行版本通过 GitHub Releases 发布，当前版本为 `v1.0.0`：

1. 打开 [Releases](https://github.com/Qsber/Grand-Theft-APlus-XDU/releases) 页面，下载 `GrandTheftAPlus-XDU-v1.0.0-Windows-x64.zip`。
2. 将压缩包完整解压，进入 `GrandTheftA+` 文件夹，双击 `GrandTheftA+.exe` 启动游戏。
3. 在标题界面点击鼠标左键或按 `Enter` 开始游戏，开场动画可按 `Space` 跳过。

运行环境为 Windows 10/11 64 位及支持 DirectX 11 的显卡。压缩包已包含游戏运行所需文件，无需安装 Unreal Engine 或 Visual Studio。

如需从源码构建，请先安装 Git LFS 并拉取仓库：

```bash
git lfs install
git clone https://github.com/Qsber/Grand-Theft-APlus-XDU.git
```

## 基本操作说明

| 操作 | 按键 |
| --- | --- |
| 移动 / 奔跑 | `WASD` 或方向键 / `Shift` |
| 旋转视角 | 移动鼠标，滚轮缩放镜头 |
| 跳跃 / 跳过开场动画 / 飞行上升 | `Space` |
| 开火 / 拳脚连击 | 鼠标左键或 `J` |
| 第一人称瞄准 | 持枪时按住鼠标右键 |
| 换弹 | `R` |
| 切换武器 | `1`–`5`、`C` 或 `B` 打开武器轮盘 |
| 斩杀 | 敌人血量低于 50 时按 `Q` |
| 上/下自行车 | `E` |
| 打开/关闭校园地图 | `M` |
| 快速传送 | `F1`–`F4` |
| 飞行 / 停止飞行 | `V` / 退出时注意落地高度 |
| 暂停与设置 | `Esc` |

## 开发环境

- Unreal Engine 4.27
- Visual Studio 2019（C++ 工具链）
- Windows 10/11 x64
- AirSim 插件（已包含在 `Plugins/AirSim`）
- Git 与 Git LFS

源码工程文件为 `XidianCampusAirSim.uproject`，游戏地图为 `/Game/Maps/Campus_Game`。在 Windows 上安装 UE4.27 与 Visual Studio C++ 工具链后，可右键 `.uproject` 生成工程文件，编译 `XidianCampusAirSimEditor`，再使用 Unreal Editor 的打包功能生成 Windows 64 位版本。

校园场景的 Blender 源模型同时维护在 [Xidian-Campus](https://github.com/Qsber/Xidian-Campus) 仓库中。

## 如何参与开源共建

- 欢迎通过 [Issues](https://github.com/Qsber/Grand-Theft-APlus-XDU/issues) 报告问题、提出玩法建议或认领任务。
- 欢迎在 [Discussions](https://github.com/Qsber/Grand-Theft-APlus-XDU/discussions) 分享截图、玩法思路和开发经验。
- 参与开发请先 Fork 仓库，从 `main` 创建分支，完成修改后提交 Pull Request；`main` 分支受到保护。
- 提交内容不得包含密钥、个人隐私、未经授权的第三方素材、UE4 缓存、临时文件或编译中间产物。
- 提交代码或素材即表示你确认拥有相应权利，并同意按本项目的开源协议贡献。
