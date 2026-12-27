# 紧圈（TightLoop）

自研引擎的第一人称 PvE 摸金（撤离射击）游戏。手感对标《使命召唤》，画面不求高质，帧率稳定优先——目标是在核显（Intel UHD 620 / Iris Xe）上 1080p 稳定 60fps。

项目按里程碑逐步推进，是一个**可以跟着从零长出来的工程**，不是一次性交付的成品。

## 当前进度

- **M0 骨架**（已完成）：CMake 构建、Win32 窗口、OpenGL 3.3 上下文、固定步长主循环、帧内 arena、Profiler 与自动化 Benchmark。
- **M1 渲染与灰盒**（已完成）：实例化前向渲染、6 平面视锥剔除、1024px 阴影贴图、第一人称碰撞移动、1000 个静态盒子的灰盒房间。
- **M2 手感原型**（已完成）：数据驱动移动与武器参数、ADS、开火/后坐/换弹、射线命中与 hitmarker、第一人称低模步枪视图模型。
- **M3 摸金闭环**（已完成）：物品与网格背包、加权搜刮容器、AI 哨兵、撤离点倒计时、局外仓库与原子存档，完整跑通「带入 → 搜刮 → 撤离 → 仓库增加物品」。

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
| `E` | 搜刮附近容器（含击杀哨兵掉落） |
| `Q` | 使用背包中的医疗包回血 |
| `Tab` | 按住查看背包清单 |
| `F` | 开始下一局（放弃当前战局） |
| `ESC` | 退出（视为放弃本局，带入物资不返还） |

玩法：从仓库带入装备进图 → 搜刮棕色/蓝色/深绿容器或击杀哨兵后搜刮掉落 → 前往绿色光柱撤离点停留 4 秒 → 撤离成功后战利品与卢布写入仓库；阵亡则丢失全部携带物。存档在 `save/profile.json`（原子写盘，不入库）。

窗口标题栏实时显示 fps、avg、p99、1% low、CPU 耗时、弹药、命中数、血量、战利品价值与可见/总物体数。手感参数在 `config/movement.json` 与 `config/weapons/rifle.json`，物品与搜刮表在 `config/items.json`，关卡/AI/撤离点在 `config/raid.json`，改数字即可调校，无需重编译。

## 构建

需要 Windows 10/11、CMake 3.20+，以及以下任一 C++20 编译器：

- Visual Studio 2022 Build Tools（勾选「使用 C++ 的桌面开发」）
- MinGW-w64（g++ 12+）

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

构建完成后**直接双击项目根目录的 `start.bat`** 即可运行（出错时会保留窗口显示原因）；也可以双击 `build\Release\tightloop.exe`——程序会自动从 exe 位置向上定位项目根目录，因此无需手动切换工作目录。命令行也可运行 `./build/Release/tightloop.exe`（MSVC）。

窗口标题栏实时显示帧时间统计；按 `ESC` 退出。

## 性能基准

```bash
tightloop.exe --bench
```

固定跑 600 帧，自动退出并把逐帧数据写到 `benchmarks/baseline_M3.csv`（历史基线 `baseline_M0.csv`、`baseline_M1.csv`、`baseline_M2.csv` 均保留；Benchmark 使用独立存档 `save/bench_profile.json`，不污染玩家进度）。
每个里程碑的性能预算与 5% 回归红线见 [`docs/PERF_BUDGET.md`](docs/PERF_BUDGET.md)。

## 逻辑测试

```bash
ctest --test-dir build -C Release --output-on-failure
# 或在项目根目录直接运行 ./build/Release/tightloop_test.exe
```

覆盖网格背包放置/旋转/堆叠、加权搜刮表、原子写盘、完整撤离与死亡分支、重启读档一致性。

## 文档

- [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) — 分层架构、模块清单、摸金数据流向、里程碑路线图
- [`docs/PERF_BUDGET.md`](docs/PERF_BUDGET.md) — 16.6ms 帧预算、渲染取舍、Profiler 规范
- [`docs/CODING_RULES.md`](docs/CODING_RULES.md) — 命名、性能红线、AI 协作流程、半开源规范
- [`docs/ADR/`](docs/ADR/) — 架构决策记录
- [`docs/CHANGELOG.md`](docs/CHANGELOG.md) — 变更日志

## 许可与素材

代码采用 [MIT 许可](LICENSE)。`assets/` 只放自制或许可明确的素材，来源与署名见 [`assets/CREDITS.md`](assets/CREDITS.md)（当前步枪模型为 CC BY 4.0）；**禁止提交任何第三方游戏提取的资源或 API 密钥**，详见 `docs/CODING_RULES.md`。
