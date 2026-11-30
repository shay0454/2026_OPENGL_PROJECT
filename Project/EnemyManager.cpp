#include "EnemyManager.h"
#include "Random.h"

void EnemyManager::init(int poolSize, float mapSize) {
	// 웨이브별 난이도: {적 수, 속도, HP, 스폰 간격}
	// 수치는 플레이해 보면서 조정
	waves = {
		{  6, 1.0f, 20, 1.20f },
		{ 10, 1.2f, 25, 1.00f },
		{ 14, 1.4f, 30, 0.85f },
		{ 18, 1.6f, 35, 0.70f },
		{ 24, 1.8f, 40, 0.60f },
	};

	// 상단(-z)·하단(+z) 통로. 맵 가장자리보다 조금 바깥에서 생성
	float edge = mapSize * 0.5f + 0.5f;
	spawnPoints = {
		{ 0.f, 0.f, -edge },
		{ 0.f, 0.f,  edge },
	};

	for (int i = 0; i < poolSize; ++i) {
		Enemy* enemy = createEnemy();
		if (enemy) pool.push_back(enemy);
	}

	if (pool.empty()) {
		std::cerr << "[EnemyManager] 적 생성 실패 (box.obj 경로 확인)\n";
	}

	reset();
}

void EnemyManager::reset() {
	for (Enemy* enemy : pool) {
		enemy->kill();
	}

	currentWave = -1;
	spawnedInWave = 0;
	spawnTimer = 0.f;
	breakTimer = firstWaveDelay;
	waveRunning = false;
	allWavesCleared = false;
	score = 0;
	killedPositions.clear();
}

void EnemyManager::startWave(int index) {
	currentWave = index;
	spawnedInWave = 0;
	spawnTimer = 0.f;
	waveRunning = true;
	std::cout << "[Wave " << waveNumber() << "/" << totalWaves() << "] 시작\n";
}

bool EnemyManager::spawnOne() {
	if (spawnPoints.empty()) return false;

	for (Enemy* enemy : pool) {
		if (enemy->active) continue;

		const WaveInfo& wave = waves[currentWave];
		glm::vec3 point = spawnPoints[Random::integer(0, (int)spawnPoints.size() - 1)];
		point.x += Random::flt(-spawnJitter, spawnJitter);

		enemy->spawn(point, wave.hp, wave.moveSpeed);
		return true;
	}

	// 풀이 가득 참 → 다음 타이머에 다시 시도
	return false;
}

std::vector<glm::vec3> EnemyManager::takeKilledPositions() {
	std::vector<glm::vec3> result;
	result.swap(killedPositions);
	return result;
}

void EnemyManager::update(float deltaTime, const glm::vec3& playerPos) {
	// 1) 웨이브 진행
	if (!waveRunning && !allWavesCleared) {
		breakTimer -= deltaTime;
		if (breakTimer <= 0.f) {
			startWave(currentWave + 1);
		}
	}

	if (waveRunning) {
		const WaveInfo& wave = waves[currentWave];

		if (spawnedInWave < wave.enemyCount) {
			spawnTimer -= deltaTime;
			if (spawnTimer <= 0.f) {
				if (spawnOne()) {
					++spawnedInWave;
				}
				spawnTimer = wave.spawnInterval;
			}
		}
		else if (aliveCount() == 0) {
			// 이번 웨이브 클리어
			waveRunning = false;
			std::cout << "[Wave " << waveNumber() << "] 클리어\n";

			if (currentWave + 1 < totalWaves()) {
				breakTimer = waveBreakTime;
			}
			else {
				allWavesCleared = true;
				std::cout << "모든 웨이브 클리어 → 보스 등장\n";
			}
		}
	}

	// 2) 추격 + 이동
	for (Enemy* enemy : pool) {
		if (!enemy->active) continue;
		enemy->chase(playerPos, enemy->radius * 1.5f);
		enemy->update(deltaTime);
	}

	// 3) 적끼리 겹치지 않게 밀어내기
	separateEnemies();
}

void EnemyManager::separateEnemies() {
	for (size_t i = 0; i < pool.size(); ++i) {
		Enemy* a = pool[i];
		if (!a->active) continue;

		for (size_t j = i + 1; j < pool.size(); ++j) {
			Enemy* b = pool[j];
			if (!b->active) continue;

			glm::vec3 diff = a->position - b->position;
			diff.y = 0.f;
			float minDist = a->radius + b->radius;
			float distSq = glm::dot(diff, diff);

			if (distSq >= minDist * minDist) continue;

			float dist = std::sqrt(distSq);
			glm::vec3 dir = dist > 1e-4f
				? diff / dist
				: glm::vec3(Random::flt(-1.f, 1.f), 0.f, Random::flt(-1.f, 1.f));
			if (dist <= 1e-4f && glm::dot(dir, dir) > 1e-6f) dir = glm::normalize(dir);

			glm::vec3 push = dir * ((minDist - dist) * 0.5f);
			a->position += push;
			b->position -= push;
		}
	}
}

int EnemyManager::checkPlayerContact(const glm::vec3& playerPos, float playerRadius) {
	int totalDamage = 0;

	for (Enemy* enemy : pool) {
		if (!enemy->active) continue;
		if (enemy->contactCooldown > 0.f) continue;

		// 추격 정지 거리(radius*1.5)보다 조금 넓게 잡아야 붙은 적이 공격한다
		float reach = playerRadius + enemy->radius * 1.6f;
		if (distanceXZSq(enemy->position, playerPos) <= reach * reach) {
			totalDamage += contactDamage;
			enemy->contactCooldown = contactInterval;
		}
	}

	return totalDamage;
}

bool EnemyManager::hitByBullet(const glm::vec3& bulletPos, float bulletRadius, int damage) {
	for (Enemy* enemy : pool) {
		if (!enemy->active) continue;

		float reach = bulletRadius + enemy->radius;
		if (distanceXZSq(enemy->position, bulletPos) > reach * reach) continue;

		glm::vec3 deathPos = enemy->position;
		if (enemy->takeDamage(damage)) {
			score += killScore;
			killedPositions.push_back(deathPos);
		}
		return true; // 총알 하나는 적 하나만 맞힌다
	}
	return false;
}

Enemy* EnemyManager::findNearest(const glm::vec3& pos) {
	Enemy* nearest = nullptr;
	float bestSq = 0.f;

	for (Enemy* enemy : pool) {
		if (!enemy->active) continue;
		float d = distanceXZSq(enemy->position, pos);
		if (!nearest || d < bestSq) {
			nearest = enemy;
			bestSq = d;
		}
	}
	return nearest;
}

int EnemyManager::aliveCount() const {
	int count = 0;
	for (const Enemy* enemy : pool) {
		if (enemy->active) ++count;
	}
	return count;
}

std::string EnemyManager::statusText() const {
	std::string text = "Cube Arena | Wave " + std::to_string(waveNumber())
		+ "/" + std::to_string(totalWaves())
		+ " | Score " + std::to_string(score)
		+ " | Enemies " + std::to_string(aliveCount());

	if (allWavesCleared) text += " | BOSS";
	return text;
}

float EnemyManager::distanceXZSq(const glm::vec3& a, const glm::vec3& b) {
	float dx = a.x - b.x;
	float dz = a.z - b.z;
	return dx * dx + dz * dz;
}
