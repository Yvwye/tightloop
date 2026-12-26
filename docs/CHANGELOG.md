# 变更日志（CHANGELOG）

## M0 骨架（进行中，2026-12-26）

- 建立项目仓库结构、CMake 构建、MIT 许可、`.gitignore` 与 README。
- 迁入框架底稿：`ARCHITECTURE.md`、`PERF_BUDGET.md`、`CODING_RULES.md`、`ADR/0001`、`ADR/0002`。
- 实现 `IWindow` 平台抽象与 Win32 + OpenGL 3.3 上下文（零外部依赖）。
- 实现固定步长主循环（60Hz，单帧最多追 2 步）、`FrameArena` 帧内分配器、`Profiler` 帧时间统计与 `--bench` 自动基准测试。
