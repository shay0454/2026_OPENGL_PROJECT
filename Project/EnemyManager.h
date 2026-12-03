#pragma once
#include <vector>
#include <string>
#include "Enemy.h"

// 웨이브 하나의 난이도
struct WaveInfo {
	int enemyCount;      // 이 웨이브에 나올 적 수
	float moveSpeed;     // 적 이동 속도(월드 단위/초)
	int hp;              // 적 체력
	float spawnInterval; // 스폰 간격(초)
};

// 일반 적 스폰·추격·피격·웨이브·점수 관리
//
//   보스:
//     enemyManager.allWavesCleared == true 가 되면 보스 등장
//
// 충돌 판정은 CollisionSystem에서 처리한다.
class EnemyManager {
public:
	std::vector<Enemy*> pool;
	std::vector<WaveInfo> waves;

	// 통로 입구 위치(맵 밖 바로 앞). 여기서 생성되어 안으로 걸어 들어온다.
	std::vector<glm::vec3> spawnPoints;
	float spawnJitter = 0.6f; // 통로 폭의 절반만큼 x를 흔든다

	int currentWave = -1;     // 0부터. -1이면 아직 시작 전
	int spawnedInWave = 0;
	float spawnTimer = 0.f;
	float breakTimer = 0.f;
	float firstWaveDelay = 1.5f;
	float waveBreakTime = 3.f;
	bool waveRunning = false;
	bool allWavesCleared = false; // 5웨이브 끝 → 보스 등장 타이밍

	int score = 0;
	int killScore = 10;
	int contactDamage = 10;
	float contactInterval = 1.0f; // 같은 적이 공격을 시작하는 간격(공격 모션 0.55초 포함)

	// 아직 가져가지 않은 처치 위치 (피웅덩이·폭발 연출용)
	// takeKilledPositions()로 꺼내 가면 비워진다
	std::vector<glm::vec3> killedPositions;
	std::vector<glm::vec3> takeKilledPositions();

	void init(int poolSize, float mapSize);
	void reset();

	// 적은 플레이어 앞에서 멈추고, 사거리 안이면 팔을 들어 내려찍는 공격을 시작한다.
	// 피해는 내려찍는 순간(hitReady)에 CollisionSystem이 판정한다.
	void update(float deltaTime, const glm::vec3& playerPos, float playerRadius = 0.55f);

	void damageEnemy(Enemy& enemy, int damage);

	Enemy* findNearest(const glm::vec3& pos);

	int aliveCount() const;
	int waveNumber() const { return currentWave + 1; } // 화면 표시용(1부터)
	int totalWaves() const { return (int)waves.size(); }
	std::string statusText() const; // 창 제목용

private:
	void startWave(int index);
	bool spawnOne();
	static float distanceXZSq(const glm::vec3& a, const glm::vec3& b);
};
