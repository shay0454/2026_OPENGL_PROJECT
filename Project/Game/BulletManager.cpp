#include "BulletManager.h"
#include "../Collision/CollisionSystem.h"
#include "Explosion.h"
#include "Map.h"
#include "../Graphics/Light.h"

BulletManager::BulletManager(std::vector<Bullet>& bullets, Mesh& bulletMesh)
	: bullets(bullets), bulletMesh(bulletMesh) {}

void BulletManager::update(float deltaTime) {
	for (Bullet& bullet : bullets) bullet.update(deltaTime);
}

void BulletManager::processImpacts(CollisionSystem& collision, ExplosionManager& explosions,
	Light& explosionLight, float& explosionTime, float explosionDuration) {
	const float explosionRadius = 1.5f;
	for (size_t i = 0; i < bullets.size();) {
		if (bullets[i].collided || bullets[i].isExpired()) {
			if (bullets[i].explosive && bullets[i].collided) {
				collision.damageExplosion(bullets[i].position, explosionRadius, 35);
				explosions.spawn(bullets[i].position, explosionDuration, explosionRadius);
				explosionLight.position = bullets[i].position + bullets[i].barrierNormal * 0.15f;
				explosionLight.position.x = glm::clamp(explosionLight.position.x, -Map::totalWidth * 0.5f, Map::totalWidth * 0.5f);
				explosionLight.position.z = glm::clamp(explosionLight.position.z, -Map::totalDepth * 0.5f, Map::totalDepth * 0.5f);
				explosionTime = explosionDuration;
			}
			bullets.erase(bullets.begin() + i);
		}
		else i++;
	}
}

void BulletManager::draw() {
	for (Bullet& bullet : bullets) bullet.draw(bulletMesh);
}
