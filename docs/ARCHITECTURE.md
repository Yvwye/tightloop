# 架构总纲（ARCHITECTURE）

项目定位：第一人称、PvE 摸金（撤离射击）游戏。手感对标《使命召唤》，画面不求高质，帧率稳定优先，目标是核显（Intel UHD 620 / Iris Xe）1080p 60fps。引擎自研，半开源发布到 GitHub。

状态：M0 之前定稿，后续每次架构变更必须追加一条 `docs/ADR/` 决策记录。

---

## 1. 三层结构与依赖方向

依赖**只允许自上而下**，禁止反向依赖、禁止跨层直接访问。

```
[玩法层 Gameplay]  武器手感 / 角色移动 / 相机与后坐 / AI / 摸金循环 / UI
        |  只能依赖
        v
[引擎核心层 Engine] 渲染器 / ECS / 资源管线 / 任务系统 / 输入 / 音频 / 碰撞 / 存档 / 网络
        |  只能依赖
        v
[平台薄层 Platform] SDL2(窗口事件) / GLAD + OpenGL 3.3 / miniaudio / CMake
```

- **自研范围**：引擎核心层全部、玩法层全部、离线资源转换工具。
- **允许用库**：平台薄层（窗口、图形 API 加载、音频设备、构建系统），以及后续按需引入的 `tinygltf`（glTF 解析）、`stb_image`（图像解码）。
- **禁止**：Unity / Unreal / Godot 等现成引擎；现成渲染框架；现成物理引擎（碰撞先自写胶囊 vs 三角网格与射线）；Vulkan（起步阶段样板代码过重）。

---

## 2. 核心模块清单

### 2.1 引擎核心层

| 模块 | 职责 | 最小可用版本（M0–M1） |
|---|---|---|
| `core/` | 固定步长主循环、帧插值、时间源、日志、断言 | 120Hz/60Hz 模拟步长 + 渲染插值，帧时间统计 |
| `memory/` | 帧内 arena 分配器、池分配器 | 每帧 arena，热路径零堆分配 |
| `ecs/` | 实体、组件存储（SoA 优先）、系统调度 | 稀疏集/存档式组件数组，按 archetype 遍历 |
| `input/` | 原始鼠标输入、按键状态与缓冲、映射表 | 每帧采样、无鼠标加速、按键按下沿缓冲 |
| `render/` | 前向渲染器、材质/批次、剔除、阴影、分辨率缩放 | 实例化绘制静态盒子 + 视锥剔除 + 1 张低分辨率阴影 |
| `resource/` | 资源句柄、引用计数、异步加载、热重载 | 同步加载 glTF/纹理，句柄化访问 |
| `physics/` | 胶囊体角色控制器、射线/扫掠、静态碰撞 | AABB + 三角网格射线，胶囊滑动 |
| `audio/` | 音效播放、3D 定位、总线与音量 | miniaudio，2D/3D 一次性音效 |
| `task/` | 轻量线程池、任务图 | 无锁队列 + 固定 worker 数（核显线程数保守） |
| `profile/` | CPU 计时器、GPU timer query、帧时间 HUD、Benchmark | 固定相机路径自动跑 10 秒，输出 CSV |
| `save/` | 存档序列化、版本迁移、原子写盘 | 二进制/JSON 文件，原子替换写入 |

### 2.2 玩法层（含摸金专用模块，M0 即预留接口）

| 模块 | 职责 | 接口预留要点 |
|---|---|---|
| `gameplay/movement/` | 加速度/摩擦模型、冲刺、滑铲、攀爬、空中控制 | 参数全部走 `config/movement.json`，不硬编码 |
| `gameplay/weapon/` | ADS 过渡、开火、后坐曲线、换弹、命中判定、hitmarker | 武器数据表驱动 `config/weapons/*.json` |
| `gameplay/camera/` | FOV、弹簧阻尼后坐、镜头摇晃、屏幕抖动 | 独立于渲染器的相机状态结构体 |
| `gameplay/ai/` | 感知、巡逻、追击、射击、撤退状态机 | 行为参数数据驱动，先做靶子与简单哨兵 |
| `gameplay/items/` | 物品定义、稀有度、重量/占格、搜刮表、价值 | 物品 ID 用稳定字符串或 uint32，存档不依赖数组下标 |
| `gameplay/inventory/` | 格子背包、重量、拖拽/整理、装备槽 | 与 UI 解耦：背包是纯数据 + 命令接口 |
| `gameplay/raid/` | 战局生命周期、搜刮点、撤离点倒计时、结算 | 战局状态机：`Load -> InRaid -> Extracted/Dead -> Settlement` |
| `gameplay/meta/` | 局外仓库、角色、经济、解锁、死亡掉落 | 依赖 `save/`，与战局通过明确的"带出清单"交接 |
| `gameplay/ui/` | HUD、背包界面、撤离提示、设置 | IMGUI 或自绘， M0 只做帧时间 HUD |

---

