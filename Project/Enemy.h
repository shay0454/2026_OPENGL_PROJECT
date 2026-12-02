#pragma once
#include "Model.h"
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

	float contactCooldown = 0.f; // 플레이어 접촉 피해 쿨다운
	float hitFlashTime = 0.f;    // 피격 시 하얗게 깜빡이는 시간

	std::vector<glm::vec3> baseColors; // 깜빡임 후 되돌릴 원래 색

	Enemy() : Robot() {}

	void spawn(const glm::vec3& spawnPos, int startHp, float speed);
	void kill();

	// 피해를 주고, 이번 공격으로 죽었으면 true
	bool takeDamage(int damage);

	// target(XZ 평면)을 향해 직선으로 이동. stopDistance 안이면 멈춘다.
	void chase(const glm::vec3& target, float stopDistance);

	void update(float deltaTime) override;
	void draw() override;

	void saveBaseColors();
};

// 사람형 적 하나를 만든다(색 변경 포함). models 벡터에도 등록된다.
Enemy* createEnemy();
