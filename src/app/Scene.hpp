#pragma once

namespace snakecraft {

class Run;

class Scene {
public:
    Scene();
    ~Scene();
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    void draw(const Run& run, float drawTime, bool wheel, bool paused, float orbit, int bestScore);

private:
    struct Gpu;
    Gpu* gpu_ = nullptr;
};

} // namespace snakecraft
