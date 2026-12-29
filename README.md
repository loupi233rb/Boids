# Boids

用 C++17 和 OpenGL 3.3 模拟鸟群。每只鸟根据附近同伴的位置和速度计算分离、对齐与聚合力，颜色随速度从蓝色逐渐变为红色。左键拖动平移视野，滚轮以光标为中心缩放，按住右键引导鸟群，按 Esc 退出。

## 在 Windows 上运行

需要 CMake、Ninja、MSYS2 UCRT64 的 GCC 和支持 OpenGL 3.3 Core 的显卡驱动。先确认本地有 `external/glfw-3.4/bin/libglfw3.a` 和 `test/CMakeLists.txt`。这两个文件受忽略规则影响，全新检出可能缺失。

在仓库根目录打开 PowerShell。把第一行改为本机含有 `gcc.exe` 和 `g++.exe` 的 UCRT64 目录。若 Scoop 更新后 `current` 中没有编译器，可改用仍装有 GCC 的版本目录。更换编译器时请换一个构建目录，避免复用旧的 CMake 缓存。

```powershell
$ucrt = "F:\Scoop\apps\msys2\2026-11-20\ucrt64\bin"
$env:Path = "$ucrt;$env:Path"
cmake -S . -B build/review -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DCMAKE_CXX_STANDARD=17
if ($LASTEXITCODE -eq 0) { cmake --build build/review --target Boid --parallel 4 }
```

程序按工作目录加载资源。下面将配置和着色器复制到构建目录，兼容 `../shader` 和 `./shader` 两种相对路径。修改资源后重新执行此段。

```powershell
$run = "build/review/run"
New-Item -ItemType Directory -Force $run | Out-Null
Copy-Item bin/config.json $run -Force
Copy-Item shader build/review -Recurse -Force
Copy-Item shader $run -Recurse -Force
Push-Location $run
try { ../Boid.exe } finally { Pop-Location }
```

## 配置和线程

默认值见 [bin/config.json](bin/config.json)。主线程负责窗口事件。其余三个线程按下表运行。

| 线程 | 默认频率 | 每步工作 |
| --- | ---: | --- |
| AI | 5 Hz | 刷新空间网格，为全部 50 只鸟计算加速度 |
| 逻辑 | 20 Hz | 更新速度、位置和颜色，发布带时间戳的前后两份状态 |
| 渲染 | 上限 240 FPS | 读取快照，插值位置、朝向和颜色，绘制鸟群和调试面板 |

AI 和逻辑线程互斥访问实时鸟群。渲染线程复制快照后释放锁，再做插值。两个实例缓冲区轮流使用，每帧绘制刚上传的数据。启动日志中的 `MSAA samples` 是实际采样数，硬件或驱动不支持时可以为 0。

- `logic_fps` 决定仿真步长，默认每步 50 ms。当前代码不读取配置中的 `dt`。
- `window_w` 和 `window_h` 是初始窗口尺寸，窗口随后最大化。仿真区域由鸟的数量计算。
- `render_fps` 只限制渲染频率。提高它不会增加 AI 决策次数。

## 本机复测

在 `becb197` 和本地着色器路径修改下，用 Release 临时计时程序测量。窗口最大化至 2560 × 1351，缩放 1×，关闭垂直同步，实际 4× MSAA。除渲染上限外均使用默认配置，每档预热 5 秒后采样 30 秒。

| 渲染上限 | 渲染循环平均 FPS | 循环间隔 P95 | 进程平均占用（逻辑核） | 逻辑 / AI 步数 |
| ---: | ---: | ---: | ---: | ---: |
| 120 | 119.97 | 8.334 ms | 0.28 | 600 / 150 |
| 240 | 239.90 | 4.167 ms | 0.40 | 600 / 150 |

以上间隔在渲染线程限帧结束时采集，不代表显示器实际呈现间隔。另用固定位置的单鸟交替绘制红色和黑色，连续 60 帧读取中心像素，全部与当帧颜色一致。高帧率下的可见残影仍需在显示器上复核。