## 3. 摸金核心循环（决定数据流向）

```
[局外 Meta] 仓库 / 装备配置 / 经济
      |  带入装备（生成 RaidLoadout）
      v
[战局 Raid] 进入地图 -> 搜刮容器(按搜刮表产出物品)
      |          -> 遭遇 AI / 交火 / 受伤
      |          -> 到达撤离点 + 倒计时 -> 撤离成功
      v
[结算 Settlement] 带出清单 -> 写回仓库 / 更新经济
      死亡分支：清空携带物品（或按规则掉落），写回死亡记录
```

关键设计约束：
- **战局是隔离的**：战局内任何状态变更先落在 `RaidState`，只有结算成功才提交到 `MetaState`，避免死档污染仓库。
- **物品与存档格式从 M0 定版**：物品 ID、容器格式、存档版本号一旦发布就尽量不破坏兼容，写迁移函数而不是改结构。
- **撤离点/搜刮点/AI 出生点全部由关卡配置驱动**，不写死在代码里。

---

## 4. 关键接口草图（C++20，仅示意）

```cpp
// core/ 固定步长：逻辑与渲染解耦
struct FrameContext {
    double dt_fixed;   // 1.0 / 60.0
    double alpha;      // 渲染插值系数 [0,1]
    uint64_t frame_no;
    Arena&  frame_arena;
};
class ISystem {
public:
    virtual void FixedUpdate(FrameContext&) = 0; // 仅此处改模拟状态
    virtual void Render(FrameContext&)     = 0; // 只读状态，可插值
    virtual ~ISystem() = default;
};

// gameplay/raid/ 战局状态机
enum class RaidPhase { Load, InRaid, Extracting, Extracted, Dead };
struct RaidLoadout { std::vector<ItemInstance> carried; };
struct RaidResult  { bool extracted; std::vector<ItemInstance> brought_out; };

// gameplay/inventory/ 背包只暴露命令
struct GridPos { int x, y; };
bool TryPlace(Container&, const ItemInstance&, GridPos);
```

---

## 5. 数据驱动与目录结构

```
extraction-fps/
  CMakeLists.txt
  src/
    platform/     # SDL2 / GLAD / miniaudio 适配
    core/ memory/ ecs/ input/ render/ resource/ physics/ audio/ task/ profile/ save/
    gameplay/     # movement/ weapon/ camera/ ai/ items/ inventory/ raid/ meta/ ui/
    app/          # main.cpp，组装各系统
  assets/         # 仅自制或明确可商用素材，禁止第三方游戏提取资源
  config/         # movement.json, weapons/*.json, items.json, raids/*.json
  docs/           # 本目录；ARCHITECTURE / PERF_BUDGET / CODING_RULES / ADR/
  tests/          # 单测与自动化 Benchmark 驱动
```

---

## 6. 里程碑路线图

| 里程碑 | 交付物 | 验收标准 | 不做但预留接口 |
|---|---|---|---|
| **M0 骨架** | CMake 构建、窗口、输入、固定步长循环、帧时间 HUD、Profiler | Debug/Release 均编译通过；核显 1080p 空场景稳定 60fps | 音频、网络 |
| **M1 渲染与灰盒** | 实例化前向渲染、视锥剔除、单阴影、简单碰撞、灰盒房间 | 1000 个静态物体 60fps；可以走动不穿墙 | 光照烘焙、LOD |
| **M2 手感原型** | 移动模型、ADS、开火、后坐、命中判定、hitmarker、一把枪 | 手感参数全在 config 可调；帧时间无回归 | 武器种类、换弹动画 |
| **M3 摸金闭环** | 物品/背包、搜刮容器、AI 哨兵、撤离点、仓库存档 | 完整跑通"带入 -> 搜刮 -> 撤离 -> 仓库增加物品"，重启不丢档 | 经济系统、多地图 |
| **M4 优化与打磨** | 烘焙光照、LOD、遮挡剔除、分辨率缩放、音效、背包 UI | 核显 1% low ≥ 50fps，p99 ≤ 20ms；有自动化 Benchmark 报告 | 联机、编辑器 |

**纵向切片原则**：每个里程碑必须产出"可运行、可验证"的东西，禁止先铺 20 个空模块。

---

## 7. 风险清单

| 风险 | 早期验证办法 |
|---|---|
| 手感调不出来（学了 CoD 的形没学到神） | M2 就做可玩原型，尽早自己上手试，参数全部外置方便迭代 |
| 自研渲染器在核显上掉帧 | M1 立刻建 Benchmark 与帧预算，超预算就砍特性而非后期补救 |
| 摸金存档写坏导致丢档 | M3 做原子写盘 + 存档单测 + 版本号迁移 |
| AI 行为破坏性能或卡死 | AI 更新分帧调度，限制每帧感知查询次数 |
| 半开源误入敏感/侵权内容 | `.gitignore` 预置密钥与素材规则；提交前检查清单（见 CODING_RULES） |
