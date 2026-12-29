#include "bird.h"
#include "simulation.h"
#include <cmath>
#include <random>
#include <algorithm>
#include <numeric>



EnvSetting eset;
BirdSetting bset;
std::vector<bird*> birds;
FlockStateBuffer flockStateBuffer;
CellGrid cellgrid;

bird::bird(float s, vector2 initV, vector2 initP){
    scale = s;
    position = initP;
    velocity = initV;
    acceleration = vector2(0.,0.);
    isCaptain = 0;
    gen = std::mt19937(std::random_device{}());
}

bird::~bird(){};



vector2 bird::getPos() const{return position;}

vector2 bird::getV() const {return velocity;}

void bird::update(CellGrid &cellgrid, const std::optional<vector2>& target){

    std::vector<bird*> sep_bird = cellgrid.getNeibors(this, "separation");
    std::vector<bird*> ali_bird = cellgrid.getNeibors(this, "alignment");
    std::vector<bird*> coh_bird = cellgrid.getNeibors(this, "cohesion");

    vector2 s = Rule::Separation(this, sep_bird) * bset.s_w;
    vector2 a = Rule::Alignment(this, ali_bird) * bset.a_w;
    vector2 c = Rule::Cohesion(this, coh_bird) * bset.c_w;
    vector2 chase = Rule::ChaseMouse(this, target);
    vector2 avoidance = Rule::AvoidBoundary(this);

    if(avoidance.length()!=0){
        s.zero();
        a.zero();
        c.zero();
    }
    if(chase.length()!=0){
        a.zero();
        c.zero();
    }

    std::normal_distribution<> ldist(0,0.5);
    std::normal_distribution<> rdist(0,M_PI/24);
    double noise = ldist(gen) * bset.noise_w;
    double force = (s + a + c + chase + avoidance).length();
    acceleration = (s + a + c + chase + avoidance).normalize().rotate(rdist(gen)) * force;
};

inline void limitPos(vector2& vec){
    if(vec.x < 0) vec.x = 0;
    if(vec.y < 0) vec.y = 0;
    if(vec.x >= eset.MX) vec.x = eset.MX - 1e-3;
    if(vec.y >= eset.MY) vec.y = eset.MY - 1e-3;
}

void bird::tick_v2_0(){
    double acc = acceleration.length();
    if(acc > bset.f_max) acceleration = acceleration.normalize() * bset.f_max;
    if(acc < bset.f_min) acceleration.zero();

    velocity += acceleration * eset.DT;
    double vel = velocity.length();
    if(vel > bset.v_max) velocity = velocity.normalize() * bset.v_max;
     
    position += velocity * eset.DT;
    limitPos(position);
    // 更新颜色
    this->RefreshColor(bset.v_max);
};

void bird::RefreshColor(double max)
{
    int r,g,b;
    double l = this->getV().length() / max;
    if(l <= 0.25){
        r = 0;
        g = int(255 * l / 0.25);
        b = 255;
    }
    else if(l <= 0.5){
        r = 0;
        g = 255;
        b = 255 - int(255 * (l-0.25) / 0.25);
    }
    else if(l <= 0.75){
        r = int(255 * (l-0.5) / 0.25);
        g = 255;
        b = 0;
    }
    else{
        r = 255;
        g = 255 - int(255 * (l-0.75) / 0.25);
        b = 0;
    }
    this->color = glm::vec3(r / 255.0f, g / 255.0f, b / 255.0f);
}

namespace Birdmath
{
    // soft inverse proportion
    double SIP(double a, double x){
        return a/(x + 1);
    };
};

namespace Rule
{
    vector2 Separation(bird* self, const std::vector<bird*> &boids){
        vector2 sep_force(0,0);
        for(auto *i: boids){
            if(i == self) continue;
            double distanceSq = self->getPos().distanceToSq(i->getPos());
            if(distanceSq < bset.s_r_sq && distanceSq > 1e-6f){
                sep_force += (self->getPos() - i->getPos()) / sqrt(distanceSq) * bset.s_r;
            }
        }
        return sep_force;
    }

    vector2 Cohesion(bird* self, const std::vector<bird*> &boids){
        vector2 coh_vector(0, 0);
        int coh_count = 0;
        for(auto *i: boids){
            if(i == self) continue;
            double distanceSq = self->getPos().distanceToSq(i->getPos());
            if(distanceSq < bset.c_r_sq && distanceSq > 1e-6f){
                coh_vector += i->getPos();
                coh_count++;
            }
        }
        if(coh_count != 0) coh_vector /= coh_count;
        return coh_vector - self->getPos();
    };

