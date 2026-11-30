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
// [탱크와 연결하는 방법]
//   매 프레임:
//     enemyManager.update(deltaTime, player위치);
//     player HP -= enemyManager.checkPlayerContact(player위치, player반지름);
//   총알마다:
//     if (enemyManager.hitByBullet(총알위치, 총알반지름, 피해량)) 총알 소멸;
//   보스:
//     enemyManager.allWavesCleared == true 가 되면 보스 등장
//
// 충돌은 위에서 내려다보는 게임이므로 XZ 평면 거리(높이 무시)로 판정한다.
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
	float contactInterval = 0.8f; // 같은 적이 연속으로 때리는 간격

	// 아직 가져가지 않은 처치 위치 (피웅덩이·폭발 연출용)
	// takeKilledPositions()로 꺼내 가면 비워진다
	std::vector<glm::vec3> killedPositions;
	std::vector<glm::vec3> takeKilledPositions();

	void init(int poolSize, float mapSize);
	void reset();

	void update(float deltaTime, const glm::vec3& playerPos);

	// 플레이어와 닿은 적들의 피해 합. 쿨다운이 지난 적만 피해를 준다.
	int checkPlayerContact(const glm::vec3& playerPos, float playerRadius);

	// 총알이 적에 맞았으면 true(총알은 소멸시키면 됨). 처치 시 점수 증가.
	bool hitByBullet(const glm::vec3& bulletPos, float bulletRadius, int damage);

	Enemy* findNearest(const glm::vec3& pos);

	int aliveCount() const;
	int waveNumber() const { return currentWave + 1; } // 화면 표시용(1부터)
	int totalWaves() const { return (int)waves.size(); }
	std::string statusText() const; // 창 제목용

private:
	void startWave(int index);
	bool spawnOne();
	void separateEnemies();
	static float distanceXZSq(const glm::vec3& a, const glm::vec3& b);
};
