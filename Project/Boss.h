#pragma once
#include "LowPolyTank.h"
#include "Bullet.h"
#include "Map.h"
#include <unordered_map>
#include <vector>

// 보스 탱크
// - 플레이어 탱크 모델(LowPolyTank)을 크게 키우고 검붉게 칠해서 재사용 (탱크 코드는 수정하지 않음)
// - 5웨이브 클리어 후 상단 출입구로 진입
// - 플레이어와 일정 거리를 유지하며 움직이고, 포탑을 "천천히" 플레이어 쪽으로 돌린다
// - 사거리 안에서 조준이 맞으면 포탄 발사. HP 절반 이하면 분노: 빠르게 돌고 3발씩 부채꼴로 쏜다
// - 처치 시 연쇄 폭발 후 사라진다 → isDefeated()가 true가 되면 승리
//
// [main 연결]
//   boss.update(dt, 플레이어위치, 플레이어반지름, map)
//   플레이어 총알마다: if (boss.hitByBullet(총알위치, 반지름, 피해)) 총알 소멸
//   플레이어 피해:   int dmg = boss.takePlayerHits(&맞은방향);
//   폭발 연출:       for (auto& e : boss.takeExplosions()) explosions.spawn(e.position, e.size);
//   플레이어 이동 충돌: boss.blocks(위치, 반지름)이면 그 위치로 못 감
class Boss {
public:
	enum class State { Inactive, Entering, Fighting, Dying, Dead };

	struct ExplosionEvent {
		glm::vec3 position;
		float size;
	};

	// ===== 밸런스 =====
	int maxHp = 1200;
	float bodyScale = 1.8f;      // 플레이어 탱크 대비 크기
	float radius = 0.95f;        // 충돌 반지름(XZ)
	float moveSpeed = 1.1f;
	float enterSpeed = 1.6f;
	float preferredMin = 3.5f;   // 이보다 가까우면 물러남
	float preferredMax = 6.5f;   // 이보다 멀면 다가옴
	float turnRate = 55.f;       // 포탑 회전 속도(도/초)
	float enragedTurnRate = 90.f;
	float fireRange = 10.f;
	float aimTolerance = 7.f;    // 조준 오차가 이 각도 안이면 발사
	float fireInterval = 1.7f;
	float enragedFireInterval = 1.0f;
	float spreadAngle = 14.f;    // 분노 시 부채꼴 각도
	float shellSpeed = 8.f;
	float shellRadius = 0.14f;
	int shellDamage = 15;
	float dyingDuration = 1.8f;

	explicit Boss(ParsingObj& loader);
	~Boss();
	Boss(const Boss&) = delete;
	Boss& operator=(const Boss&) = delete;

	// gatePos: 맵 밖 출입구 앞, entryTarget: 진입 후 멈출 위치
	void spawn(const glm::vec3& gatePos, const glm::vec3& entryTarget);
	void reset();

	void update(float deltaTime, const glm::vec3& playerPos, float playerRadius, const Map& map);

	bool hitByBullet(const glm::vec3& bulletPos, float bulletRadius, int damage);
	bool blocks(const glm::vec3& pos, float r) const;
	int takePlayerHits(glm::vec3* hitDirection = nullptr);
	std::vector<ExplosionEvent> takeExplosions();

	void drawShells(Mesh& shellMesh);

	State getState() const { return state; }
	bool isAlive() const { return state == State::Entering || state == State::Fighting; }
	bool isVisible() const { return state != State::Inactive && state != State::Dead; }
	bool isDefeated() const { return state == State::Dead; }
	bool isEnraged() const { return isAlive() && hp * 2 <= maxHp; }
	int getHp() const { return hp; }
	glm::vec3 getPosition() const { return glm::vec3(tank->transform[3]); }

private:
	LowPolyTank* tank = nullptr;
	State state = State::Inactive;
	int hp = 0;

	glm::vec3 entryTarget{ 0.f };
	glm::vec3 aimDirection{ 0.f, 0.f, 1.f };
	float fireCooldown = 0.f;
	float strafeTimer = 0.f;
	float strafeSign = 1.f;
	float hitFlash = 0.f;
	float dyingTime = 0.f;
	float nextDyingBlast = 0.f;
	float lightPulse = 0.f;
	bool inModels = false;
	bool lightRegistered = false;

	std::vector<Bullet> shells;
	int pendingDamage = 0;
	glm::vec3 pendingHitDir{ 0.f };
	std::vector<ExplosionEvent> pendingExplosions;

	std::unordered_map<Mesh*, glm::vec3> baseColors;

	void setVisible(bool visible);
	void moveBody(float deltaTime, const glm::vec3& playerPos, float playerRadius, const Map& map);
	void rotateTurret(float deltaTime, const glm::vec3& playerPos);
	void tryFire(const glm::vec3& playerPos);
	void updateShells(float deltaTime, const glm::vec3& playerPos, float playerRadius, const Map& map);
	void updateDying(float deltaTime);
	void applyColors();
};
