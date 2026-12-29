#include "simulation.h"
#include <algorithm>
#include <utility>
#include <iostream>
#include <stdexcept>

namespace {
void check(bool ok) {
    if (!ok) throw std::runtime_error("Simulation regression");
}

void run(int count, bool benchmark) {
    eset.MX = count * 16 / 10;
    eset.MY = count * 9 / 10;
    eset.DT = 0.05;
    bset.a_r = 150;
    bset.c_r = 80;
    bset.s_r_sq = bset.s_r*bset.s_r;
    bset.a_r_sq = bset.a_r*bset.a_r;
    bset.c_r_sq = bset.c_r*bset.c_r;
    bset.c_w = 2;
    std::vector<bird> flock;
    flock.reserve(count);
    std::mt19937 rng(42);
    for (int i=0; i<count; ++i) {
        vector2 pos(float(rng()%eset.MX), float(rng()%eset.MY));
        if (i<4) pos = {float((i%2)*(eset.MX-1)), float((i/2)*(eset.MY-1))};
        flock.emplace_back(3, vector2{12, -8}, pos);
        birds.push_back(&flock.back());
    }
    CellGrid grid;
    grid.Initialize();
    grid.refresh();
    // Independent reference in cell order, preserving insertion order inside a cell.
    if (!benchmark) {
        for (auto [name, radius] : {std::pair{Interaction::Separation, bset.s_r},
                                    std::pair{Interaction::Alignment, bset.a_r},
                                    std::pair{Interaction::Cohesion, bset.c_r}}) {
            for (auto* self : birds) {
                std::vector<bird*> expected;
                const auto p = self->getPos();
                for (int x=int(p.x/radius)-1; x<=int(p.x/radius)+1; ++x)
                    for (int y=int(p.y/radius)-1; y<=int(p.y/radius)+1; ++y)
                        for (auto* candidate : birds) {
                            const auto q = candidate->getPos();
                            if (int(q.x/radius)==x && int(q.y/radius)==y)
                                expected.push_back(candidate);
                        }
                std::vector<bird*> actual;
                for (const auto& batch : grid.neighbors(self, name))
                    actual.insert(actual.end(), batch.begin(), batch.end());
                check(expected == actual);
            }
        }
        for (auto* b : birds) b->tick_v2_0();
        FlockStateBuffer buffer;
        buffer.init(count);
        buffer.capture(birds);
        FlockSnapshot s;
        check(buffer.read(s) && s.cur.size()==birds.size());
        for (size_t i=0; i<s.cur.size(); ++i)
            check(s.prev[i].position==s.cur[i].position && s.cur[i].position==birds[i]->getPos());
    }
    using Clock = std::chrono::steady_clock;
    std::vector<double> times;
    for (int i=-5; i<(benchmark ? 50 : 1); ++i) {
        const auto t = Clock::now();
        grid.refresh();
        for (auto* b : birds) b->update(grid, std::nullopt);
        if (i>=0) times.push_back(std::chrono::duration<double,std::milli>(Clock::now()-t).count());
    }
    std::sort(times.begin(), times.end());
    std::cout << count << " birds, AI median " << times[times.size()/2]
              << " ms, p95 " << times[times.size()*95/100] << " ms\n";
    birds.clear();
}
}

int main(int argc, char** argv) {
    const bool bench = argc==2 && std::string(argv[1])=="--bench";
    if (bench) {
        for (int count : {50, 1000, 5000, 10000}) run(count, true);
    } else {
        run(50, false);
        run(500, false);
    }
}
