#pragma once

struct GLFWwindow;
namespace BoidDebugWindow{
    void init(GLFWwindow* window);
    void shutdown();
    void update();
    void draw(double fps);
}
