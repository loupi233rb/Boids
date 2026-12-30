# Boids

用 C++17 和 OpenGL 3.3 模拟鸟群。每只鸟根据附近同伴的位置和速度计算分离、对齐与聚合力，颜色随速度从蓝色逐渐变为红色。左键拖动平移视野，滚轮以光标为中心缩放，按住右键引导鸟群，按 Esc 退出。

## 在 Windows 上运行

需要 CMake 3.21+、Ninja、MSYS2 UCRT64 的 GCC 和支持 OpenGL 3.3 Core 的显卡驱动。CMake 优先查找已安装的 GLFW 3.4。缺失时，会从官方仓库下载 3.4 源码，验证 SHA-256 后编译。离线时可在配置命令中追加 `-DFETCHCONTENT_SOURCE_DIR_GLFW=D:/deps/glfw-3.4`，指向已解压的 GLFW 源码根目录。旧的本地 `test/CMakeLists.txt` 仅在关闭 `BUILD_TESTING` 时加载。

在仓库根目录打开 PowerShell。把第一行改为本机含有 `gcc.exe` 和 `g++.exe` 的 UCRT64 目录。若 Scoop 更新后 `current` 中没有编译器，可改用仍装有 GCC 的版本目录。更换编译器时请换一个构建目录，避免复用旧的 CMake 缓存。

```powershell
$ucrt = "F:\Scoop\apps\msys2\2026-11-20\ucrt64\bin"
$env:Path = "$ucrt;$env:Path"
cmake --preset windows
if ($LASTEXITCODE -eq 0) { cmake --build --preset windows }
```

构建时会自动复制 `config.json` 和 `shader/` 到构建目录。程序从可执行文件所在目录加载它们，可从任意工作目录启动。用 `cmake --install build/release --prefix build/Boids-Windows-x64` 打包，Linux 相应替换为 `build/linux` 和 `build/Boids-Linux-x64`。修改仓库中的配置或着色器后重新构建即可。

```powershell
Push-Location build/release
try { ./Boid.exe } finally { Pop-Location }
```

## VS Code 与 CMake Tools

用 VS Code 打开仓库根目录，安装 Microsoft CMake Tools。按 `Ctrl+Shift+P` 执行以下命令。

1. 用 `CMake: Select Configure Preset` 选择 `windows` 或 `linux`。本机有自定义预设时，选择对应的本地预设。用 `CMake: Configure` 生成构建目录。
2. 用 `CMake: Select Build Preset` 选同名预设，按 `F7` 构建。启动目标选 `Boid`，用 `CMake: Run Without Debugging` 运行。
3. 用 `CMake: Select Test Preset` 选同名预设，在测试面板运行 `simulation`，也可执行 `ctest --preset windows` 或 `ctest --preset linux`。

Windows 预设使用 Ninja。请把本机工具路径放在已忽略的 `CMakeUserPresets.json`，继承 `windows` 并在 `environment.PATH` 中把 UCRT64 和 Ninja 目录放在 `$penv{PATH}` 前面。不要用插件生成的 Kit 覆盖共享预设。更换工具链后执行 `CMake: Delete Cache and Reconfigure`。

配置成功后，插件会把当前的 `compile_commands.json` 复制到仓库根目录。若 clangd 找不到 GCC 系统头文件，完全退出 VS Code，在上面设置好 UCRT64 路径的 PowerShell 中执行 `code .`，让 clangd 也继承该环境。

## 在 Linux 上运行

Ubuntu 24.04 使用 X11 或 XWayland 和 OpenGL 3.3。源码构建 GLFW 时默认关闭原生 Wayland 后端。

```bash
sudo apt install build-essential cmake xorg-dev libgl-dev
cmake -S . -B build/linux -DCMAKE_BUILD_TYPE=Release
cmake --build build/linux --target Boid BoidMotion -j4
(cd build/linux && ./Boid)
```

无桌面环境可安装 `xvfb xauth libgl1-mesa-dri`，在构建目录执行 `xvfb-run -a ./BoidMotion --quick`。窄窗口会自动缩小测试视野中的鸟群以容纳两条轨迹。虚拟显示下的帧率不能代表实体显示器。

## 配置和线程

默认值见 [bin/config.json](bin/config.json)。主线程处理窗口事件、生成 ImGui 界面，并发布包含相机、视口和右键目标的输入快照。其余三个线程按下表运行。

| 线程 | 默认频率 | 每步工作 |
| --- | ---: | --- |
| AI | 5 Hz | 刷新空间网格，为全部 50 只鸟计算加速度 |
| 逻辑 | 20 Hz | 更新速度、位置和颜色，发布带时间戳的前后两份状态 |
| 渲染 | 上限 240 FPS | 读取快照，插值位置、朝向和颜色，绘制鸟群和调试面板 |

