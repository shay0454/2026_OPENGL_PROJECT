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
//   플레이어 총알·대포 폭발 피해: CollisionSystem::setBoss(&boss)로 등록하면 CollisionSystem이 처리
//   플레이어 피해:   int dmg = boss.takePlayerHits(&맞은방향);
//   폭발 연출:       for (auto& e : boss.takeExplosions()) explosionManager->spawn(...);
//   플레이어 이동 충돌: CollisionSystem이 boss.blocks(위치, 반지름)로 막는다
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
	float preferredMin = 4.0f;   // 후퇴 거리 기준
	float preferredMax = 6.5f;   // 접근 거리 기준
	float distanceMargin = 0.5f; // 이동 상태 전환 여유
	float turnRate = 55.f;       // 포탑 회전 속도(도/초)
	float enragedTurnRate = 90.f;
	float fireRange = 10.f;
	float aimTolerance = 7.f;    // 조준 오차가 이 각도 안이면 발사
	float fireInterval = 1.5f;
	float enragedFireInterval = 0.85f;
	float spreadAngle = 20.f;    // 분노 시 부채꼴 각도 (가까우면 겨우 빠져나갈 틈)
	float shellSpeed = 6.f;
	float telegraphTime = 0.35f; // 발사 예고: 포탑이 멈추고 경고등이 번쩍인 뒤 그 방향으로 발사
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

	// 피해 처리 (총알·폭발 판정은 CollisionSystem). 살아있을 때만 피해를 받고 true
	bool takeDamage(int damage);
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
	float getRadius() const { return radius; }

private:
	enum class MoveState { Approach, Strafe, Retreat };
	MoveState moveState = MoveState::Strafe;
	LowPolyTank* tank = nullptr;
	State state = State::Inactive;
	int hp = 0;

	glm::vec3 entryTarget{ 0.f };
	glm::vec3 aimDirection{ 0.f, 0.f, 1.f };
	float fireCooldown = 0.f;
	float chargeTimer = -1.f;    // 0 이상이면 발사 예고 중 (조준 고정)
	float fireFlash = 0.f;       // 발사 직후 경고등 번쩍임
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
	void fire();
	void updateShells(float deltaTime, const glm::vec3& playerPos, float playerRadius, const Map& map);
	void updateDying(float deltaTime);
	void applyColors();
};
