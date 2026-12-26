# ADR-0003：M1 继续零外部依赖，自写最小 GL 3.3 加载器

状态：已接受（2026-12-26）

## 背景

`ARCHITECTURE.md` 规划在 M1 把平台层从 Win32 换成 SDL2 + GLAD。但引入两者意味着要下载、打包并配置第三方依赖（Windows 下还要处理 DLL 分发），而 M1 的核心目标是验证实例化渲染、剔除、阴影与碰撞能否在核显上达成帧预算。

## 决策

- M1 继续复用 `IWindow` 的 Win32 实现，**不引入 SDL2 / GLAD**。
- 新增 `src/platform/Gl.h` / `Gl.cpp`：用 `wglGetProcAddress`（回退 `GetProcAddress(opengl32.dll)`）按需加载 42 个 OpenGL 3.3 函数指针，并补齐 Windows SDK `gl.h` 缺失的 3.3 常量与类型。
- 渲染器使用 GLSL 330 core、VAO、实例化 `glDrawElementsInstanced`、深度纹理 FBO，全部走这套加载器。
- 平台层隔离接口保持不变，SDL2 + GLAD 的替换推迟到真正需要跨平台/现代输入（手柄、原始输入、多窗口）时再做。

## 后果

- 优点：零下载、零 DLL、CMake 配置后立即可编译；仓库保持纯净，适合半开源分发。
- 代价：暂时只支持 Windows；GL 函数清单需手动维护（当前 42 个，M2/M4 加特性时按需追加）。
- 阴影 pass 使用光空间全量实例单次绘制，主 pass 使用相机视锥剔除；后续如需更严谨的阴影剔除，可改为独立的光视锥剔除（M4 优化项）。
