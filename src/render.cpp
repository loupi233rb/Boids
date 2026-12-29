#include "render.h"
#include "shape.h"
#include <algorithm>
#include <iterator>
#include "info.h"

void Renderer::initShader(const std::filesystem::path& vertexPath, const std::filesystem::path& fragmentPath){
    shader = Shader(vertexPath, fragmentPath);
    shader.use();
}

inline void Renderer::bindDoubleBufferVBO(GLuint vao, GLuint shapevbo, GLuint shapeebo, GLuint instancevbo){
    glBindBuffer(GL_ARRAY_BUFFER, shapevbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(bird_shape), bird_shape, GL_STATIC_DRAW);
    // Shape EBO
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, shapeebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(bird_shape_indices), bird_shape_indices, GL_STATIC_DRAW);
    // Instance VBO
    glBindBuffer(GL_ARRAY_BUFFER, instancevbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)sizeof(birdInstance) * instances.size(), nullptr, GL_DYNAMIC_DRAW);
    // Vertex attributes
    glBindVertexArray(vao);
    // 鸟形状属性，位置0
    glBindBuffer(GL_ARRAY_BUFFER, shapevbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (const void*)0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, shapeebo);
    // Instance attributes
    glBindBuffer(GL_ARRAY_BUFFER, instancevbo);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(birdInstance), (void*)offsetof(birdInstance, wingSpan));
    glEnableVertexAttribArray(1);
    glVertexAttribDivisor(1, 1);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(birdInstance), (void*)offsetof(birdInstance, color));
    glEnableVertexAttribArray(2);
    glVertexAttribDivisor(2, 1);
    int attrLoc = 3; 
    for (int i = 0; i < 4; ++i) {
        glVertexAttribPointer(attrLoc+i, 4, GL_FLOAT, GL_FALSE, sizeof(birdInstance), (void*)(offsetof(birdInstance, model) + i * sizeof(glm::vec4)));
        glEnableVertexAttribArray(attrLoc+i);
        glVertexAttribDivisor(attrLoc+i, 1);
    }
    glBindVertexArray(0);
}

void Renderer::initBuffers(){
    // Generate and bind VAO, VBO, EBO, instance VBO
    glGenVertexArrays(2, VAO);
    glGenBuffers(1, &shapeVBO);
    glGenBuffers(1, &shapeEBO);
    glGenBuffers(2, instanceVBO);
    bindDoubleBufferVBO(VAO[0], shapeVBO, shapeEBO, instanceVBO[0]);
    bindDoubleBufferVBO(VAO[1], shapeVBO, shapeEBO, instanceVBO[1]);
}

inline float wrapPi(float a){
    while (a >  glm::pi<float>()) a -= 2*glm::pi<float>();
    while (a < -glm::pi<float>()) a += 2*glm::pi<float>();
    return a;
}

inline float lerpAngle(float a, float b, float t){
    float d = wrapPi(b - a);     // 最短角差
    return a + d * t;
}

void Renderer::updateInstances(){
    if (!flockStateBuffer.read(snapshot)) return;
    const auto now = std::chrono::steady_clock::now();
    const auto elapsed = now - snapshot.capTime;
    const float t = std::clamp(float(std::chrono::duration<double>(elapsed).count() / eset.DT), 0.0f, 1.0f);
    // 按真实帧间隔限制翼尖转动。首帧、鸟数变化或长时间暂停后直接对齐。
    const float frameSeconds = std::chrono::duration<float>(now - lastUpdate).count();
    const bool continuous = displayedAngles.size() == snapshot.cur.size() && frameSeconds < 0.2f;
    const float maxTurn = glm::radians(900.0f) * frameSeconds;
    lastUpdate = now;
    displayedAngles.resize(snapshot.cur.size());
    bankAngles.resize(snapshot.cur.size());
    const double seconds = std::chrono::duration<double>(now-flightStart).count();
    const float response = 1.f - std::exp(-frameSeconds / 0.12f);
    instances.resize(snapshot.cur.size());
    for(size_t i=0;i<instances.size();i++){
        const auto& prev = snapshot.prev[i];
        const auto& cur = snapshot.cur[i];
        glm::mat4 model = glm::mat4(1.0f);
        float theta = std::atan2(cur.velocity.y, cur.velocity.x);
        float prevTheta = std::atan2(prev.velocity.y, prev.velocity.x);
        theta = lerpAngle(prevTheta, theta, t);
        if (continuous && frameSeconds > 0.f) {
            const float angle = displayedAngles[i];
            const float turn = std::clamp(wrapPi(theta - angle), -maxTurn, maxTurn);
            theta = angle + turn;
            const float targetBank = std::clamp(turn / frameSeconds * 0.08f, -0.4f, 0.4f);
            bankAngles[i] += (targetBank - bankAngles[i]) * response;
        } else {
            bankAngles[i] = 0.f;
        }
        instances[i].wingSpan = wingProjection(i, seconds, bankAngles[i]);
        displayedAngles[i] = wrapPi(theta);
        glm::vec2 interpPos = prev.position * (1.0f - t) + cur.position * t;
        model = glm::translate(model, glm::vec3(interpPos.x, interpPos.y, 0.0f));
        model = glm::rotate(model, theta, glm::vec3(0.0f, 0.0f, 1.0f));
        float scale = 10.0f;
        model = glm::scale(model, glm::vec3(scale, scale, 1.0f));
        instances[i].model = model;
        instances[i].color = glm::vec4(glm::mix(prev.color, cur.color, t), 1.0f);
    }
}

bool Renderer::drawFrame(){
    if(instances.empty()) return false;
    auto frameCamera = readInput().camera;
    const int frameW = frameCamera._camera_screenWidth;
    const int frameH = frameCamera._camera_screenHeight;
    if(frameW <=0 || frameH <=0) return false;
    glViewport(0,0,frameW,frameH);
    glClearColor(0.6f, 0.6f, 0.6f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    shader.use();
    view = frameCamera.getViewMatrix();
    projection = frameCamera.getProjectionMatrix();
    shader.setMat4("view", view);
    shader.setMat4("projection", projection);
    // 本帧上传和绘制使用同一组实例数据，下一帧再轮换缓冲区。
    glBindBuffer(GL_ARRAY_BUFFER, instanceVBO[bufferIndex]);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(sizeof(birdInstance) * instances.size()), instances.data(), GL_DYNAMIC_DRAW);
    glBindVertexArray(VAO[bufferIndex]);
    // 绘制
    glDrawElementsInstanced(GL_TRIANGLES, static_cast<GLsizei>(std::size(bird_shape_indices)), GL_UNSIGNED_INT, 0, (GLsizei)instances.size());
    glBindVertexArray(0);
    bufferIndex = 1 - bufferIndex;

    BoidDebugWindow::draw(Rfrc.getFps());

    return true;
}

void Renderer::shutdown(){
    if (!shader.ID) return;
    glDeleteVertexArrays(2, VAO);
    glDeleteBuffers(1, &shapeVBO);
    glDeleteBuffers(1, &shapeEBO);
    glDeleteBuffers(2, instanceVBO);
    shader.deleteProgram();
    shader.ID = 0;
}
