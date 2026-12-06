#pragma once

#include "../Graphics/Mesh.h"
#include <cmath>

class Bullet {
public:
    glm::vec3 position;
    glm::vec3 previousPosition;
    glm::vec3 direction;
    float speed;
    float lifetime;
    bool explosive;
    int damage = 10;
    bool collided = false;
    bool sweepPending = false;
    glm::vec3 barrierNormal{ 0.f };

    Bullet(glm::vec3 position, glm::vec3 direction, float speed, float lifetime, bool explosive = false)
        : position(position), previousPosition(position), direction(direction), speed(speed), lifetime(lifetime), explosive(explosive) {}

    void update(float deltaTime) {
        if (!sweepPending) previousPosition = position;
        sweepPending = false;
        position += direction * speed * glm::min(deltaTime, glm::max(0.f, lifetime));
        lifetime -= deltaTime;
    }

    bool isExpired() const {
        return lifetime <= 0.f;
    }

    void draw(Mesh& mesh) {
        float yaw = std::atan2(-direction.x, -direction.z);
        mesh.transform = glm::translate(glm::mat4(1.f), position);
        mesh.transform = glm::rotate(mesh.transform, yaw, glm::vec3(0.f, 1.f, 0.f));
        mesh.transform = glm::scale(mesh.transform, glm::vec3(0.04f, 0.04f, 0.12f));
        mesh.draw();
    }
};
