#pragma once
#include <vector>
#include "glm/glm.hpp"

class Map;
class LowPolyTank;
class EnemyManager;
class Bullet;
class Mesh;
class Boss;

class CollisionSystem {
public:
    CollisionSystem(const Map& map, LowPolyTank& tank, EnemyManager& enemies,
        std::vector<Bullet>& bullets, const Mesh& bulletMesh);
    ~CollisionSystem();
    CollisionSystem(const CollisionSystem&) = delete;
    CollisionSystem& operator=(const CollisionSystem&) = delete;

    // 이동은 각 객체가 수행하고, 여기서는 충돌 검사와 보정을 수행한다.
    int update(const glm::vec3& previousTankPosition);
    // 보스 등록: 플레이어 총알·대포 폭발 피해를 받고, 플레이어 탱크 이동을 막는다
    void setBoss(Boss* bossTank) { boss = bossTank; }
    // 마지막으로 플레이어가 맞은 방향(적 → 플레이어, 정규화). 넉백에 사용
    glm::vec3 getLastHitDirection() const { return lastHitDirection; }
    void damageExplosion(const glm::vec3& position, float radius, int damage);
    void drawDebug();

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
    Boss* boss = nullptr;
    glm::vec3 lastHitDirection{ 0.f };
};
