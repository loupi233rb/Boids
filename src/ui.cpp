#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include "info.h"

namespace BoidDebugWindow{
    namespace {
        std::mutex drawMutex;
        ImDrawData* drawData = nullptr;
        double renderFps = 0;
    }

    void init(GLFWwindow* window){
        ImGui::CreateContext();
        ImGui::GetIO().IniFilename = nullptr;
        ImGui_ImplGlfw_InitForOpenGL(window, true);
        ImGui_ImplOpenGL3_Init("#version 330");
        ImGui_ImplOpenGL3_NewFrame();
    }

    void shutdown(){
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
    }

    // 事件回调和新帧构建均在主线程，绘制期间不重用 ImGui 的顶点数据。
    void update(){
        std::lock_guard<std::mutex> lock(drawMutex);
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        ImGui::Begin("Boid Debug Window");

        ImGui::Text("PosNow: %.1f, %.1f", camera.lastX, camera.lastY);
        ImGui::Text("Zoom: %.2f", camera.zoom);
        ImGui::Text("Window Size : %d x %d", windowWidth, windowHeight);
        ImGui::Text("Render Fps: %.2f", renderFps);
        const auto logic = Lfrc.getRates();
        const auto ai = Afrc.getRates();
        ImGui::Text("Logic: %.2f steps/s, %.0f polls/s", logic.stepsPerSecond, logic.pollsPerSecond);
        ImGui::Text("AI: %.2f steps/s, %.0f polls/s", ai.stepsPerSecond, ai.pollsPerSecond);

        ImGui::End();
        ImGui::Render();
        drawData = ImGui::GetDrawData();
    }

    void draw(double fps){
        std::lock_guard<std::mutex> lock(drawMutex);
        renderFps = fps;
        if (drawData) ImGui_ImplOpenGL3_RenderDrawData(drawData);
    }
}
