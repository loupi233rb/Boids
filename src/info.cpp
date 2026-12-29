#include "info.h"
#include "bird.h"
#include "timer.h"

#include <json.hpp>

#include <iostream>
#include <fstream>

std::atomic_bool RUNNING[3];
Renderer renderer;
glm::mat4 view;
glm::mat4 projection;
FrameRateController Rfrc;
GTimer Lfrc;
GTimer Afrc;

static void ReadSetting(const std::filesystem::path& file){
    std::ifstream config_file(file);
    nlohmann::json config = nlohmann::json::parse(config_file);
    nlohmann::json temp;
    try
    {
        temp = config.at("EnvironmentSetting");
        try
        {
            eset.MX = temp.at("window_w");
            eset.MY = temp.at("window_h");
            eset.BOUNDARY = temp.at("boundary_range");
            eset.BOUNDARY_FORCE = temp.at("boundary_force");
            //eset.DT = temp.at("dt");
            eset.LOGIC_FPS = temp.at("logic_fps");
            eset.RENDER_FPS = temp.at("render_fps");
            eset.AI_FPS = temp.at("ai_fps");
            eset.BIRD_NUM = temp.at("bird_num");
            eset.LOGIC_FPS_UPDATE_SPEED = temp.at("logic_fps_update_speed");
            eset.RENDER_FPS_UPDATE_SPEED = temp.at("render_fps_update_speed");
        }
        catch(nlohmann::json::exception& e)
        {
            std::cerr << e.what() << '\n';
        }
        temp = config.at("BirdSetting");
        try
        {
            bset.s_w = temp.at("separation_weight");
            bset.a_w = temp.at("alignment_weight");
            bset.c_w = temp.at("cohesion_weight");
            bset.s_r = temp.at("separation_range");
            bset.a_r = temp.at("alignment_range");
            bset.c_r = temp.at("cohesion_range");
            bset.v_max = temp.at("v_max");
            bset.f_max = temp.at("force_max");
            bset.f_min = temp.at("force_min");
            bset.mouse_r = temp.at("mouse_range");
            bset.noise_w = temp.at("noise_weight");
        }
        catch(nlohmann::json::exception& e)
        {
            std::cerr << e.what() << '\n';
        }
    }
    catch(nlohmann::json::exception& e)
    {
        std::cerr << e.what() << '\n';
    }
    bset.s_r_sq = pow(bset.s_r, 2);
    bset.a_r_sq = pow(bset.a_r, 2);
    bset.c_r_sq = pow(bset.c_r, 2);
    eset.DT = 1.0 / eset.LOGIC_FPS;
    windowWidth = eset.MX;
    windowHeight = eset.MY;
    std::cout << "config file is loaded SUCCESSFULLY!" << std::endl;
}

inline void SetMXY(){
    float BASE_WEIGHT_RATIO = 1600.0f / 1000.0f;
    float BASE_HEIGHT_RATIO = 900.0f / 1000.0f;
    eset.MX = eset.BIRD_NUM * BASE_WEIGHT_RATIO;
    eset.MY = eset.BIRD_NUM * BASE_HEIGHT_RATIO;
}

// 全局共享变量统一由info.cpp管理和初始化，仅需调用一次
void InitialSetting(){
    std::filesystem::path assets;
    try {
        assets = assetDirectory();
        for (auto name : {"config.json", "shader/boids.vs", "shader/boids.fs"}) {
            if (!std::filesystem::is_regular_file(assets / name))
                throw std::runtime_error("Missing asset: " + (assets / name).u8string());
        }
        ReadSetting(assets / "config.json");
    } catch (const std::exception& error) {
        std::cerr << error.what() << std::endl;
        return;
    }
    SetMXY();

    window = InitGLFW();
    if (!window) return;
    glfwGetWindowSize(window, &windowWidth, &windowHeight);

    int frameW, frameH;
    glfwGetFramebufferSize(window, &frameW, &frameH);
    framebuffer_size_callback(window, frameW, frameH);

    {
        camera.zoom = 1.0f;
        camera.maxZoom = 50.0f;
        camera.minZoom = 0.02f;
        camera.baseHalfHeight = eset.MY / 2.0f;
        camera.dragging = false;
        camera.lastX = 0.0;
        camera.lastY = 0.0;
        camera.dragSpeed = 1.0f;
        camera.zoomSpeed = 1.1f;
        camera.center = glm::vec2(eset.MX / 2.0f, eset.MY / 2.0f);
    }

    publishInput();
    view = camera.getViewMatrix();
    projection = camera.getProjectionMatrix();

    Lfrc.configure(eset.LOGIC_FPS, 0, eset.LOGIC_FPS_UPDATE_SPEED);
    Rfrc = FrameRateController(eset.RENDER_FPS, 0.1);
    Afrc.configure(eset.AI_FPS, 0);

    cellgrid.Initialize();

    RUNNING[0] = false;
    RUNNING[1] = false;
    RUNNING[2] = false;

    srand((unsigned int)time(NULL));
    // 创建鸟群
    for(int i=0;i<eset.BIRD_NUM;i++){
        int rx = rand() % eset.MX;
        int ry = rand() % eset.MY;
        float rvx = 20 - rand() % 41;
        float rvy = 20 - rand() % 41;
        vector2 p(rx,ry),v(rvx,rvy);
        bird* b;
        b = new bird(3, v, p);
        birds.push_back(b);
    }

    flockStateBuffer.init(eset.BIRD_NUM);

    renderer.initShader(assets / "shader/boids.vs", assets / "shader/boids.fs");
    renderer.initBuffers();
    renderer.shader.setMat4("projection", projection);
    renderer.shader.setMat4("view", view);
}

// 渲染线程已释放上下文，主线程在销毁窗口前回收 GPU 对象。
void shutdownApplication(){
    glfwMakeContextCurrent(window);
    BoidDebugWindow::shutdown();
    renderer.shutdown();
    glfwDestroyWindow(window);
    glfwTerminate();
    window = nullptr;
    for (auto* b : birds) delete b;
    birds.clear();
}
