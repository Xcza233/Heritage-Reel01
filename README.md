# HERITAGE — Reel 01 "The Birthday Surprise" / 生日惊喜 · v0.2

第一人称记忆探索解谜原型：调查员受 Alisa 委托进入古宅，用侦查摄影机扫描线索、进入胶卷中的冻结历史、修复缺失的第四帧，并把历史裁剪、粘贴回现实。v0.2 以“知识锁”为核心：答案（瓷壶里的钥匙）从第一秒就存在，没有任务清单。

## 环境要求
| 项 | 版本 |
|---|---|
| Unreal Engine | **5.6.1**（不要升级到 5.7 / 5.8） |
| Visual Studio | 2022，安装“使用 C++ 的游戏开发”工作负载（含 MSVC v143 与 Windows 10/11 SDK） |
| Git LFS | 必须。`.uasset` / `.umap` 通过 LFS 管理 |

## 第一次打开
1. 克隆前先执行一次 `git lfs install`，然后 `git clone`。如果 `Content` 里的文件只有几百字节，说明 LFS 文件没有拉下来，执行 `git lfs pull`。
2. 编译 C++ 模块，二选一：
   - 双击 `Tools/Build_Editor.bat`。如果引擎不在默认位置，先 `set UE_ROOT=<你的 UE_5.6 目录>`。
   - 或者直接双击 `HeritageBlockout_01.uproject`，提示 “modules are missing or built with a different engine version” 时选 **Yes** 重新编译。
3. 打开工程，默认地图是 `Content/Reel01/Maps/L_Reel01_Foyer`。视口里是空的，因为整个玄关、人物和五帧胶卷都由 C++ 在开始游戏时生成。点 **Play**。

> 修改 C++ 后若编辑器仍运行旧逻辑：关闭编辑器，重新运行 `Tools/Build_Editor.bat`。UE 打开工程时不会检查源代码是否比 DLL 新。

## 操作
WASD 移动 · 鼠标观察 · 长按 Tab 侦查摄影机（对焦后 E 扫描）· E 调查 / 交互 · F 拿起 / 放下 · CapsLock Archive · X / 左键 裁剪 · P 粘贴 / 归还 · Esc / Backspace 关闭界面或离开历史 · H 帮助 · `~` 中文 / English。开发者控制台改为 **F10**。

编辑器 PIE 中 Esc 会结束试玩，请用 Backspace 和 CapsLock。

## 代码结构（`Source/HeritageGame`）
| 文件 | 作用 |
|---|---|
| `ReelGameMode.h/.cpp` | 游戏规则与状态：知识锁（瓷壶 / 钥匙 / 门）、冻结历史进出、第四帧重构、裁剪 / 粘贴 / 归还、Archive 状态与输入、存档、HUD 文本 |
| `ReelGameMode_Scene.cpp` | 运行时生成场景：玄关、客厅、人物姿势、道具、五帧胶卷布景与 SceneCapture |
| `ReelGameMode_AutoTest.cpp` | 自动化验收测试（`-ReelAutoTest`，148 项；`-ReelAutoTestNotes`，重启后笔记检查） |
| `ReelCharacter.h/.cpp` | 第一人称角色、按键绑定、焦点射线 |
| `ReelProp.h/.cpp` | 由基础形状拼装的白盒道具（显示名、线索 ID、图层、门轴、故障闪烁） |
| `ReelHUD.h/.cpp`、`SReelOverlay.h/.cpp` | Slate HUD：提示、摄影机对焦框、Archive 四分区、胶卷浏览器、笔记文本框、信、帮助、结束卡 |
| `ReelText.h/.cpp` | 中英文本（`FReelText` / `ReelLoc::T`）与存档类 `UReelSaveGame` |

新增文本请同时提供中文和英文：`ReelLoc::T(TEXT("中文"), TEXT("English"))`。

## 测试与打包
- `Tools/Run_AutoTest.bat`：窗口模式跑完整流程，最后应输出 `[Reel01] AutoTest PASSED: 148 checks`，然后是重启测试 `PASSED: 4 checks`。加 `-ReelShots` 会在 `Saved/ReelShots` 保存截图。
- `Tools/Package_Win64.bat`：打包 Windows Shipping 版到 `Packaged/`。
- 存档（笔记、语言）在 `Saved/SaveGames/Reel01.sav`（打包版在 `%LOCALAPPDATA%\HeritageBlockout_01\Saved\SaveGames`）。自动测试使用独立的 `Reel01_AutoTest` 槽位。

## 文档（`Docs/`）
- `REEL01_V02_REPORT.md`：v0.2 功能、测试结果、已知问题、下一轮试玩重点。
- `REEL01_PLAYTEST.md`：主持人试玩指南（**含解法**，不要发给试玩者）。
- `PlayerReadme_Reel01_v02.txt`：给试玩者的说明（不含解法）。
- `REEL01_DEVELOPMENT_REPORT.md`：v0.1 开发记录（历史参考）。

## 内容说明
`Content` 来自原 Heritage 白盒工程（约 920 MB），包括原有客厅关卡 `L_Heritage_Livingroom_Blockout_v01`、Heritage、OldFurniturePack_01、Vefects、StarterContent 等。Reel 01 本身只用到 `Content/Reel01` 的一张地图（场景由 C++ 生成）。在客厅门打开后连按两次 E 会切换到原有客厅关卡。

**Cigar_room 已移除**：原工程中的 `Content/Cigar_room` 疑似包含从其他游戏提取的资源，授权无法确认，因此没有放进本仓库（`.gitignore` 中也排除了它）。客厅关卡原本引用了其中 8 个模型（咖啡桌、门、地球仪、地毯、挂画、挂钟、壁灯、酒瓶），现在已替换为引擎自带的基础形状占位物，保持原有位置和尺寸，Actor 名称带 `PH_` 前缀并带有标签 `Placeholder_ReplacesCigarRoom`，方便以后换成有授权的正式模型。

**第三方资源请只在团队内部使用，不要把仓库设为公开**：OldFurniturePack_01、Vefects 等来自资源商城，Heritage/Props 下的部分模型来源也需由提供者确认授权。
