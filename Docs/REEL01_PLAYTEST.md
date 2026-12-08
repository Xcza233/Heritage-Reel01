# Reel 01 — The Birthday Surprise / 生日惊喜 · 试玩指南（v0.2）

> v0.2 是“知识锁”版本：没有任务清单，答案从第一秒就在场景里。本文件写给开发者与主持试玩的人，**包含解法**，不要发给试玩者。给试玩者的说明见 `Tools/PlayerReadme_Reel01_v02.txt`（随打包一起发出，不含解法）。

## 0. 开始之前
- 在编辑器里试玩之前，需要先关闭 UE 编辑器，再运行 `Tools/build_main_after_closing_editor.bat` 重新编译主工程（开发时编辑器一直开着，新代码只在 `Saved/ReelSandbox` 中编译）。
- 不想打开编辑器：直接运行打包版 `Dist/Heritage_Reel01_v0.2/HeritageBlockout_01.exe`。
- 开发者控制台按键已从 `~` 改为 **F10**（`~` 现在用来切换语言）。

## 1. 按键
| 按键 | 功能 |
|---|---|
| WASD / 鼠标 | 移动 / 观察 |
| 长按 Tab | 侦查摄影机；对准物品时出现对焦框，按 E 扫描 |
| E | 调查 / 交互 / 阅读 / 扫描（按住 Tab 时） |
| F | 拿起或放下可以操作的物品 |
| CapsLock（备用 I） | 打开 / 关闭 Archive |
| Archive 主页 | 1–4 或鼠标点击切换分类；W / S 上下切换；滚轮 / ↑↓ 滚动线索；Esc / CapsLock 关闭 |
| 胶卷浏览器 | A / D、← / → 或点击箭头切帧；Enter 进入该帧的冻结历史；Esc 返回胶卷列表；CapsLock 关闭整个 Archive |
| X / 鼠标左键 | 第五帧裁剪 |
| P | 粘贴历史胶片（现实中对准鞋柜）/ 归还胶片（胶卷第五帧） |
| Esc / Backspace | 关闭界面；在冻结历史中离开历史，回到胶卷浏览器 |
| H | 操作帮助 |
| ~ | 中文 / English 实时切换（会记住选择） |

**编辑器 PIE 中 Esc 会直接结束试玩**：PIE 中请用 Backspace 离开历史，用 CapsLock 关闭 Archive。打包版不受影响。

## 2. 可以验证的路线
**知识锁速通（约 30 秒）**：睁眼后转身走到鞋柜 → 对准青花瓷壶按 E 掀开壶盖（壶里露出钥匙）→ 按 F 拿起钥匙 → 对准客厅门按 E 开门。不需要读信、扫描胶卷或进入历史。

**完整探索**：
1. 鞋柜上的信（E 阅读）、旧胶卷（按住 Tab + E 扫描 → Reel 01 进入 Archive）。
2. CapsLock → 3「已收集胶卷」→ Enter 打开 Reel 01。五帧都能按 Enter 进入：
   - 第 1、2、3、5 帧：完整的冻结历史，可以走动、观察、按住 Tab 扫描物品（蛋糕、花束、钥匙、瓷壶、壶盖、皮鞋），但不能拿走或改变任何东西；人物不能被扫描。
   - 第 4 帧（缺失）：历史重构。F 从父亲手中拿起钥匙 → F 用钥匙打开客厅门 → F 把钥匙放进青花瓷壶。顺序不对时不会推进，也不会卡死；中途离开会重置，可以重来。
3. 第四帧修复后，切到第五帧按 X，鼠标移到鞋柜与瓷壶上（黄框）左键裁剪，手里拿到历史胶片副本。
4. 回到现实，对准鞋柜按 P：第五帧的瓷壶与父亲的皮鞋带着闪烁覆盖到现实中。如果你还没拿钥匙，可以在历史瓷壶上按 F 取出——仍是那唯一的一把钥匙。
5. 回到胶卷第五帧按 P 归还：覆盖消失，钥匙和已经打开的门都保留。第一次归还后出现“Reel 01 修复完成”。

## 3. 自动化测试
在沙箱（`Saved/ReelSandbox`）中运行：
- 主测试：`UnrealEditor-Cmd.exe <沙箱 uproject> /Game/Reel01/Maps/L_Reel01_Foyer -game -windowed -ResX=1280 -ResY=720 -ReelAutoTest [-ReelShots]`，日志出现 `[Reel01] AutoTest PASSED: 148 checks`。
- 重启后笔记测试：主测试之后再运行一次，把 `-ReelAutoTest` 换成 `-ReelAutoTestNotes`，出现 `PASSED: 4 checks`。
- 自动化测试使用独立的存档槽 `Reel01_AutoTest`，不会覆盖玩家的笔记。
