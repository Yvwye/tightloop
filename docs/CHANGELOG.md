# 变更日志（CHANGELOG）

## M2 手感原型与武器视图模型（2026-12-26）

- 新增 `src/core/Json.h`：极简递归下降 JSON 解析器；`config/movement.json` 与 `config/weapons/rifle.json` 全量驱动手感参数。
- 扩展 `IWindow`/`Win32Window`：左右鼠标键状态与按下沿。
- 扩展 `CharacterController`：移动配置数据驱动，ADS 降速与灵敏度缩放。
- 新增 `src/gameplay/WeaponSystem.h/.cpp`：射速、弹匣、换弹、ADS 插值、垂直/水平后坐与自动回正、视图模型后坐/摆动、AABB 射线命中与 hitmarker。
- 新增 `src/render/ViewModel.h/.cpp`：`.tlm` 网格加载、第一人称视图模型渲染（清深度独立绘制）、2D 准星与 × 形 hitmarker。
- 新增 `tools/fbx_to_tlm.py` 与 `assets/models/honeybadger.tlm`（CC BY 4.0，见 `assets/CREDITS.md`）；`src/gameplay/Greybox.cpp` 增加 3 个红色靶子。
- `Renderer::Render` 增加动态 FOV 参数，ADS 时世界视角同步收窄。
- 修复：JSON 解析器根节点类型漏设导致配置静默回退默认值；解析器游标与数据混在同一对象导致崩溃。
- 新增 `docs/ADR/0004-asset-format-and-licensing.md`；基准基线 `benchmarks/baseline_M2.csv`。
- 验证：Release `/W4 /WX` 零告警；`--bench` 600 帧 avg 0.56ms、p99 2.44ms、1% low 394.4fps；截屏确认枪模型、准星、靶子正常。

## M1 渲染与灰盒（2026-12-26）

- 新增 `src/platform/Gl.h/.cpp`：零外部依赖的 OpenGL 3.3 函数加载器（42 个函数 + 缺失常量/类型）。
- 新增 `src/core/Math.h`：列主序 Mat4、Vec3、AABB 工具（透视/正交/lookAt/矩阵乘法）。
- 新增 `src/render/Renderer.h/.cpp`：单例实例化前向渲染器，1000+ 静态盒子 2 个 draw call；6 平面视锥剔除；1024px 深度纹理阴影 + 3x3 PCF。
- 新增 `src/physics/CharacterController.h/.cpp`：第一人称胶囊近似 AABB 控制器，轴分离 + 分步移动防穿墙，重力/跳跃/地面摩擦，鼠标锁心视角与渲染插值。
- 新增 `src/gameplay/Greybox.h/.cpp`：80x80 灰盒房间 + 掩体 + 10x10x10 = 1000 个静态盒子（110 个碰撞体）。
- 更新 `Engine.cpp`：在固定步长中驱动角色模拟（鼠标与按键沿只在首个物理步生效），HUD 增加 draw call 与可见/剔除计数。
- 新增 `docs/ADR/0003-m1-zero-dep-gl-loader.md`；基准基线 `benchmarks/baseline_M1.csv`。
- 验证：Release `/W4 /WX` 零告警；`--bench` 跑 600 帧，avg 0.51ms、p99 2.75ms、1% low 324.0fps，vis 1009/1010。

## M0 骨架（2026-12-26）

- 建立项目仓库结构、CMake 构建、MIT 许可、`.gitignore` 与 README。
- 迁入框架底稿：`ARCHITECTURE.md`、`PERF_BUDGET.md`、`CODING_RULES.md`、`ADR/0001`、`ADR/0002`。
- 实现 `IWindow` 平台抽象与 Win32 + OpenGL 3.3 上下文（零外部依赖）。
- 实现固定步长主循环（60Hz，单帧最多追 2 步）、`FrameArena` 帧内分配器、`Profiler` 帧时间统计与 `--bench` 自动基准测试。
