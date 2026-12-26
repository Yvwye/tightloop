# ADR-0005：M3 摸金闭环与原子存档设计

状态：已采纳（2026-12-26）

## 背景

M3 需要跑通「带入 → 搜刮 → 交火 → 撤离 → 仓库增加物品」的完整循环，并保证重启不丢档、写档不产生半截文件。项目零外部依赖，不引入数据库或第三方序列化库。

## 决策

### 1. 战局隔离与结算事务

- `MetaState`（局外仓库/经济）与 `RaidState`（战局内背包/血量/容器/撤离计时）完全分离。
- `BeginRaid` 把 `stash` 中的物品移入 `raid.backpack`，并清零 `stash`；此时立即原子写盘，记录"已带入"。
- 只有 `RaidPhase::Extracted` 时 `FinishRaid` 才把 `raid.backpack` 写回 `stash` 并累加 `rubles`；`RaidPhase::Dead` 则清空携带物、不写回、仅记录 `raids_dead`。
- 中途按 `ESC` 或 `F` 放弃战局等价于死亡（带入物资不返还），反软锁机制会在仓库无医疗包时免费配发 1 个。

### 2. 存档格式与原子替换

- 存档路径 `save/profile.json`，JSON 文本，`version: 1`。物品以稳定字符串 `id` 索引，不依赖数组下标。
- `save/SaveSystem.cpp` 使用 `AtomicWriteFile`：先写 `<path>.tmp` 并 `flush`，再 `MoveFileExA(..., MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)` 原子替换。
- 读取时校验 `version`，不匹配或损坏时拒绝覆盖原文件，避免把旧档写坏。
- `save/*.json` 已被 `.gitignore` 忽略，玩家进度不入库。

### 3. 数据驱动与热路径约束

- `config/items.json` 定义 7 种物品与 4 张加权搜刮表；`config/raid.json` 定义容器、哨兵巡逻点、撤离点与 AI 参数。
- 渲染实例列表按帧复用预留容量（`frame_instances_.assign`），HUD 文本使用程序化 5×7 位图字模 + 单次 `glDrawArrays` 批绘制，不产生每帧堆分配或额外纹理加载。
- AI 感知采用分帧轮询（每固定步最多 `perception_budget` 个哨兵做视线射线检测），其余帧沿用上次的 `has_los` 结果。

## 备选方案与否决理由

| 方案 | 否决原因 |
|---|---|
| 每帧直接改 `MetaState` 并随时写盘 | 死亡或崩溃会污染仓库，不满足战局隔离 |
| 二进制存档 | 版本迁移与调试成本高，M3 数据量很小 |
| 引入 sqlite / nlohmann::json | 违背零外部依赖的启动策略 |
| 每帧用 `DrawText` 逐字符提交 draw call | 文字一多就突破 draw call 预算，改为单批顶点缓冲 |

## 验证方式

- `tightloop_test.exe`（`tests/test_m3.cpp`）：覆盖网格放置/旋转/堆叠、加权搜刮表、原子写盘读回、完整撤离与死亡分支、重启读档一致性。
- `tightloop.exe --bench`：600 帧自动基准，对比 `benchmarks/baseline_M2.csv` 与 `baseline_M3.csv`。
