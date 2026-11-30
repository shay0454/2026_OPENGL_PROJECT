#pragma once
#include"Model.h"
#include"global.h"
#include"Texture.h"
#include"Random.h"
bool buildRobotParts(Robot* robot);
Robot* createRobot();
Mesh* createRoom(float, float);
Truck* createTruck();

Conveyor* loadConveyor();

Conveyor* loadCornerConveyor();
BoxModel* createBox();

Mesh* createSphere();