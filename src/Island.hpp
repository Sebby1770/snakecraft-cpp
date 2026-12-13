#pragma once

#include "Raster.hpp"
#include "Survival.hpp"

namespace snakecraft::wild {

class Island {
public:
    explicit Island(Canvas& canvas);
    void draw(const Survival& game, float time, float yaw, float zoom, bool preview = false);
    void effect(Event type, Vec3 pos, float time);
    void reset() { bursts_.clear(); }
    static float nightLevel(float phase);

private:
    struct Patch {
        Vec3 a, b, c;
        Color color;
    };
    struct Herb {
        Vec3 pos;
        float size, angle;
        int type;
    };
    struct Burst {
        Vec3 p;
        float time;
        Color color;
    };
    void landscape();
    void sky();
    void foliage();
    void tree(Vec3 p, float size, int style);
    void fruit(Vec3 p, float size, bool gold);
    void crystal(Vec3 p, float size);
    void rock(Vec3 p, float size);
    void fire(Vec3 p, float size);
    void wolf(const Wolf& wolf);
    void snake(const std::vector<Vec3>& body, float yaw, bool shield, bool hit);
    void shadows(const Survival& game);
    void showcase();
    void particles();

    Raster r;
    float time_ = 0;
    bool preview_ = false;
    std::vector<Patch> ground_;
    std::vector<Herb> herbs_;
    std::vector<Burst> bursts_;
};

} // namespace snakecraft::wild
