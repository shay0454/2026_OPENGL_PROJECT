#include "EnemyManager.h"
#include "Random.h"

void EnemyManager::init(int poolSize, float mapWidth, float mapDepth) {
	// 웨이브별 난이도: {적 수, 속도, HP, 스폰 간격, 출입구 수}
	// 1~2웨이브는 상·하단만, 3웨이브부터 좌·우 출입구도 열린다
	// 수치는 플레이해 보면서 조정
	waves = {
		{  6, 1.0f, 20, 1.20f, 2 },
		{ 10, 1.2f, 25, 1.00f, 2 },
		{ 14, 1.4f, 30, 0.85f, 4 },
		{ 18, 1.6f, 35, 0.70f, 4 },
		{ 24, 1.8f, 40, 0.60f, 4 },
	};

	// 출입구 바로 바깥에서 생성 (상단 -z, 하단 +z, 좌측 -x, 우측 +x)
	float edgeZ = mapDepth * 0.5f + 0.5f;
	float edgeX = mapWidth * 0.5f + 0.5f;
	spawnPoints = {
		{ 0.f, 0.f, -edgeZ },
		{ 0.f, 0.f,  edgeZ },
		{ -edgeX, 0.f, 0.f },
		{  edgeX, 0.f, 0.f },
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
	clearedWave = 0;
	clearedBonus = 0;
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
		int gates = glm::clamp(wave.gateCount, 1, (int)spawnPoints.size());
		glm::vec3 point = spawnPoints[Random::integer(0, gates - 1)];

		// 출입구 방향과 수직으로 흔들기 (상·하단은 x, 좌·우는 z)
		if (std::abs(point.z) >= std::abs(point.x)) point.x += Random::flt(-spawnJitter, spawnJitter);
		else point.z += Random::flt(-spawnJitter, spawnJitter);

		enemy->spawn(point, wave.hp, wave.moveSpeed);
		return true;
	}

	// 풀이 가득 참 → 다음 타이머에 다시 시도
	return false;
}

void EnemyManager::debugSkipToBoss() {
	for (Enemy* enemy : pool) enemy->kill();
	currentWave = totalWaves() - 1;
	spawnedInWave = waves.empty() ? 0 : waves[currentWave].enemyCount;
	waveRunning = false;
	breakTimer = 0.f;
	allWavesCleared = true;
	clearedWave = 0;
	std::cout << "[디버그] 보스전으로 이동\n";
}

int EnemyManager::takeClearedWave(int* bonus) {
	int wave = clearedWave;
	if (bonus) *bonus = clearedBonus;
	clearedWave = 0;
	clearedBonus = 0;
	return wave;
}

int EnemyManager::remainingInWave() const {
	if (currentWave < 0 || currentWave >= totalWaves()) return 0;
	int notSpawned = glm::max(0, waves[currentWave].enemyCount - spawnedInWave);
	return notSpawned + aliveCount();
}

std::vector<glm::vec3> EnemyManager::takeKilledPositions() {
	std::vector<glm::vec3> result;
	result.swap(killedPositions);
	return result;
}

void EnemyManager::update(float deltaTime, const glm::vec3& playerPos, float playerRadius) {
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
			clearedWave = waveNumber();
			clearedBonus = waveClearBonus * clearedWave;
			score += clearedBonus;

			if (currentWave + 1 < totalWaves()) {
				breakTimer = waveBreakTime;
			}
			else {
				allWavesCleared = true;
				std::cout << "모든 웨이브 클리어 → 보스 등장\n";
			}
		}
	}

	// 2) 추격 → 사거리 안이면 공격 시작
	for (Enemy* enemy : pool) {
		if (!enemy->active) continue;

		// 플레이어 몸체에 파고들지 않고 바로 앞에서 멈춤
		float stopDistance = playerRadius + enemy->radius * 0.9f;
		float attackReach = playerRadius + enemy->radius * 1.6f;

		if (enemy->isAttacking()) {
			enemy->faceTowards(playerPos);
		}
		else {
			// 아직 맵 밖(출입구 바깥)이면 플레이어 대신 맵 중앙 쪽으로 똑바로 걸어 들어온다
			bool outside = canOccupy && !canOccupy(enemy->position, enemy->radius);
			if (outside) enemy->chase(glm::vec3(0.f), 0.f);
			else enemy->chase(playerPos, stopDistance);
			if (enemy->contactCooldown <= 0.f &&
				distanceXZSq(enemy->position, playerPos) <= attackReach * attackReach) {
				enemy->faceTowards(playerPos);
				enemy->startAttack();
				enemy->contactCooldown = contactInterval;
			}
		}

		glm::vec3 before = enemy->position;
		enemy->update(deltaTime);
		resolveWalls(enemy, before);
	}

	// 3) 적끼리 겹치지 않게 밀어내기
	separateEnemies();
}

void EnemyManager::resolveWalls(Enemy* enemy, const glm::vec3& before) {
	if (!canOccupy) return;
	// 아직 맵 밖(통로 바깥)에서 들어오는 중이면 막지 않음
	if (!canOccupy(before, enemy->radius)) return;

	// 축별로 따로 검사해 벽을 따라 미끄러지게
	glm::vec3 after = enemy->position;
	glm::vec3 pos = before;
	glm::vec3 candidate = pos;
	candidate.x = after.x;
	if (canOccupy(candidate, enemy->radius)) pos.x = candidate.x;
	candidate = pos;
	candidate.z = after.z;
	if (canOccupy(candidate, enemy->radius)) pos.z = candidate.z;
	enemy->position = pos;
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

int EnemyManager::checkPlayerContact(const glm::vec3& playerPos, float playerRadius, glm::vec3* hitDirection) {
	int totalDamage = 0;
	glm::vec3 pushSum(0.f);

	for (Enemy* enemy : pool) {
		if (!enemy->active || !enemy->hitReady) continue;
		enemy->hitReady = false; // 이번 공격의 타격 판정은 한 번만

		// 내려찍는 순간 사거리(공격 시작 사거리보다 약간 넓음) 안에 있어야 맞는다
		float reach = playerRadius + enemy->radius * 2.2f;
		if (distanceXZSq(enemy->position, playerPos) > reach * reach) continue;

		totalDamage += contactDamage;

		glm::vec3 away = playerPos - enemy->position;
		away.y = 0.f;
		if (glm::dot(away, away) > 1e-6f) pushSum += glm::normalize(away);
	}

	if (hitDirection && totalDamage > 0) {
		*hitDirection = glm::dot(pushSum, pushSum) > 1e-6f ? glm::normalize(pushSum) : glm::vec3(0.f);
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
