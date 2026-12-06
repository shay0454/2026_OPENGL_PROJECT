#include "CollisionSystem.h"
#include "Collision.h"
#include "../Game/Map.h"
#include "../Game/LowPolyTank.h"
#include "../Game/EnemyManager.h"
#include "../Game/Bullet.h"
#include "../Game/Boss.h"
#include "../global.h"
#include <cmath>
#include <glm/gtc/constants.hpp>

CollisionSystem::CollisionSystem(const Map& map, LowPolyTank& tank, EnemyManager& enemies,
    std::vector<Bullet>& bullets, const Mesh& bulletMesh)
    : map(map), tank(tank), enemies(enemies), bullets(bullets), bulletMesh(bulletMesh) {}

CollisionSystem::~CollisionSystem() { delete debugMesh; }

bool CollisionSystem::canTankOccupy(const glm::vec3& position, float radius) const {
    for (const MapBoundary& boundary : map.getBoundaries()) {
        if (collidesCircleBox(position, radius, boundary.position, boundary.collider.halfSize)) return false;
    }
    const Collider& shape = map.getBarrierCollider();
    if (shape.type != ColliderType::Box) return true;
    for (const glm::vec3& center : map.getBarrierPositions()) {
        if (collidesCircleBox(position, radius, center, shape.halfSize)) return false;
    }
    if (boss && boss->blocks(position, radius)) return false;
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
        bool hitBoss = false;
        bool hitBoundary = false;
        bool hitBarrier = false;
        glm::vec3 barrierCenter(0.f);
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
                    hitBarrier = true;
                    barrierCenter = center;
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
                hitBarrier = false;
            }
        }
        if (boss && boss->isAlive() &&
            segmentCircle(bullet.previousPosition, bullet.position, boss->getPosition(),
                bulletShape.radius + boss->getRadius(), time) && time < closest) {
            closest = time;
            hitEnemy = nullptr;
            hitBoundary = false;
            hitBarrier = false;
            hitBoss = true;
        }
        if (closest <= 1.f) {
            bullet.position = glm::mix(bullet.previousPosition, bullet.position, closest);
            if (hitBoundary) {
                bullet.position.x = glm::clamp(bullet.position.x, -halfWidth, halfWidth);
                bullet.position.z = glm::clamp(bullet.position.z, -halfDepth, halfDepth);
            }
            if (hitBarrier) {
                // 충돌 지점에서 가장 가까운 배리어 면의 바깥 방향을 저장한다.
                glm::vec2 local(bullet.position.x - barrierCenter.x, bullet.position.z - barrierCenter.z);
                float distanceX = std::abs(std::abs(local.x) - wall.halfSize.x);
                float distanceZ = std::abs(std::abs(local.y) - wall.halfSize.y);
                if (distanceX < distanceZ)
                    bullet.barrierNormal = { local.x < 0.f ? -1.f : 1.f, 0.f, 0.f };
                else
                    bullet.barrierNormal = { 0.f, 0.f, local.y < 0.f ? -1.f : 1.f };
            }
            bullet.collided = true;
            if (hitEnemy && !bullet.explosive) enemies.damageEnemy(*hitEnemy, bullet.damage);
            if (hitBoss && !bullet.explosive) boss->takeDamage(bullet.damage);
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
    if (boss && boss->isAlive()) {
        glm::vec3 bossPos = boss->getPosition();
        glm::vec2 difference(bossPos.x - position.x, bossPos.z - position.z);
        float reach = radius + boss->getRadius();
        if (glm::dot(difference, difference) <= reach * reach) boss->takeDamage(damage);
    }
}

