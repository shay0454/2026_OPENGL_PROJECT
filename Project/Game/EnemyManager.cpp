#include "EnemyManager.h"
#include "../Utils/Random.h"
#include "../global.h"
#include <algorithm>

EnemyManager::~EnemyManager() { release(); }

void EnemyManager::release() {
	for (Enemy* enemy : pool) {
		models.erase(std::remove(models.begin(), models.end(), enemy), models.end());
		delete enemy;
	}
	pool.clear();
}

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
	mapHalfWidth = mapWidth * 0.5f;
	mapHalfDepth = mapDepth * 0.5f;
	float edgeZ = mapHalfDepth + 0.5f;
	float edgeX = mapHalfWidth + 0.5f;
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

bool EnemyManager::isOutsideMap(const Enemy& enemy) const {
	if (mapHalfWidth <= 0.f || mapHalfDepth <= 0.f) return false;
	return std::abs(enemy.position.x) + enemy.radius > mapHalfWidth
		|| std::abs(enemy.position.z) + enemy.radius > mapHalfDepth;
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
			if (isOutsideMap(*enemy)) enemy->chase(glm::vec3(0.f), 0.f);
			else enemy->chase(playerPos, stopDistance);
			if (enemy->contactCooldown <= 0.f &&
				distanceXZSq(enemy->position, playerPos) <= attackReach * attackReach) {
				enemy->faceTowards(playerPos);
				enemy->startAttack();
				enemy->contactCooldown = contactInterval;
			}
		}

		enemy->update(deltaTime);
	}
}

void EnemyManager::damageEnemy(Enemy& enemy, int damage) {
	glm::vec3 deathPos = enemy.position;
	if (enemy.takeDamage(damage)) {
		score += killScore;
		killedPositions.push_back(deathPos);
	}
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
