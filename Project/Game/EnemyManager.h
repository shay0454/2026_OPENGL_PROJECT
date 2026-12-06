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
	int gateCount;       // 사용하는 출입구 수: 2 = 상·하단, 4 = 상·하·좌·우
};

// 일반 적 스폰·추격·피격·웨이브·점수 관리
//
//   보스:
//     enemyManager.allWavesCleared == true 가 되면 보스 등장
//
// 충돌 판정은 CollisionSystem에서 처리한다.
class EnemyManager {
public:
	EnemyManager() = default;
	~EnemyManager();
	EnemyManager(const EnemyManager&) = delete;
	EnemyManager& operator=(const EnemyManager&) = delete;
	std::vector<Enemy*> pool;
	std::vector<WaveInfo> waves;

	// 통로 입구 위치(맵 밖 바로 앞). 여기서 생성되어 안으로 걸어 들어온다.
	// 순서: 상단, 하단, 좌측, 우측 (WaveInfo::gateCount만큼 앞에서부터 사용)
	std::vector<glm::vec3> spawnPoints;
	float spawnJitter = 0.6f; // 통로 폭의 절반만큼 출입구 방향과 수직으로 흔든다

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
	int waveClearBonus = 50; // 웨이브 클리어 시 (보너스 × 웨이브 번호)
	int contactDamage = 10;
	float contactInterval = 1.0f; // 같은 적이 공격을 시작하는 간격(공격 모션 0.55초 포함)

	// 아직 가져가지 않은 처치 위치 (피웅덩이·폭발 연출용)
	// takeKilledPositions()로 꺼내 가면 비워진다
	std::vector<glm::vec3> killedPositions;
	std::vector<glm::vec3> takeKilledPositions();

	// 이번에 클리어한 웨이브 번호(1부터)와 보너스 점수. 없으면 0. 꺼내 가면 비워진다.
	int takeClearedWave(int* bonus = nullptr);

	// mapWidth/mapDepth: 배리어 포함 맵 전체 크기 (Map::totalWidth, Map::totalDepth)
	void init(int poolSize, float mapWidth, float mapDepth);
	void reset();

	// 적은 플레이어 앞에서 멈추고, 사거리 안이면 팔을 들어 내려찍는 공격을 시작한다.
	// 피해는 내려찍는 순간(hitReady)에 CollisionSystem이 판정한다.
	void update(float deltaTime, const glm::vec3& playerPos, float playerRadius = 0.55f);

	void damageEnemy(Enemy& enemy, int damage);

	Enemy* findNearest(const glm::vec3& pos);

	int aliveCount() const;
	int waveNumber() const { return currentWave + 1; } // 화면 표시용(1부터)
	int totalWaves() const { return (int)waves.size(); }
	int remainingInWave() const; // 이번 웨이브에서 아직 안 나온 적 + 살아있는 적

	// [디버그] 남은 웨이브를 건너뛰고 보스 등장 상태로 (점수 변화 없음)
	void debugSkipToBoss();
	std::string statusText() const; // 창 제목용

private:
	void release();
	int clearedWave = 0;
	int clearedBonus = 0;
	float mapHalfWidth = 0.f;
	float mapHalfDepth = 0.f;

	bool isOutsideMap(const Enemy& enemy) const;
	void startWave(int index);
	bool spawnOne();
	static float distanceXZSq(const glm::vec3& a, const glm::vec3& b);
};
