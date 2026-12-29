#pragma once


#include "bird.h"
#include "shader.h"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <vector>

class birdInstance;

class Renderer {
private:
    GLuint VAO[2];
    GLuint shapeVBO, shapeEBO;
    GLuint instanceVBO[2];
    int bufferIndex = 0;
    std::vector<birdInstance> instances;
    std::vector<float> displayedAngles;
    std::chrono::steady_clock::time_point lastUpdate{};
    FlockSnapshot snapshot;
public:
    Shader shader;
    ~Renderer();
    void initShader(const std::filesystem::path& vertexPath, const std::filesystem::path& fragmentPath);
    void initBuffers();
    void updateInstances();
    void bindDoubleBufferVBO(GLuint vao, GLuint shapeVBO, GLuint shapeEBO, GLuint instanceVBO);
    bool drawFrame();
};

namespace BoidDebugWindow{
    void update();
    void draw(double fps);
}
