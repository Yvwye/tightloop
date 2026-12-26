# 紧圈（TightLoop）

自研引擎的第一人称 PvE 摸金（撤离射击）游戏。手感对标《使命召唤》，画面不求高质，帧率稳定优先——目标是在核显（Intel UHD 620 / Iris Xe）上 1080p 稳定 60fps。

项目按里程碑逐步推进，是一个**可以跟着从零长出来的工程**，不是一次性交付的成品。

## 当前进度

- **M0 骨架**（已完成）：CMake 构建、Win32 窗口、OpenGL 3.3 上下文、固定步长主循环、帧内 arena、Profiler 与自动化 Benchmark。
- **M1 渲染与灰盒**（已完成）：实例化前向渲染、6 平面视锥剔除、1024px 阴影贴图、第一人称碰撞移动、1000 个静态盒子的灰盒房间。
- **M2 手感原型**（已完成）：数据驱动移动与武器参数、ADS、开火/后坐/换弹、射线命中与 hitmarker、第一人称低模步枪视图模型。

## 操作

| 按键 | 功能 |
|---|---|
| `W A S D` | 移动 |
| 鼠标 | 视角（锁定到窗口中心，无系统鼠标加速） |
| 左键 | 开火 |
| 右键 | 瞄准（ADS） |
| `R` | 换弹（空弹匣自动换弹） |
| `Shift` | 冲刺 |
| `Space` | 跳跃 |
| `ESC` | 退出 |

窗口标题栏实时显示 fps、avg、p99、1% low、CPU 耗时、弹药、命中数与可见/总物体数。手感参数全部在 `config/movement.json` 与 `config/weapons/rifle.json`，改数字即可调校，无需重编译。

## 构建

需要 Windows 10/11、CMake 3.20+，以及以下任一 C++20 编译器：

- Visual Studio 2022 Build Tools（勾选「使用 C++ 的桌面开发」）
- MinGW-w64（g++ 12+）

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
./build/Release/tightloop.exe   # MSVC
# 或 ./build/tightloop.exe      # MinGW
```

窗口标题栏实时显示帧时间统计；按 `ESC` 退出。

## 性能基准

```bash
tightloop.exe --bench
```

固定跑 600 帧，自动退出并把逐帧数据写到 `benchmarks/baseline_M2.csv`（历史基线 `baseline_M0.csv`、`baseline_M1.csv` 均保留）。
每个里程碑的性能预算与 5% 回归红线见 [`docs/PERF_BUDGET.md`](docs/PERF_BUDGET.md)。

## 文档

- [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) — 分层架构、模块清单、摸金数据流向、里程碑路线图
- [`docs/PERF_BUDGET.md`](docs/PERF_BUDGET.md) — 16.6ms 帧预算、渲染取舍、Profiler 规范
- [`docs/CODING_RULES.md`](docs/CODING_RULES.md) — 命名、性能红线、AI 协作流程、半开源规范
- [`docs/ADR/`](docs/ADR/) — 架构决策记录
- [`docs/CHANGELOG.md`](docs/CHANGELOG.md) — 变更日志

## 许可与素材

代码采用 [MIT 许可](LICENSE)。`assets/` 只放自制或许可明确的素材，来源与署名见 [`assets/CREDITS.md`](assets/CREDITS.md)（当前步枪模型为 CC BY 4.0）；**禁止提交任何第三方游戏提取的资源或 API 密钥**，详见 `docs/CODING_RULES.md`。