    vector2 Alignment(bird* self, const std::vector<bird*> &boids){
        vector2 ali_vector(0,0);
        int ali_count = 0;
        for(auto *i: boids){
            if(i == self) continue;
            double distanceSq = self->getPos().distanceToSq(i->getPos());
            if(distanceSq < bset.a_r_sq){
                ali_vector += i->getV();
                ali_count++;
            }
        }
        if(ali_count != 0) ali_vector /= ali_count;
        return ali_vector - self->getV() * bset.a_w;
    };

    vector2 ChaseMouse(bird* self, const std::optional<vector2>& target){
        if (!target) return {};
        vector2 offset = *target - self->getPos();
        // 鼠标半径、距离和近区衰减均使用世界坐标的线性单位。
        const float distance = offset.length();
        if (distance > 1.5f * bset.mouse_r) return offset;
        if (distance >= 0.5f * bset.mouse_r) return offset.rotate(M_PI_2);
        return offset.normalize() * -Birdmath::SIP(bset.mouse_r, distance);
    };

    vector2 AvoidBoundary(bird* self){
        vector2 boundary_force;
        if(self->getPos().x < eset.BOUNDARY) boundary_force.x += (eset.BOUNDARY - self->getPos().x)/eset.BOUNDARY;
        if(self->getPos().x > eset.MX-eset.BOUNDARY) boundary_force.x -= (self->getPos().x-(eset.MX-eset.BOUNDARY))/eset.BOUNDARY;
        if(self->getPos().y < eset.BOUNDARY) boundary_force.y += (eset.BOUNDARY - self->getPos().y)/eset.BOUNDARY;
        if(self->getPos().y > eset.MY-eset.BOUNDARY) boundary_force.y -= (self->getPos().y - (eset.MY-eset.BOUNDARY))/eset.BOUNDARY;
        return boundary_force.normalize() * eset.BOUNDARY_FORCE;
    }
}

void cellnet::initialize(float size) {
    radius = size;
    rows = int(std::ceil(eset.MX / radius));
    cols = int(std::ceil(eset.MY / radius));
    offsets.resize(size_t(rows) * cols + 1);
}

size_t cellnet::index(const bird* b) const {
    const auto p = b->getPos();
    return size_t(p.x / radius) * cols + size_t(p.y / radius);
}

void cellnet::rebuild(const std::vector<bird*>& flock) {
    // Prefix sums give cell ends. Fill backwards to preserve insertion order
    // and turn those ends into starts without a second array of cursors.
    std::fill(offsets.begin(), offsets.end(), 0);
    entries.resize(flock.size());
    for (auto* b : flock) ++offsets[index(b)];
    std::partial_sum(offsets.begin(), offsets.end(), offsets.begin());
    for (auto it=flock.rbegin(); it!=flock.rend(); ++it)
        entries[--offsets[index(*it)]] = *it;
}

void CellGrid::Initialize(){
    sepnet.initialize(bset.s_r);
    alinet.initialize(bset.a_r);
    cohnet.initialize(bset.c_r);
}

void CellGrid::refresh(){
    sepnet.rebuild(birds);
    alinet.rebuild(birds);
    cohnet.rebuild(birds);
}

std::vector<bird*> CellGrid::getNeibors(bird* self, const std::string &type){
    const cellnet* grid = nullptr;
    if (type == "separation") grid = &sepnet;
    else if (type == "alignment") grid = &alinet;
    else if (type == "cohesion") grid = &cohnet;
    else return {};
    const auto p = self->getPos();
    const int row = int(p.x / grid->radius), col = int(p.y / grid->radius);
    std::vector<bird*> neighbors;
    for (int r=std::max(0,row-1); r<=std::min(grid->rows-1,row+1); ++r) {
        const size_t base = size_t(r) * grid->cols;
        const auto begin = grid->offsets[base + std::max(0, col-1)];
        const auto end = grid->offsets[base + std::min(grid->cols, col+2)];
        neighbors.insert(neighbors.end(), grid->entries.begin()+begin, grid->entries.begin()+end);
    }
    return neighbors;
}

void FlockStateBuffer::init(int size)
{
    std::lock_guard<std::mutex> lock(mutex);
    state.prev.resize(size);
    state.cur.resize(size);
    isReady = false;
}

void FlockStateBuffer::capture(const std::vector<bird*> &birds)
{
    std::lock_guard<std::mutex> lock(mutex);
    state.prev.swap(state.cur);
    state.cur.resize(birds.size());
    for(size_t i=0; i<birds.size(); i++){
        state.cur[i] = {birds[i]->getPos(), birds[i]->getV(), birds[i]->color};
    }
    if (!isReady || state.prev.size() != state.cur.size()) state.prev = state.cur;
    state.capTime = std::chrono::steady_clock::now();
    isReady = true;
}

bool FlockStateBuffer::read(FlockSnapshot& snapshot) const
{
    std::lock_guard<std::mutex> lock(mutex);
    if (!isReady) return false;
    snapshot = state;
    return true;
}
