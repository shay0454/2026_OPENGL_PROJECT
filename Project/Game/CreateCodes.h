#pragma once
#include"../Graphics/Model.h"
#include"../global.h"
#include"../Graphics/Texture.h"
#include"../Utils/Random.h"
class EnemyManager;
class LowPolyTank;
class Boss;
class WeaponManager;
struct HudInfo;
struct Light;
LowPolyTank* createTank();
Boss* createBoss();
Mesh* createPlayerBulletMesh();
Mesh* createBossShellMesh();
void initGameLights(Light& tankSpotLight, Light& muzzleFlash, Light& explosionLight);
glm::vec3 initGameCamera(const glm::vec3& cameraOffset);
HudInfo createHudInfo(int hp, const EnemyManager& enemies, const LowPolyTank& tank,
    const Boss& boss, const WeaponManager& weapons);
bool buildRobotParts(Robot* robot);
Robot* createRobot();
Mesh* createRoom(float, float);
Truck* createTruck();

Conveyor* loadConveyor();

Conveyor* loadCornerConveyor();
BoxModel* createBox();

Mesh* createSphere();
