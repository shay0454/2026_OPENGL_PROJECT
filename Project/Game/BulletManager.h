#pragma once
#include "Bullet.h"
#include <vector>

class CollisionSystem;
class ExplosionManager;
struct Light;

class BulletManager {
private:
	std::vector<Bullet>& bullets;
	Mesh& bulletMesh;
public:
	BulletManager(std::vector<Bullet>& bullets, Mesh& bulletMesh);
	void update(float deltaTime);
	void processImpacts(CollisionSystem& collision, ExplosionManager& explosions,
		Light& explosionLight, float& explosionTime, float explosionDuration);
	void draw();
};
