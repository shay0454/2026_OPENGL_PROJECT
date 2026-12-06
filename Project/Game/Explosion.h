#pragma once
#include "../Utils/ParsingObj.h"

// 폭발 하나의 위치와 남은 시간
struct Explosion {
	glm::vec3 position;
	float time;
	float duration;
	float radius;

	Explosion(const glm::vec3& position, float duration, float radius)
		: position(position), time(duration), duration(duration), radius(radius) {}

	void update(float deltaTime) { time -= deltaTime; }
	bool isExpired() const { return time <= 0.f; }
};

// 폭발 데이터와 공유 메시를 관리한다.
class ExplosionManager {
private:
	Mesh* explosionMesh;
	std::vector<Explosion> explosions;

	void drawExplosion(const Explosion& explosion) {
		if (!explosionMesh) return;
		float progress = 1.f - explosion.time / explosion.duration;
		float expansion = 1.f - (1.f - progress) * (1.f - progress);
		float shrink = progress > 0.7f ? (1.f - progress) / 0.3f : 1.f;
		float size = glm::mix(0.1f, explosion.radius, expansion) * glm::max(0.01f, shrink);
		glm::vec3 center(explosion.position.x, 0.025f, explosion.position.z);
		glm::mat4 transform = glm::translate(glm::mat4(1.f), center)
			* glm::scale(glm::mat4(1.f), glm::vec3(size));

		explosionMesh->transform = transform * glm::scale(glm::mat4(1.f), glm::vec3(0.52f));
		explosionMesh->color = { 1.f, 1.f, 1.f };
		explosionMesh->opacity = 1.f;
		explosionMesh->draw();

		explosionMesh->transform = transform;
		explosionMesh->color = { 1.f, 0.85f, 0.12f };
		explosionMesh->opacity = 0.28f * explosion.time / explosion.duration;
		glDepthMask(GL_FALSE);
		explosionMesh->draw();
		glDepthMask(GL_TRUE);
	}

public:
	ExplosionManager(ParsingObj& loader)
		: explosionMesh(loader.loadMeshlFromObj("assets/models/primitives/explosion.obj")) {}

	~ExplosionManager() { delete explosionMesh; }
	ExplosionManager(const ExplosionManager&) = delete;
	ExplosionManager& operator=(const ExplosionManager&) = delete;

	bool isReady() const { return explosionMesh != nullptr; }

	void spawn(const glm::vec3& position, float duration, float radius) {
		explosions.emplace_back(position, duration, radius);
	}

	void reset() { explosions.clear(); }

	void update(float deltaTime) {
		for (size_t i = 0; i < explosions.size();) {
			explosions[i].update(deltaTime);
			if (explosions[i].isExpired()) explosions.erase(explosions.begin() + i);
			else i++;
		}
	}

	void draw() {
		for (const Explosion& explosion : explosions) drawExplosion(explosion);
	}
};
