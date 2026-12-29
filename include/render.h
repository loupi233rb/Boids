#pragma once

#include "bird.h"
#include "shader.h"

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <vector>

struct birdInstance {
    glm::vec4 color;
    glm::mat4 model;
    glm::vec2 wingSpan;
};

class Renderer {
private:
    GLuint VAO[2];
    GLuint shapeVBO, shapeEBO;
    GLuint instanceVBO[2];
    int bufferIndex = 0;
    std::vector<birdInstance> instances;
    std::vector<float> displayedAngles;
    std::vector<float> bankAngles;
    const std::chrono::steady_clock::time_point flightStart = std::chrono::steady_clock::now();
    std::chrono::steady_clock::time_point lastUpdate{};
    FlockSnapshot snapshot;
public:
    Shader shader;
    void shutdown();
    void initShader(const std::filesystem::path& vertexPath, const std::filesystem::path& fragmentPath);
    void initBuffers();
    void updateInstances();
    void bindDoubleBufferVBO(GLuint vao, GLuint shapeVBO, GLuint shapeEBO, GLuint instanceVBO);
    bool drawFrame();
};
