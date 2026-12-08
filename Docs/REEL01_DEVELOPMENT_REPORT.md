# Reel 01 — 生日惊喜 · 开发与测试报告（Vertical Slice）

日期：2026-11-18　引擎：UE 5.6.1（`D:\UE_5.6`）　编译器：VS2022 MSVC 14.44 / Windows SDK 10.0.26100

## A. 项目入口
| 项 | 内容 |
|---|---|
| 工程 | `D:\Heritage\HeritageBlockout_01_AI_Work\HeritageBlockout_01.uproject` |
| 地图 | `/Game/Reel01/Maps/L_Reel01_Foyer`（编辑器启动地图；GameMode = `ReelGameMode`） |
| 启动 | 编辑器中 Play（PIE）。也可用 `-game` 独立运行 |
| 需要重新编译 | **需要。** 先关闭编辑器，再运行 `Tools/build_main_after_closing_editor.bat` |
| 测试状态 | 全流程自动化测试 64 项全部通过（无渲染、真实渲染、模拟 PIE 出生点三种方式）。测试在沙箱副本 `Saved/ReelSandbox` 中进行，使用的是同一份 `Source` 和同一张地图 |

**阻塞点（需要你操作）**：开发时你的 UE 编辑器（PID 744）一直打开着 AI_Work 工程，Live Coding 会阻止编译，DLL 也被占用。我请求正常关闭编辑器的操作没有获得权限，所以没有关闭它。主工程 `Binaries` 中仍然是上一版 DLL，必须按上表重新编译一次。

## B. 功能完成表
| # | 功能 | 状态 |
|---|---|---|
| 1 | UE 5.6.1 + VS2022 编译 | 已实现并测试（沙箱编译成功；主工程待你关闭编辑器后编译） |
| 2 | `L_Reel01_Foyer` 可启动、无黑屏、出生在玄关内（含 PIE 出生点修复） | 已实现并测试（渲染截图 + 模拟 PlayerStartPIE） |
| 3 | 睁眼开场（黑屏 → 眨眼 → 上下眼睑打开） | 已实现并测试（截图） |
| 4 | 正确故事与 Alisa 原文委托信（删除“别告诉 Alisa”等原创情节） | 已实现并测试（截图核对全文） |
| 5 | 任务系统：未完成 □ / 完成绿色勾选，按顺序推进 | 已实现并测试 |
| 6 | 长按 Tab 侦查摄影机，黄色高亮，E 扫描胶卷 → 线索 + Reel 01 进 Archive | 已实现并测试 |
| 7 | Archive 胶片界面：中间当前帧、两侧露出相邻帧、齿孔、编号、箭头点击 + A/D/方向键 | 已实现并测试（虚拟鼠标点击箭头） |
| 8 | 五帧为真实场景画面（SceneCapture，固定略倾斜的旧摄影机视角） | 已实现并测试（截图） |
| 9 | 第四帧初始损坏（噪点、撕裂）+“按 E 进入缺失帧” | 已实现并测试 |
| 10 | 冻结历史：黑白 + 胶片边框，父亲 / 女儿 / 儿子 / 钥匙 / 蛋糕 / 花 / 敞口瓷壶 / 关闭的门 | 已实现并测试 |
| 11 | 扫描钥匙、扫描瓷壶（原文线索）→ F 拿钥匙 → F 开门 → F 放入瓷壶，严格顺序与对准判定 | 已实现并测试（含反向测试） |
| 12 | 行为映射为父亲：玩家拿起钥匙时父亲“交出”动作，放入瓷壶后父亲出现在鞋柜前持壶盖、女儿递花给弟弟，并定格 | 已实现并测试（截图） |
| 13 | 第四帧碎片拼合修复动画 | 已实现并测试（截图） |
| 14 | X 裁剪模式 + 鼠标悬停黄色框（鞋柜 + 瓷壶 + 皮鞋）+ 左键裁剪，第五帧留下空缺 | 已实现并测试（虚拟鼠标；点在区域外不会裁剪） |
| 15 | 第一人称手持“历史胶片副本”（带第五帧影像的胶片模型） | 已实现并测试（截图） |
| 16 | P 粘贴到现实鞋柜：盖好盖的瓷壶 + 父亲皮鞋，带闪烁 / 偏色故障效果 | 已实现并测试 |
| 17 | E 从瓷壶取钥匙 → E 打开客厅门（仅粘贴不能开门） | 已实现并测试 |
| 18 | 回到第五帧按 P 归还：画面恢复、覆盖消失，钥匙与门保持 | 已实现并测试 |
| 19 | “Reel 01 修复完成 / 你已经恢复了一段被时间遗忘的记忆。”+ 进入客厅 | 已实现并测试（玄关内的简化客厅） |
| 20 | 在客厅门上按 E 加载原有关卡 `L_Heritage_Livingroom_Blockout_v01` | 已实现但尚未验证（沙箱中没有复制这张地图） |
| 21 | 真实鼠标指针在 Archive 中的显示与点击（PIE） | 已实现但尚未验证（自动化测试使用虚拟鼠标坐标） |
| 22 | 人物动画 / 高质量模型 / 音效 | 暂未实现（使用几何体人物与定格姿势，符合低优先级） |

## C. 试玩指南
见 `REEL01_PLAYTEST.md`。

