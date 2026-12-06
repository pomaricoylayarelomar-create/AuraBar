#pragma once
#include <cmath>
#include <algorithm>

// Oscilador armónico amortiguado para animaciones orgánicas estilo macOS a 120-165 Hz
struct Spring {
    float value = 0.0f;
    float target = 0.0f;
    float velocity = 0.0f;
    float stiffness = 260.0f;
    float damping = 24.0f;

    Spring() = default;
    Spring(float init, float k = 260.0f, float c = 24.0f)
        : value(init), target(init), stiffness(k), damping(c) {}

    bool Update(float dt) {
        dt = std::clamp(dt, 0.001f, 0.033f);
        float force = stiffness * (target - value) - damping * velocity;
        velocity += force * dt;
        value += velocity * dt;
        if (std::fabs(target - value) < 0.05f && std::fabs(velocity) < 0.05f) {
            value = target;
            velocity = 0.0f;
            return false;
        }
        return true;
    }

    bool IsSettled() const {
        return std::fabs(target - value) < 0.05f && std::fabs(velocity) < 0.05f;
    }
};
