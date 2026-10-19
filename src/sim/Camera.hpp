#pragma once

#include <algorithm>

#include "sim/Frame.hpp"
#include "sim/Jungle.hpp"
#include "sim/Snake.hpp"

namespace snakecraft {

// Follow camera. Built only from forwardFromYaw so the view cannot pick a second heading.
// Sits about 1.1 m behind the middle of the body and looks at the head.
struct CameraPose {
    Vec3 eye;
    Vec3 look;
};

inline CameraPose cameraPose(const Snake& snake, const Jungle& jungle, float yawOffset = 0.f)
{
    const Vec3 forward = forwardFromYaw(snake.yaw() + yawOffset);
    const float hx = snake.x();
    const float hz = snake.z();
    const float headY = jungle.height(hx, hz) + 0.08f;
    // Mid-body is behind the head, opposite forward. Yaw 0 forward is (0, 0, -1),
    // so this adds +Z and the eye ends farther +Z than the head.
    // Behind the mid-body, and off to the snake's right, so the body lies across the frame
    // instead of pointing at the lens. right = (-forward.z, 0, forward.x). Yaw 0 puts the
    // eye at +X and at a greater Z than the head.
    const float rightX = -forward.z;
    const float rightZ = forward.x;
    const float midX = hx - forward.x * 0.38f;
    const float midZ = hz - forward.z * 0.38f;
    CameraPose pose;
    pose.eye.x = midX - forward.x * 1.35f + rightX * 0.9f;
    pose.eye.z = midZ - forward.z * 1.35f + rightZ * 0.9f;
    const float ground = jungle.height(pose.eye.x, pose.eye.z);
    pose.eye.y = std::max(ground + 0.22f, headY + 0.34f);
    pose.look.x = hx;
    pose.look.y = headY + 0.03f;
    pose.look.z = hz;
    return pose;
}

} // namespace snakecraft