## D. 测试证据
- 编译：`Tools/sandbox_build.ps1` → `Result: Succeeded`（增量编译，未做 Clean Build）。
- 自动化测试（`-ReelAutoTest`）：通过真实的 `PlayerInput` 注入按键，用真实的射线检测焦点；玩家通过瞬移到可见位置来对准目标。共 64 项检查，包括：
  - 无效按键不能推进（ReadLetter 阶段按 F/P/X/CapsLock 无效）
  - 不按 Tab 时按 E 不能扫描
  - 第 1 帧按 E 不会进入历史
  - 修复前按 X 无效
  - 扫描前按 F 拿钥匙无效、在门前连续按 F 无效
  - 没有钥匙时放瓷壶无效、开门前放钥匙被拒绝
  - 在第四帧按 X 无效、在区域外点击不会裁剪
  - 对准门按 P 不会粘贴、只粘贴不能开门、在错误帧按 P 不能归还
- 日志：
  - `Saved/Reel01_AutoTest_Headless.log`（无渲染，64/64）
  - `Saved/Reel01_AutoTest_Rendered.log`（DX12 1280×720 真实渲染，64/64）
  - 模拟编辑器“从摄像机位置播放”（`-ReelSimulatePIEStart`）：64/64，玩家仍出生在 (250, 60)
- 截图（29 张，覆盖每个阶段）：`Saved/Reel01_TestShots/`，重点：
  - `00_opening_eyelids`、`03_letter_open`、`04_camera_reel_highlight`
  - `05`–`10` 五帧与缺失帧、`11`–`15` 冻结历史
  - `16`/`17` 第四帧修复、`18_crop_hover`、`19_crop_hole`、`20_holding_film_copy`
  - `23_overlay_jar_glitch`、`25_return_frame5_hole`、`27_end_card`、`28_living_room`
- **测试能力限制**：自动化测试和截图不等于真人试玩。没有验证的内容：真实鼠标手感、人走动到每个位置的路径、PIE 中的光标捕获、Esc 在 PIE 中的行为、原客厅关卡的切换。

## E. 已知问题
1. 主工程需要重新编译（见 A）。
2. 在编辑器 PIE 中，Esc 是编辑器的“停止试玩”快捷键，会直接结束试玩；独立运行时 Esc 才是“退出当前界面”。PIE 中请用 CapsLock / E 关闭界面。
3. 新增了按键 **I** 作为 Archive 的备用键，Enter 也可代替 E 确认（方案外的附加按键）。
4. 手持胶片副本显示的是整个第五帧画面，而不是只显示裁剪区域。
5. 人物是几何体拼成的定格姿势，没有动画；“父亲的行为映射”通过父亲隐去 / 在新位置定格来表现。
6. 五帧画面在开局 3 秒内拍摄，每次打开 Archive 时会再刷新 0.6 秒。在很慢的机器上首次运行时，帧画面可能短暂偏暗或材质不完整。
7. 编译时有一条 `UPlayerInput::InputKey` 弃用警告（只在自动化测试代码里，不影响运行）。
8. 帧里的人物离旧摄影机比较远，在 1280×720 下人物较小，但动作、位置和道具能够辨认。

## F. 修改文件与回退
**本轮修改（全部在 AI_Work 内）：**
- `Source/HeritageGame/Public/`：`ReelGameMode.h`、`ReelCharacter.h`、`ReelProp.h`、`SReelOverlay.h`
- `Source/HeritageGame/Private/`：`ReelGameMode.cpp`（流程 / 输入 / 任务 / Archive / 裁剪粘贴）、`ReelGameMode_Scene.cpp`（新增：场景 / 人物 / 五帧 SceneCapture）、`ReelGameMode_AutoTest.cpp`（新增：自动化测试）、`ReelCharacter.cpp`、`ReelProp.cpp`、`SReelOverlay.cpp`
- `Tools/`：`sandbox_build.ps1`、`build_main_after_closing_editor.bat`、`run_autotest_headless.bat`（新增）
- 新增文档：`REEL01_PLAYTEST.md`、`REEL01_DEVELOPMENT_REPORT.md`
- 未修改：`HeritageBlockout_01.uproject`、`Config/`、`Content/`（含 `L_Reel01_Foyer`）、全部原有 Blueprint / 客厅地图 / 扫描系统 / Archive 资源
- 测试用沙箱（可删除）：`Saved/ReelSandbox/`

**回退：** 本轮开始前的完整备份在 `Backups/Backup_v1_before_vertical_slice_20261118_082040/`（Source、Config、Tools、uproject、Content/Reel01）。把其中的 `Source` 复制回工程根目录，再重新编译即可恢复上一版。

**原始工程：** `D:\Heritage\HeritageBlockout_01` 未被修改（uproject 日期仍为 11-04，无 Source，没有比备份时间更新的文件）。

## G. 打包发布（2026-11-18）
- 产物：`Dist/Heritage_Reel01_Demo.zip`（约 459 MB，解压后约 591 MB）。Win64 Shipping 版，已去掉 .pdb 调试符号，附带 `请先阅读_README.txt`（按键与流程说明）。
- 打包命令：RunUAT BuildCookRun（Shipping，`-cook -stage -pak -iostore -compressed -prereqs`）。只烹饪 `L_Reel01_Foyer` 和 `L_Heritage_Livingroom_Blockout_v01` 两张地图。日志：`Saved/Reel01_Package.log`，结果 BUILD SUCCESSFUL。
- 配置改动：`DefaultEngine.ini` 的 GameDefaultMap 改为 `L_Reel01_Foyer`；`DefaultGame.ini` 新增 ProjectPackagingSettings。改动前的备份：`Backups/Backup_v2_before_packaging_20261118_132007/`。
- 验证：把 zip 解压到工程以外的目录后运行 `-ReelAutoTest -ReelShots`，完整流程跑通（退出码 0，最后到达结束卡片和客厅）。截图：`Saved/Reel01_PackagedShots/`。
- 未验证：在没有装 UE / VS 的电脑上首次运行（如缺少运行库，见 README 中的 vc_redist）、在客厅门上按 E 切换到原客厅关卡（地图已打进包，但没有自动测试这一步）。
