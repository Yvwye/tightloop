# 编码与协作规范（CODING_RULES）

本文件是人与 AI 协作的"宪法"。每轮与 Codex / GPT 对话前先读本文件与 `ARCHITECTURE.md`、`PERF_BUDGET.md`；每轮结束必须更新 `docs/CHANGELOG.md`。

---

## 1. 目录与命名

- 目录全小写，模块名与 `ARCHITECTURE.md` 一致：`platform/ core/ memory/ ecs/ input/ render/ resource/ physics/ audio/ task/ profile/ save/ gameplay/`。
- 文件名 snake_case，类名 PascalCase，函数/变量 snake_case，常量 `kPascalCase` 或 `UPPER_SNAKE`，枚举值 `kCamelCase`。
- 一个类/一个文件，头文件用 `#pragma once`；禁止巨型单文件（>500 行需拆分）。
- 单位写在类型或变量名里：`dt_ms`、`dist_m`、`angle_rad`、`texels_px`。

## 2. 内存与性能红线

- 每帧执行路径（`FixedUpdate` / `Render` / 碰撞 / 遍历）**禁止 `new` / `malloc` / `std::make_shared` / `std::string` 拼接**。
- 临时数据一律用 `FrameArena`；跨帧数据用显式池或 `std::vector` 预留容量。
- 禁止在热路径使用 `std::shared_ptr` 传参；资源用 `uint32_t` 句柄。
- 禁止每帧加互斥锁；跨线程数据用双缓冲或每线程本地存储。
- 提交前跑 Benchmark，退化超过 5% 不得合入（见 `PERF_BUDGET.md`）。

## 3. 构建与验证

- CMake 管理，C++20，Debug 与 Release 都必须能一次编译通过。
- 新增模块必须同时给出**可运行的验证方式**（单测或示例程序）与预期输出。
- 编译告警视为错误（`-Werror` / `/WX`），不允许靠 `// TODO` 占位让构建通过。
- 报错排查：先定位根因，给最小修复，再补一个防复发的断言或测试。

## 4. 数据驱动

- 武器、移动、物品、搜刮表、关卡刷怪与撤离点**全部走 `config/` 下的 JSON**，不写死在 C++ 里。
- 配置加版本号字段；读取时校验，非法值用安全默认值并输出清晰日志，不崩溃。

## 5. 与人协作的 AI 工作流

每轮提示词遵循固定结构：

1. **范围**：只写本里程碑列出的内容，明确写出"不做什么但要预留接口"。
2. **先读文档**：`ARCHITECTURE.md`、`PERF_BUDGET.md`、`CODING_RULES.md`。
3. **先方案后代码**：涉及架构变更时先给方案，等确认再写。
4. **禁止顺手重构**：不改无关模块，不引入新依赖，不删未批准的已有功能。
5. **收尾汇报**：改了哪些文件、怎么验证、已知问题、性能对比、下一步建议。
6. **更新文档**：`CHANGELOG.md` 必更；架构或预算变化同步更新对应文档并追加 ADR。

## 6. 半开源仓库规范

- 推荐协议：MIT（最宽松）或 Apache-2.0（含专利授权），在 `LICENSE` 中明确。
- `.gitignore` 至少包含：`.env`、`*.key`、`auth.json`、`build/`、`benchmarks/*.csv` 之外的临时产物、`.codex/`、IDE 配置、任何未授权素材。
- **严禁入库**：
  - API Key、账号凭据、登录态；
  - 从任何第三方游戏提取的数据包、模型、贴图、音频、动画（包括 CODOL 相关文件）；
  - 未获授权的第三方素材。
- `assets/` 只放自制内容，或明确标注 CC0 / CC-BY 等可商用许可并附来源清单 `assets/CREDITS.md`。
- README 用中文写清：玩法目标、构建步骤、如何跑 Benchmark、如何参与贡献。

## 7. 提交纪律

- 一个里程碑 = 多个小提交，每个提交只做一件事，提交信息说明"为什么"。
- 每个里程碑打 tag（`M0`、`M1`…），并保留对应的性能基线 CSV。
