#include "CollisionSystem.h"
#include "Collision.h"
#include "Map.h"
#include "LowPolyTank.h"
#include "EnemyManager.h"
#include "Bullet.h"
#include <cmath>

CollisionSystem::CollisionSystem(const Map& map, LowPolyTank& tank, EnemyManager& enemies,
    std::vector<Bullet>& bullets, const Mesh& bulletMesh)
    : map(map), tank(tank), enemies(enemies), bullets(bullets), bulletMesh(bulletMesh) {}

bool CollisionSystem::canTankOccupy(const glm::vec3& position, float radius) const {
    for (const MapBoundary& boundary : map.getBoundaries()) {
        if (collidesCircleBox(position, radius, boundary.position, boundary.collider.halfSize)) return false;
    }
    const Collider& shape = map.getBarrierCollider();
    if (shape.type != ColliderType::Box) return true;
    for (const glm::vec3& center : map.getBarrierPositions()) {
        if (collidesCircleBox(position, radius, center, shape.halfSize)) return false;
    }
    return true;
}

void CollisionSystem::resolveTank(const glm::vec3& previous) {
    const Collider& shape = tank.getCollider();
    if (shape.type != ColliderType::Circle) return;
    glm::vec3 movement = glm::vec3(tank.transform[3]) - previous;
    int steps = glm::max(1, static_cast<int>(std::ceil(glm::length(glm::vec2(movement.x, movement.z)) / 0.1f)));
    glm::vec3 step = movement / static_cast<float>(steps), position = previous;
    for (int i = 0; i < steps; ++i) {
        glm::vec3 candidate = position;
        candidate.x += step.x;
        if (canTankOccupy(candidate, shape.radius)) position.x = candidate.x;
        candidate = position;
        candidate.z += step.z;
        if (canTankOccupy(candidate, shape.radius)) position.z = candidate.z;
    }
    tank.transform[3].x = position.x;
    tank.transform[3].z = position.z;
    tank.syncTopLightPosition();
}

glm::vec3 CollisionSystem::moveEnemy(const glm::vec3& previous, const glm::vec3& target, float radius) const {
    const Collider& wall = map.getBarrierCollider();
    if (wall.type != ColliderType::Box) return target;

    glm::vec3 movement = target - previous;
    int steps = glm::max(1, static_cast<int>(std::ceil(glm::length(glm::vec2(movement.x, movement.z)) / 0.1f)));
    glm::vec3 step = movement / static_cast<float>(steps);
    glm::vec3 position = previous;
    auto canMove = [&](const glm::vec3& candidate) {
        for (const glm::vec3& center : map.getBarrierPositions()) {
            if (collidesCircleBox(candidate, radius, center, wall.halfSize)) return false;
        }
        return true;
    };
    for (int i = 0; i < steps; ++i) {
        glm::vec3 candidate = position;
        candidate.x += step.x;
        if (canMove(candidate)) position.x = candidate.x;
        candidate = position;
        candidate.z += step.z;
        if (canMove(candidate)) position.z = candidate.z;
    }
    return position;
}

void CollisionSystem::resolveEnemies() {
    // 스폰 지점은 맵 바깥, 맵 경계는 제한하지 않고 배리어만 검사
    for (Enemy* enemy : enemies.pool) {
        if (!enemy->active) continue;
        const Collider& shape = enemy->getJoint("torso")->mesh->collider;
        if (shape.type == ColliderType::Circle) {
            enemy->position = moveEnemy(enemy->previousPosition, enemy->position, shape.radius);
        }
    }
    for (size_t i = 0; i < enemies.pool.size(); ++i) {
        Enemy* a = enemies.pool[i];
        if (!a->active) continue;
        const Collider& aShape = a->getJoint("torso")->mesh->collider;
        if (aShape.type != ColliderType::Circle) continue;
        for (size_t j = i + 1; j < enemies.pool.size(); ++j) {
            Enemy* b = enemies.pool[j];
            if (!b->active) continue;
            const Collider& bShape = b->getJoint("torso")->mesh->collider;
            if (bShape.type != ColliderType::Circle) continue;
            glm::vec3 diff = a->position - b->position;
            diff.y = 0.f;
            float minDistance = aShape.radius + bShape.radius;
            float distanceSquared = glm::dot(diff, diff);
            if (distanceSquared >= minDistance * minDistance) continue;
            float distance = std::sqrt(distanceSquared);
            glm::vec3 direction = distance > 1e-4f ? diff / distance : glm::vec3(1.f, 0.f, 0.f);
            glm::vec3 push = direction * ((minDistance - distance) * 0.5f);
            a->position = moveEnemy(a->position, a->position + push, aShape.radius);
            b->position = moveEnemy(b->position, b->position - push, bShape.radius);
        }
    }
    // 겹침 해소로 바뀐 위치를 이번 프레임의 그리기 위치에도 반영
    for (Enemy* enemy : enemies.pool) {
        if (!enemy->active) continue;
        enemy->transform[3].x = enemy->position.x;
        enemy->transform[3].z = enemy->position.z;
    }
}

