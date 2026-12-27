# Boids 开发约定

## 工作方式

一次只做下表中的一项，验证后单独提交一个 commit，说明改动和实测结果。先看 `git status --short`，只暂存本步涉及的改动，保留用户已有修改。构建失败时记录首个错误，单独处理构建问题。不要顺手改仿真参数、重写线程架构或提交构建产物。

## 编译

在仓库根目录用 PowerShell 执行。使用本机 MSYS2 UCRT64 的 GCC、CMake 和 Ninja，构建 Release 的 `Boid` 目标。旧 `build/CMakeCache.txt` 指向迁移前的源码目录，使用独立子目录保留原缓存。

```powershell
$env:Path = "F:\Scoop\apps\msys2\current\ucrt64\bin;$env:Path"
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DCMAKE_CXX_STANDARD=17
if ($LASTEXITCODE -eq 0) { cmake --build build/release --target Boid --parallel 4 }
```

产物为 `build/release/Boid.exe`。Windows 构建依赖本地的 `external/glfw-3.4/bin/libglfw3.a` 和 `test/CMakeLists.txt`，两者都受忽略规则影响。运行时工作目录需同时能找到 `config.json` 和 `shader/boids.vs`、`shader/boids.fs`。仅要求编译时不启动程序。

## 建议顺序

以下为静态检查发现的改进机会，收益需实测。先做第 1 项，复测后再决定下一步。

| 步骤 | 单次提交的范围 | 验收重点 |
| --- | --- | --- |
| 1 | 在 `src/main.cpp` 用 `glfwWaitEventsTimeout(0.01)` 替换主循环里的持续轮询，保留 ESC 检查。 | 无输入时比较进程 CPU 占用，检查拖动、滚轮、ESC 和关闭窗口。 |
| 2 | 在 `src/bird.cpp` 的 `CellGrid::getNeibors` 中只读引用选中的网格。当前每只鸟每轮查询三次，每次都复制整张嵌套网格。 | 对固定位置的鸟比较三种邻居列表及顺序，包括边角网格。比较单轮 AI 耗时。 |
| 3 | 在 `src/timer.cpp` 的 `FrameRateController::wait` 中先睡眠到帧截止时间前，仅在末尾短暂自旋。 | 同时比较 CPU 和帧间隔 P95，避免降低占用却增加卡顿。 |
| 4 | 让 `GTimer` 在下一逻辑步或 AI 步到期前等待，保留累积时间和补步规则。 | 检查逻辑和 AI 实际频率、输入响应与退出延迟。 |
| 5 | 在 `FlockStateBuffer::capture` 与 `Renderer::updateInstances` 之间同步发布快照。先用同一把锁保护读写，渲染线程取出同一对状态及时间戳后释放锁，再算插值。 | 首帧用同一状态初始化前后帧。在 120 和 240 FPS 下观察急转和高速移动，检查跳帧、残影及锁等待。 |
| 6 | 在 `src/render.cpp` 里让颜色与位置共用插值系数，平滑过渡 `prev.color` 和 `cur.color`，保留速度配色。 | 观察加减速时颜色是否仍以逻辑帧率跳变，检查两端颜色。 |
| 7 | 在 `src/info.cpp` 创建窗口前请求 4× MSAA，记录实际采样数，保留无多采样时的回退。 | 同一缩放下对比鸟翼斜边和转向时的闪烁，同时记录帧耗时。 |

## 对比方法

后续实现时，先用 `bin/config.json` 的默认值建立基线（50 只鸟，逻辑 20 Hz，AI 5 Hz，渲染上限 240 FPS）。保持窗口尺寸、缩放和垂直同步设置一致，预热 5 秒后记录 30 秒。每步与上一个 commit 比较。帧率受限时优先看 CPU 占用和帧间隔，未测的指标明确标注。高帧率残影见 `todo.md`，快照并发读写是排查方向，尚未确认根因。
