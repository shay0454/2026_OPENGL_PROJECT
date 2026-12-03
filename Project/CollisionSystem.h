#pragma once
#include <vector>
#include "glm/glm.hpp"

class Map;
class LowPolyTank;
class EnemyManager;
class Bullet;
class Mesh;

class CollisionSystem {
public:
    CollisionSystem(const Map& map, LowPolyTank& tank, EnemyManager& enemies,
        std::vector<Bullet>& bullets, const Mesh& bulletMesh);

    // 이동은 각 객체가 수행하고, 여기서는 충돌 검사와 보정을 수행한다.
    int update(const glm::vec3& previousTankPosition);
    void damageExplosion(const glm::vec3& position, float radius, int damage);
    void drawDebug();
    void releaseDebug();

private:
    bool canTankOccupy(const glm::vec3& position, float radius) const;
    void resolveTank(const glm::vec3& previous);
    glm::vec3 moveEnemy(const glm::vec3& previous, const glm::vec3& target, float radius) const;
    void resolveEnemies();
    void resolveBullets();
    int playerContact();

    const Map& map;
    LowPolyTank& tank;
    EnemyManager& enemies;
    std::vector<Bullet>& bullets;
    const Mesh& bulletMesh;
    Mesh* debugMesh = nullptr;
};