void CollisionSystem::resolveBullets() {
    const Collider& bulletShape = bulletMesh.collider;
    if (bulletShape.type != ColliderType::Circle) return;
    const Collider& wall = map.getBarrierCollider();
    for (Bullet& bullet : bullets) {
        float closest = 2.f, time;
        Enemy* hitEnemy = nullptr;
        bool hitBoundary = false;
        const float halfWidth = Map::totalWidth * 0.5f;
        const float halfDepth = Map::totalDepth * 0.5f;
        // 포신이 이미 맵 밖에 있는 경우에도 경계에서 충돌시킨다.
        if (std::abs(bullet.previousPosition.x) > halfWidth ||
            std::abs(bullet.previousPosition.z) > halfDepth) {
            closest = 0.f;
            hitBoundary = true;
        }
        else {
            for (const MapBoundary& boundary : map.getBoundaries()) {
                if (segmentBox(bullet.previousPosition, bullet.position,
                    boundary.position, boundary.collider.halfSize, time) && time < closest) {
                    closest = time;
                    hitBoundary = true;
                }
            }
        }
        if (wall.type == ColliderType::Box) {
            for (const glm::vec3& center : map.getBarrierPositions()) {
                if (segmentBox(bullet.previousPosition, bullet.position, center, wall.halfSize, time) && time < closest) {
                    closest = time;
                    hitEnemy = nullptr;
                    hitBoundary = false;
                }
            }
        }
        for (Enemy* enemy : enemies.pool) {
            if (!enemy->active) continue;
            const Collider& shape = enemy->getJoint("torso")->mesh->collider;
            if (shape.type != ColliderType::Circle) continue;
            if (segmentCircle(bullet.previousPosition, bullet.position, enemy->position,
                bulletShape.radius + shape.radius, time) && time < closest) {
                closest = time;
                hitEnemy = enemy;
                hitBoundary = false;
            }
        }
        if (closest <= 1.f) {
            bullet.position = glm::mix(bullet.previousPosition, bullet.position, closest);
            if (hitBoundary) {
                bullet.position.x = glm::clamp(bullet.position.x, -halfWidth, halfWidth);
                bullet.position.z = glm::clamp(bullet.position.z, -halfDepth, halfDepth);
            }
            bullet.collided = true;
            if (hitEnemy && !bullet.explosive) enemies.damageEnemy(*hitEnemy, 10);
        }
    }
}

void CollisionSystem::damageExplosion(const glm::vec3& position, float radius, int damage) {
    for (Enemy* enemy : enemies.pool) {
        if (!enemy->active) continue;
        const Collider& shape = enemy->getJoint("torso")->mesh->collider;
        if (shape.type != ColliderType::Circle) continue;
        glm::vec2 difference(enemy->position.x - position.x, enemy->position.z - position.z);
        float reach = radius + shape.radius;
        if (glm::dot(difference, difference) <= reach * reach)
            enemies.damageEnemy(*enemy, damage);
    }
}

int CollisionSystem::playerContact() {
    int damage = 0;
    const Collider& player = tank.getCollider();
    if (player.type != ColliderType::Circle) return 0;
    glm::vec3 playerPos(tank.transform[3]);
    for (Enemy* enemy : enemies.pool) {
        if (!enemy->active || enemy->contactCooldown > 0.f) continue;
        const Collider& shape = enemy->getJoint("torso")->mesh->collider;
        if (shape.type != ColliderType::Circle) continue;
        glm::vec2 diff(playerPos.x - enemy->position.x, playerPos.z - enemy->position.z);
        float reach = player.radius + shape.radius * 1.6f;
        if (glm::dot(diff, diff) <= reach * reach) {
            damage += enemies.contactDamage;
            enemy->contactCooldown = enemies.contactInterval;
        }
    }
    return damage;
}

int CollisionSystem::update(const glm::vec3& previousTankPosition) {
    resolveTank(previousTankPosition);
    resolveEnemies();
    resolveBullets();
    return playerContact();
}
