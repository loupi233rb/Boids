#pragma once

#include "render.h"
#include "timer.h"
#include "simulation.h"
#include "camera.h"
#include "key.h"
#include "mouse.h"
#include <vector>
#include <atomic>
#include <cmath>

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <json.hpp>

class FrameRateController;
class GTimer;
class KeyManager;
class Mouse;
inline void SetMXY();
void InitialSetting();
static void glfw_error_callback(int error, const char* description);
void framebuffer_size_callback(GLFWwindow* window, int width, int height);
GLFWwindow *InitGLFW();

extern std::atomic_bool RUNNING[3];

extern Renderer renderer;

extern KeyManager keyManager;
extern Mouse mouse;

extern GLFWwindow* window;
extern int windowWidth;
extern int windowHeight;

extern FrameRateController Rfrc;
extern GTimer Lfrc;
extern GTimer Afrc;

extern glm::mat4 view;
extern glm::mat4 projection;

extern glm::vec2 mousePosition;
extern Camera2D camera;

struct InputSnapshot {
    Camera2D camera;
    std::optional<vector2> target;
};
void publishInput();
InputSnapshot readInput();