void CollisionSystem::drawDebug() {
    std::vector<Vertex> vertices;
    auto addLine = [&](const glm::vec3& start, const glm::vec3& end) {
        Vertex vertex{};
        vertex.Normal = { 0.f, 1.f, 0.f };
        vertex.position = start;
        vertices.push_back(vertex);
        vertex.position = end;
        vertices.push_back(vertex);
    };
    auto addShape = [&](const glm::vec3& position, const Collider& collider) {
        const float y = 0.04f;
        if (collider.type == ColliderType::Box) {
            float x = position.x, z = position.z;
            float halfX = collider.halfSize.x, halfZ = collider.halfSize.y;
            glm::vec3 corners[] = {
                { x - halfX, y, z - halfZ }, { x + halfX, y, z - halfZ },
                { x + halfX, y, z + halfZ }, { x - halfX, y, z + halfZ }
            };
            for (int i = 0; i < 4; i++) addLine(corners[i], corners[(i + 1) % 4]);
        }
        else if (collider.type == ColliderType::Circle) {
            const int segments = 32;
            for (int i = 0; i < segments; i++) {
                float a = glm::two_pi<float>() * i / segments;
                float b = glm::two_pi<float>() * (i + 1) / segments;
                addLine({ position.x + std::cos(a) * collider.radius, y, position.z + std::sin(a) * collider.radius },
                    { position.x + std::cos(b) * collider.radius, y, position.z + std::sin(b) * collider.radius });
            }
        }
    };

    for (const MapBoundary& boundary : map.getBoundaries()) addShape(boundary.position, boundary.collider);
    for (const glm::vec3& position : map.getBarrierPositions()) addShape(position, map.getBarrierCollider());
    addShape(glm::vec3(tank.transform[3]), tank.getCollider());
    for (Enemy* enemy : enemies.pool) {
        if (enemy->active) addShape(enemy->position, enemy->getJoint("torso")->mesh->collider);
    }
    for (const Bullet& bullet : bullets) addShape(bullet.position, bulletMesh.collider);
    if (boss && boss->isVisible()) addShape(boss->getPosition(), Collider::circle(boss->getRadius()));
    if (vertices.empty()) return;

    if (!debugMesh) {
        debugMesh = new Mesh(vertices, {}, {});
        // 조명이 어두워도 기존 셰이더에서 선을 구분할 수 있게 한다.
        debugMesh->color = { 0.f, 30.f, 0.f };
    }
    else {
        debugMesh->vertices = vertices;
        debugMesh->updateBuffer();
    }
    glm::mat4 transform(1.f);
    glUniformMatrix4fv(modelLocation, 1, GL_FALSE, &transform[0][0]);
    glUniform1i(useTextureLocation, GL_FALSE);
    glUniform3fv(glGetUniformLocation(shaderProgramID, "faceColor"), 1, &debugMesh->color[0]);
    glUniform1f(glGetUniformLocation(shaderProgramID, "opacity"), debugMesh->opacity);
    GLint previousDepthFunc;
    glGetIntegerv(GL_DEPTH_FUNC, &previousDepthFunc);
    glDepthFunc(GL_ALWAYS);
    glBindVertexArray(debugMesh->VAO);
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(debugMesh->vertices.size()));
    glBindVertexArray(0);
    glDepthFunc(previousDepthFunc);
}

int CollisionSystem::playerContact() {
    // 적이 팔을 내려찍는 순간(hitReady)에만 판정한다. 그 순간 사거리 밖이면 빗나감
    int damage = 0;
    glm::vec3 pushSum(0.f);
    const Collider& player = tank.getCollider();
    if (player.type != ColliderType::Circle) return 0;
    glm::vec3 playerPos(tank.transform[3]);
    for (Enemy* enemy : enemies.pool) {
        if (!enemy->active || !enemy->hitReady) continue;
        enemy->hitReady = false; // 이번 공격의 타격 판정은 한 번만
        const Collider& shape = enemy->getJoint("torso")->mesh->collider;
        if (shape.type != ColliderType::Circle) continue;
        glm::vec2 diff(playerPos.x - enemy->position.x, playerPos.z - enemy->position.z);
        float reach = player.radius + shape.radius * 2.2f;
        if (glm::dot(diff, diff) <= reach * reach) {
            damage += enemies.contactDamage;
            if (glm::dot(diff, diff) > 1e-6f) {
                glm::vec2 away = glm::normalize(diff);
                pushSum += glm::vec3(away.x, 0.f, away.y);
            }
        }
    }
    if (damage > 0) {
        lastHitDirection = glm::dot(pushSum, pushSum) > 1e-6f ? glm::normalize(pushSum) : glm::vec3(0.f);
    }
    return damage;
}

int CollisionSystem::update(const glm::vec3& previousTankPosition) {
    resolveTank(previousTankPosition);
    resolveEnemies();
    resolveBullets();
    return playerContact();
}
