#pragma once
#include "../Graphics/Model.h"
#include <vector>

// 사람형 일반 적
// - 기존 Robot(큐브 관절 모델 + 걷기 애니메이션)을 상속해 재사용한다.
// - 오브젝트 풀 방식: 미리 만들어 두고 active로 켜고 끈다.
class Enemy : public Robot {
public:
	bool active = false;

	int hp = 0;
	int maxHp = 0;

	float bodyScale = 0.18f;  // Robot 원본 키(약 4.1) → 약 0.74
	float radius = 0.22f;     // 충돌 반지름(월드 단위, XZ 평면 기준)
	glm::vec3 previousPosition{ 0.f };

	float contactCooldown = 0.f; // 다음 공격까지 남은 시간
	float hitFlashTime = 0.f;    // 피격 시 하얗게 깜빡이는 시간

	// ===== 공격 모션 =====
	// 두 팔을 머리 위로 들었다가(준비) 앞으로 내려찍고(타격) 돌아온다.
	// 타격 순간(ATTACK_HIT_TIME)에 hitReady가 켜지고, CollisionSystem이 피해를 처리한다.
	static constexpr float ATTACK_DURATION = 0.55f;
	static constexpr float ATTACK_WINDUP_END = 0.30f;
	static constexpr float ATTACK_STRIKE_END = 0.38f;
	static constexpr float ATTACK_HIT_TIME = 0.34f;

	float attackTime = -1.f; // 0 이상이면 공격 중 (공격 시작 후 경과 시간)
	bool hitPending = false; // 아직 타격 순간 전
	bool hitReady = false;   // 타격 순간 도달, 피해 처리 대기

	std::vector<glm::vec3> baseColors; // 깜빡임 후 되돌릴 원래 색

	Enemy() : Robot() {}

	void spawn(const glm::vec3& spawnPos, int startHp, float speed);
	void kill();

	bool isAttacking() const { return attackTime >= 0.f; }
	void startAttack();
	void faceTowards(const glm::vec3& target);

	// 피해를 주고, 이번 공격으로 죽었으면 true
	bool takeDamage(int damage);

	// target(XZ 평면)을 향해 직선으로 이동. stopDistance 안이면 멈춘다.
	void chase(const glm::vec3& target, float stopDistance);

	void update(float deltaTime) override;
	void draw() override;

	void saveBaseColors();

private:
	// 공격 중 팔·몸통 자세 (몸통을 앞으로 내밀며 기울이고 두 팔을 휘두른다)
	void applyAttackPose();
	void resetUpperBodyPose();
	void setJointPose(const char* name, float degrees, const glm::vec3& offset = glm::vec3(0.f));
};

// 사람형 적 하나를 만든다(색 변경 포함). models 벡터에도 등록된다.
Enemy* createEnemy();
