#pragma once

#define _USE_MATH_DEFINES

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/norm.hpp>
#include <vector>
#include <array>
#include <cmath>
#include <random>
#include <chrono>
#include <mutex>
#include <optional>


class bird;
class CellGrid;
struct EnvSetting;
struct BirdSetting;


struct vector2 : glm::vec2 {
    using glm::vec2::vec;
    vector2():glm::vec2(0.0f, 0.0f){};
    vector2(float x, float y) : glm::vec2(x,y){};
    vector2(const glm::vec2& vec) : glm::vec2(vec) {}
    glm::vec2 v() const { return static_cast<glm::vec2>(*this); };

    vector2 limit(float maxForce) {
        if(length() <= maxForce) return *this;
        else{
            *this = glm::normalize(this->v()) * maxForce;
            return *this;
        } ;
    };
    float distanceToSq(const vector2& other) {
        return glm::length2(this->v() - other.v());
    };
    float length() const {
        return glm::length(this->v());
    }
    vector2 rotate(float theta) {
        float rx = x*cos(theta)-y*sin(theta);
        float ry = x*sin(theta)+y*cos(theta);
        x = rx;
        y = ry;
        return *this;
    };
    vector2 normalize() {
        if (length() <= 10e-8) return *this;
        *this = glm::normalize(this->v());
        return *this;
    };
    void print() {
        printf("(%f, %f)",x,y);
    };
    void zero() {
        *this = glm::vec2(0.0f, 0.0f);
    };

    vector2 operator*(float scalar) const {
        return vector2(this->x * scalar, this->y * scalar);
    }
    vector2 operator/(float scalar) const {
        return vector2(this->x / scalar, this->y / scalar);
    }
    vector2 operator+(const vector2& other) const {
        return vector2(this->x + other.x, this->y + other.y);
    }
    vector2 operator-(const vector2& other) const {
        return vector2(this->x - other.x, this->y - other.y);
    }
    vector2& operator+=(const vector2& other) {
        this->x += other.x;
        this->y += other.y;
        return *this;
    }
    vector2& operator-=(const vector2& other) {
        this->x -= other.x;
        this->y -= other.y;
        return *this;
    }
    vector2& operator*=(float scalar) {
        this->x *= scalar;
        this->y *= scalar;
        return *this;
    }
    vector2& operator/=(float scalar) {
        this->x /= scalar;
        this->y /= scalar;
        return *this;
    }
};



class bird{
private:
    float scale;  //大小
    vector2 position;
    vector2 velocity;
    vector2 acceleration;
    bool isCaptain;
    std::mt19937 gen;
public:
    glm::vec3 color;
    bird(float s, vector2 initV, vector2 initP);
    ~bird();
    vector2 getPos() const;
    vector2 getV() const;
    void update(CellGrid &cellgrid, const std::optional<vector2>& target);
    void tick_v2_0();
    void RefreshColor(double max);
};

struct birdInstance{
    glm::vec4 color;
    glm::mat4 model;
};

struct NeighborBatch {
    using Iterator = std::vector<bird*>::const_iterator;
    Iterator first, last;
    Iterator begin() const { return first; }
    Iterator end() const { return last; }
};

// One contiguous stretch per neighboring row, valid until the next grid refresh.
using Neighborhood = std::array<NeighborBatch, 3>;
enum class Interaction { Separation, Alignment, Cohesion };

namespace Rule
{
    vector2 Separation(bird* self, const Neighborhood& batches);
    vector2 Cohesion(bird* self, const Neighborhood& batches);
    vector2 Alignment(bird* self, const Neighborhood& batches);
    vector2 ChaseMouse(bird* self, const std::optional<vector2>& target);
    vector2 AvoidBoundary(bird* self);
}

struct cellnet{
    int rows;
    int cols;
    float radius;
    std::vector<size_t> offsets;
    std::vector<bird*> entries;
    void initialize(float size);
    size_t index(const bird* b) const;
    void rebuild(const std::vector<bird*>& flock);
};

class CellGrid{
private:
    cellnet sepnet;
    cellnet alinet;
    cellnet cohnet;
public:
    void Initialize();
    void refresh();
    Neighborhood neighbors(const bird* self, Interaction type) const;
};

struct birdState{
    vector2 position;
    vector2 velocity;
    glm::vec3 color;
};

struct FlockSnapshot {
    std::vector<birdState> prev;
    std::vector<birdState> cur;
    std::chrono::steady_clock::time_point capTime;
};

class FlockStateBuffer{
    mutable std::mutex mutex;
    FlockSnapshot state;
    bool isReady = false;
public:
    void init(int size);
    void capture(const std::vector<bird*> &birds);
    bool read(FlockSnapshot& snapshot) const;
};
