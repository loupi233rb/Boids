#include "info.h"
#include "shape.h"
#include <thread>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>

namespace {
using Clock = std::chrono::steady_clock;

// 20 Hz 固定序列，两个目标在 1.2 秒内各完成一次往返。
struct Sequence {
    std::vector<std::unique_ptr<bird>> straight, turns;

    Sequence() {
        for (int i = 0; i < 24; ++i) {
            const int n = std::min(i, 24 - i);
            const float dir = i < 12 ? 1.f : -1.f;
            straight.emplace_back(new bird(3, {100 * dir, 0}, {10.f + 5*n, 33}));
            straight.back()->color = {0, 0.3f, 1};
            const bool up = i % 4 < 2;
            turns.emplace_back(new bird(3, {80 * dir, up ? 80.f : -80.f},
                                        {16.f + 4*n, 8.f + 4*std::min(i%4, 4-i%4)}));
            turns.back()->color = {1, 0.25f, 0};
        }
    }
    void publish(int step) const {
        flockStateBuffer.capture({straight[step%24].get(), turns[step%24].get()});
    }
};

// 只在预热时读回像素，避免同步读回干扰帧间隔统计。
bool checkRow(const Camera2D& cam, glm::vec2 pos, bool upper) {
    const int w = cam._camera_screenWidth, h = cam._camera_screenHeight;
    const float scale = h * cam.zoom / (2 * cam.baseHalfHeight);
    const int cx = int(w/2.f + (pos.x - cam.center.x)*scale);
    const int cy = int(h/2.f + (pos.y - cam.center.y)*scale);
    if (cx < 0 || cx >= w || cy < 0 || cy >= h) return false;
    std::vector<unsigned char> row(4*w);
    glReadPixels(0, cy, w, 1, GL_RGBA, GL_UNSIGNED_BYTE, row.data());
    if (upper ? row[4*cx] > 5 : row[4*cx] < 250) return false;
    // 翼尖距中心最多 sqrt(125) 世界单位。外侧应为灰色背景。
    for (int x = 0; x < w; ++x)
        if (std::abs(x-cx) > 11.2f*scale+2 && std::abs(row[4*x]-153) > 2) return false;
    return true;
}

// Read the silhouette before the timed runs. A stationary body must keep its
// length while both wings change their projected span.
bool checkWings() {
    const auto left = wingProjection(0, 0.16, 0.4f);
    const auto right = wingProjection(0, 0.16, -0.4f);
    if (left.x >= left.y || left.x != right.y || left.y != right.x) return false;
    bird probe(3, {1,0}, camera.center);
    probe.color = {0,0,1};
    flockStateBuffer.init(1);
    flockStateBuffer.capture({&probe});
    const float scale = windowHeight * camera.zoom / (2 * camera.baseHalfHeight);
    const int side = int(22*scale);
    if (side <= 0 || side > std::min(windowWidth, windowHeight)) return false;
    std::vector<unsigned char> pixels(4*side*side);
    int minSpan = side, maxSpan = 0;
    for (int frame=0; frame<20; ++frame) {
        glfwPollEvents();
        if (glfwWindowShouldClose(window)) return false;
        renderer.updateInstances();
        if (!renderer.drawFrame()) return false;
        glReadPixels((windowWidth-side)/2, (windowHeight-side)/2, side, side,
                     GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        int lo=side, hi=-1, front=-1;
        for (int y=0; y<side; ++y) for (int x=0; x<side; ++x) {
            if (pixels[4*(y*side+x)] > 75) continue;
            lo = std::min(lo,y);
            hi = std::max(hi,y);
            front = std::max(front,x);
        }
        if (std::abs(front-side/2-10*scale)>4) return false;
        minSpan = std::min(minSpan,hi-lo+1);
        maxSpan = std::max(maxSpan,hi-lo+1);
        std::this_thread::sleep_for(std::chrono::milliseconds(37));
    }
    std::printf("Wing span %.2f..%.2f world units\n", minSpan/scale, maxSpan/scale);
    return maxSpan-minSpan > 0.65f*scale && maxSpan <= 20*scale+2;
}

bool run(const Sequence& seq, int fps, int vsync, int seconds) {
    const auto cam = readInput().camera;
    char title[160];
    std::snprintf(title, sizeof(title), "Boids   |   %d FPS   |   VSync %s   |   Blue: straight    Orange: turns",
                  fps, vsync ? "ON" : "OFF");
    glfwSetWindowTitle(window, title);
    glfwSwapInterval(vsync);
    FrameRateController limiter(fps, 0.2);
    flockStateBuffer.init(2);
    seq.publish(0);
    int last = -1, errors[2]{}, checks = 0;
    FlockSnapshot snapshot;
    std::vector<double> gaps;
    limiter.init();
    const auto start = Clock::now();
    auto previous = start;
    const int warmup = seconds > 5 ? 5 : 1;
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) return false;
        const auto now = Clock::now();
        const double t = std::chrono::duration<double>(now-start).count();
        if (t >= seconds) break;
        const int step = int(t*20);
        if (step != last) {
            seq.publish(step+1);
            last = step;
        }
        renderer.updateInstances();
        if (!renderer.drawFrame()) return false;
        if (t < warmup && t >= checks * 0.037) {
            flockStateBuffer.read(snapshot);
            const float u = std::clamp(float(std::chrono::duration<double>(now-snapshot.capTime).count()/eset.DT),0.f,1.f);
            for (int i=0; i<2; ++i) {
                const glm::vec2 p = snapshot.prev[i].position*(1-u) + snapshot.cur[i].position*u;
                errors[i] += !checkRow(cam, p, i==0);
            }
            ++checks;
        }
        glfwSwapBuffers(window);
        limiter.wait();
        const auto end = Clock::now();
        if (t >= warmup) gaps.push_back(std::chrono::duration<double,std::milli>(end-previous).count());
        previous = end;
    }
    if (gaps.empty() || glfwWindowShouldClose(window)) return false;
    std::sort(gaps.begin(), gaps.end());
    const auto error = glGetError();
    std::printf("%s | %.2f fps, p95 %.3f ms, row errors %d/%d straight, %d/%d turns, GL %u\n",
                title, double(gaps.size())/(seconds-warmup), gaps[gaps.size()*95/100],
                errors[0],checks,errors[1],checks,error);
    std::fflush(stdout);
    return !error && !errors[0] && !errors[1];
}
}

int main(int argc, char** argv) {
    InitialSetting();
    if (!window || eset.LOGIC_FPS != 20 || eset.BIRD_NUM != 50) return 1;
    // Xvfb 下没有窗口管理器，初始窗口可能比轨迹窄。保持整条轨迹可见。
    camera.zoom = std::min(1.f, windowWidth * camera.baseHalfHeight / (32.f * windowHeight));
    publishInput();
    const auto mode = glfwGetVideoMode(glfwGetPrimaryMonitor());
    std::printf("Primary %d Hz, framebuffer %dx%d, zoom %.2f\n",
                mode->refreshRate, windowWidth, windowHeight, camera.zoom);
    const Sequence seq;
    const int seconds = argc == 2 && std::string(argv[1]) == "--quick" ? 3 : 35;
    bool ok = checkWings();
    for (int sync : {0,1}) {
        for (int fps : {120,240}) {
            if (!run(seq, fps, sync, seconds)) ok = false;
            if (glfwWindowShouldClose(window) || glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) return 1;
        }
    }
    shutdownApplication();
    return ok ? 0 : 1;
}
