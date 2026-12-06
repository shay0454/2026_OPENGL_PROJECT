#pragma once
#include"Model.h"
#include"global.h"
#include"Texture.h"
#include"Random.h"
class EnemyManager;
class LowPolyTank;
class Boss;
class WeaponManager;
struct HudInfo;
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
