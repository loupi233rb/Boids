#include "info.h"

#ifdef _WIN32
#include <windows.h>
#endif

KeyManager keyManager;
Mouse mouse;
GLFWwindow* window;
int windowWidth;
int windowHeight;
glm::vec2 mousePosition = glm::vec2(0.0f, 0.0f);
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


std::filesystem::path assetDirectory(){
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

    BoidDebugWindow::init(window);
    return window;
}
