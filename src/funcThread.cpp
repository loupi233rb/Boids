#include "funcThread.h"
#include "render.h"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <mutex>

namespace {
// 逻辑和 AI 共用实时鸟群。渲染只读快照，不需要这把锁。
std::mutex flockMutex;
}

void render_tick()
{
    Rfrc.init();
    std::cout<<"Render thread started.\n";
    glfwMakeContextCurrent(window);
    while(RUNNING[1]){
        renderer.updateInstances();
        if (renderer.drawFrame()) glfwSwapBuffers(window);
        Rfrc.wait();
    }
    glfwMakeContextCurrent(nullptr);
}

void tick()
{
    Lfrc.init();
    Lfrc.addTask([](){
        std::lock_guard<std::mutex> lock(flockMutex);
        for(bird*i:birds) {i->tick_v2_0();}
        flockStateBuffer.capture(birds);
    });
    std::cout<<"Tick thread started.\n";
    while(RUNNING[0]){
        Lfrc.step();
    }
}
void ai_tick()
{
    Afrc.init();
    Afrc.addTask([](){
        const auto target = readInput().target;
        std::lock_guard<std::mutex> lock(flockMutex);
        cellgrid.refresh();
        for(bird* i:birds){i->update(cellgrid, target);}
    });
    std::cout<<"AI thread started.\n";
    while(RUNNING[2]){
        Afrc.step();
    }
}
