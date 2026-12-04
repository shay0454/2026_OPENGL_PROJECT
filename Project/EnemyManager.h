#pragma once
#include <vector>
#include <string>
#include <functional>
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
// [탱크와 연결하는 방법]
//   매 프레임:
//     enemyManager.update(deltaTime, player위치, player반지름);
//     glm::vec3 hitDir;
//     int dmg = enemyManager.checkPlayerContact(player위치, player반지름, &hitDir);
//     → dmg만큼 HP 감소, hitDir(적 → 플레이어 방향)으로 넉백
//
//   적은 가까이 오면 팔을 들어 내려찍는 공격을 하고, 내려찍는 순간에만 피해가 들어간다.
//   (그 순간 플레이어가 피하면 빗나감)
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

	// 벽 판정 함수 (예: map->canOccupy). 설정하면 맵 안에 들어온 적은 벽을 통과하지 않는다.
	// 맵 밖(통로 바깥)에서 걸어 들어오는 중에는 적용하지 않는다.
	std::function<bool(const glm::vec3&, float)> canOccupy;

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

	void update(float deltaTime, const glm::vec3& playerPos, float playerRadius = 0.4f);

	// 플레이어와 닿은 적들의 피해 합. 쿨다운이 지난 적만 피해를 준다.
	// hitDirection을 넘기면 맞은 방향(적 → 플레이어, 정규화)을 돌려준다. 피해가 0이면 그대로 둔다.
	int checkPlayerContact(const glm::vec3& playerPos, float playerRadius, glm::vec3* hitDirection = nullptr);

	// 총알이 적에 맞았으면 true(총알은 소멸시키면 됨). 처치 시 점수 증가.
	bool hitByBullet(const glm::vec3& bulletPos, float bulletRadius, int damage);

	Enemy* findNearest(const glm::vec3& pos);

	int aliveCount() const;
	int waveNumber() const { return currentWave + 1; } // 화면 표시용(1부터)
	int totalWaves() const { return (int)waves.size(); }
	int remainingInWave() const; // 이번 웨이브에서 아직 안 나온 적 + 살아있는 적

	// [디버그] 남은 웨이브를 건너뛰고 보스 등장 상태로 (점수 변화 없음)
	void debugSkipToBoss();
	std::string statusText() const; // 창 제목용

private:
	int clearedWave = 0;
	int clearedBonus = 0;

	void startWave(int index);
	bool spawnOne();
	void separateEnemies();
	void resolveWalls(Enemy* enemy, const glm::vec3& before);
	static float distanceXZSq(const glm::vec3& a, const glm::vec3& b);
};