AI 和逻辑线程互斥访问实时鸟群。渲染线程复制快照后释放锁，再做插值。两个实例缓冲区轮流使用，每帧绘制刚上传的数据。启动日志中的 `MSAA samples` 是实际采样数，硬件或驱动不支持时可以为 0。

- `logic_fps` 决定仿真步长，默认每步 50 ms。当前代码不读取配置中的 `dt`。
- `window_w` 和 `window_h` 是初始窗口尺寸，窗口随后最大化。仿真区域由鸟的数量计算。
- `render_fps` 只限制渲染频率。提高它不会增加 AI 决策次数。
- 渲染先沿最短角度插值，再把显示朝向的变化限制在每秒 900°。急转时机头会短暂落后于速度方向，位置、速度和 AI 不受影响。首次绘制、鸟数变化或帧间隔达到 200 ms 时直接对齐。双翼绕翼根轻微振动，每只鸟的相位与频率错开。转弯时按显示角速度平滑侧倾，只影响翼展投影。
- `mouse_range` 是世界坐标中的半径 R。按住右键时，距离小于 0.5R 产生排斥，0.5R 到 1.5R 沿切线环绕，更远时追逐。默认 R 为 250，50 只鸟的场地为 80 × 45，目标在场内时全部处于近区。若要在这个场地观察三种行为，可在测试配置中尝试 R = 12。
- 调试面板的 `steps/s` 是实际执行的步频，`polls/s` 是检查计时器的频率。统计窗口较短，AI 的读数可能在 5 Hz 附近波动。过载时每轮最多执行一步，超出的整步跳过，不足一步的时间留给下一轮。

## 高速运动对照

用默认配置从仓库根目录执行以下命令。测试复用应用的快照、插值和绘制代码，以固定 20 Hz 序列替代随机鸟群。上方蓝鸟沿直线往返，下方橙鸟连续转向。

```powershell
cmake --build build/release --target BoidMotion --parallel 4
Push-Location build/release
try { ./BoidMotion.exe } finally { Pop-Location }
```

先关垂直同步，依次测试 120 和 240 FPS，再开启同步重复两档。每组预热 5 秒、计时 30 秒。窗口标题显示请求的设置，实际帧率以控制台输出为准。按 Esc 可退出，加 `--quick` 可将每组缩短到 3 秒。请保持窗口位置、尺寸、缩放和显示器刷新率不变。

计时前用单鸟检查翼展变化、喙的位置及转向时左右翼投影对称性。预热时从两只鸟各自的中心行读取像素，检查中心颜色和包围范围外的背景。该检查不能覆盖整幅图像，也无法判断屏幕响应、撕裂或视觉暂留。

在 200 Hz 主屏上，原始角度插值的两轮测试均通过像素检查，但观察者看到急转重影。随后让两只鸟沿相同路线同步急转，只有下方橙鸟限制了显示转速。观察者反馈橙鸟重影消失、转向自然。此结论仅适用于该设备和测试序列。

## 早期性能基线

在 `becb197` 和本地着色器路径修改下，用 Release 临时计时程序测量。窗口最大化至 2560 × 1351，缩放 1×，关闭垂直同步，实际 4× MSAA。除渲染上限外均使用默认配置，每档预热 5 秒后采样 30 秒。

| 渲染上限 | 渲染循环平均 FPS | 循环间隔 P95 | 进程平均占用（逻辑核） | 逻辑 / AI 步数 |
| ---: | ---: | ---: | ---: | ---: |
| 120 | 119.97 | 8.334 ms | 0.28 | 600 / 150 |
| 240 | 239.90 | 4.167 ms | 0.40 | 600 / 150 |

以上间隔在渲染线程限帧结束时采集，不代表显示器实际呈现间隔。另用固定位置的单鸟交替绘制红色和黑色，连续 60 帧读取中心像素，全部与当帧颜色一致。高帧率下的可见残影仍需在显示器上复核。

## 构建预设

CMake 3.21 及以上可在设置好编译环境后使用 `cmake --preset windows` 和 `cmake --build --preset windows`，产物位于 `build/release`。Linux 将预设名换为 `linux`，产物位于 `build/linux`。两种预设都构建主程序、运动测试和仿真测试。GitHub Actions 在推送和拉取请求时构建两端，在 Linux 上用 Xvfb 检查绘制。

## 无窗口仿真

```sh
cmake -S . -B build/headless -DBOIDS_HEADLESS=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/headless --parallel 4
ctest --test-dir build/headless --output-on-failure
build/headless/BoidSimulation --bench
```

仿真目标只使用 GLM 和线程库，不需要 OpenGL、GLFW 或显示器。基准按鸟数扩展场地，固定位置和速度，预热 5 轮后报告 50 次网格刷新和 AI 更新的中位数与 P95。它不代表整帧耗时或固定密度下的扩展性。
