#include "info.h"
#include "bird.h"
#include "timer.h"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <iostream>
#include <fstream>

EnvSetting eset;
BirdSetting bset;
std::atomic_bool RUNNING[3];
std::vector<bird*> birds;
FlockStateBuffer flockStateBuffer;
Renderer renderer;
KeyManager keyManager;
Mouse mouse;
GLFWwindow* window;
int windowWidth;
int windowHeight;
glm::vec2 mousePosition = glm::vec2(0.0f, 0.0f);
glm::mat4 view;
glm::mat4 projection;
FrameRateController Rfrc;
GTimer Lfrc;
GTimer Afrc;
CellGrid cellgrid;
Camera2D camera;

namespace {
    std::mutex inputMutex;
    InputSnapshot input;
}

// GLFW 回调只改主线程的状态。每批事件结束后一次性发布相机和世界坐标目标。
void publishInput(){
    InputSnapshot next{camera, std::nullopt};
    if (mouse.isRButtonDown() && windowWidth > 0 && windowHeight > 0)
        next.target = camera.screen2world(mousePosition.x, mousePosition.y);
    std::lock_guard<std::mutex> lock(inputMutex);
    input = next;
}

InputSnapshot readInput(){
    std::lock_guard<std::mutex> lock(inputMutex);
    return input;
}

// 读取配置文件
static std::filesystem::path assetDirectory(){
#ifdef _WIN32
    std::wstring path(32768, L'\0');
    const auto length = GetModuleFileNameW(nullptr, path.data(), DWORD(path.size()));
    if (!length || length == path.size()) throw std::runtime_error("GetModuleFileNameW failed");
    path.resize(length);
    return std::filesystem::path(path).parent_path();
#else
    return std::filesystem::read_symlink("/proc/self/exe").parent_path();
#endif
}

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

static void glfw_error_callback(int error, const char* description)
{
    std::cerr << "GLFW error " << error << ": " << description << std::endl;
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    // keep  screen ratio
    // glViewport(0, 0, width, height);
    // projection = glm::ortho(0.0f, float(width), 0.0f, float(height), -1.0f, 1.0f);
    windowWidth = width;
    windowHeight = height;
    camera._camera_screenWidth = width;
    camera._camera_screenHeight = height;
    if (width <= 0 || height <= 0) camera.dragging = false;
}

GLFWwindow *InitGLFW(){
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit())
    {
        std::cerr << "Failed to init GLFW" << std::endl;
        return nullptr;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    //glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    glfwWindowHint(GLFW_SAMPLES, 4);
    GLFWwindow* window = glfwCreateWindow(windowWidth, windowHeight, "Boids by loupi233", NULL, NULL);
    if (!window) {
        glfwWindowHint(GLFW_SAMPLES, 0);
        window = glfwCreateWindow(windowWidth, windowHeight, "Boids by loupi233", NULL, NULL);
    }
    if (window == NULL)
    {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return nullptr;
    }
    glfwMaximizeWindow(window);
    glfwMakeContextCurrent(window);
    if (!gladLoadGL(glfwGetProcAddress))
    {
        std::cout << "Failed to initialize GLAD" << std::endl;
        return nullptr;
    }

    GLint samples = 0;
    glGetIntegerv(GL_SAMPLES, &samples);
    if (samples > 0) glEnable(GL_MULTISAMPLE);
    std::cout << "MSAA samples: " << samples << std::endl;

    glfwSwapInterval(1);

    // 回调函数部分
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    mouse.attachToWindow(window);

    glDisable(GL_DEPTH_TEST);
    glfwSwapInterval(0); // 0 = no vsync

    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");
    ImGui_ImplOpenGL3_NewFrame();

    return window;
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
