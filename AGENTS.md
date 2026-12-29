# Boids 开发约定

## 工作方式

一次只做一项改动，验证后单独提交一个 commit，说明改动和实测结果。先看 `git status --short`，只暂存本步涉及的改动，保留用户已有修改。构建失败时记录首个错误，单独处理构建问题。不要顺手改仿真参数、重写线程架构或提交构建产物。

## 编译

在仓库根目录用 PowerShell 执行。使用本机 MSYS2 UCRT64 的 GCC、CMake 和 Ninja，构建 Release 的 `Boid` 目标。旧 `build/CMakeCache.txt` 指向迁移前的源码目录，使用独立子目录保留原缓存。

```powershell
$ucrt = "F:\Scoop\apps\msys2\current\ucrt64\bin"
if (!(Test-Path "$ucrt\gcc.exe")) { $ucrt = "F:\Scoop\apps\msys2\2026-11-20\ucrt64\bin" }
$env:Path = "$ucrt;$env:Path"
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DCMAKE_CXX_STANDARD=17
if ($LASTEXITCODE -eq 0) { cmake --build build/release --target Boid --parallel 4 }
```

产物为 `build/release/Boid.exe`。CMake 查找已安装的 GLFW 3.4 或下载源码构建。离线时追加 `-DFETCHCONTENT_SOURCE_DIR_GLFW="$PWD/build/vendor/glfw-3.4"` 指定已解压的源码。配置时会复制配置文件和着色器，运行时以 `build/release` 为工作目录。仅要求编译时不启动程序。

## 性能对比

先用 `bin/config.json` 的默认值建立基线（50 只鸟，逻辑 20 Hz，AI 5 Hz，渲染上限 240 FPS）。保持窗口尺寸、缩放和垂直同步设置一致，预热 5 秒后记录 30 秒。每步与上一个 commit 比较。帧率受限时优先看 CPU 占用和帧间隔，未测的指标明确标注。
