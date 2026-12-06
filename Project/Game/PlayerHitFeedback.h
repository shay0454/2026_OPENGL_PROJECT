#pragma once
#include "LowPolyTank.h"
#include <unordered_map>

// 플레이어(탱크)가 맞았을 때의 표현
// - 탱크가 순간 붉게 번쩍임 → 무적 시간 동안 깜빡임
// - 맞은 방향 반대로 밀려남(넉백)
// - 화면 흔들림(카메라 오프셋)
// - 무적 시간 동안 추가 피해 무시 (여러 마리에게 동시에 맞아 순삭되는 것 방지)
//
// LowPolyTank 코드는 수정하지 않고, 탱크 메시 색만 바꿨다가 되돌린다.
class PlayerHitFeedback {
public:
	float invulnerableDuration = 0.6f;
	float flashDuration = 0.15f;
	float knockbackSpeed = 4.5f;   // 맞은 순간 밀려나는 속도(초당), 빠르게 감속
	float shakeDuration = 0.25f;
	float shakeStrength = 0.12f;

	bool isInvulnerable() const { return invulnerableTime > 0.f; }

	// hitDirection: 적 → 플레이어 방향(정규화). 0이면 넉백 없음
	void trigger(const glm::vec3& hitDirection);

	// tank.update() 직후, 벽 충돌 처리 "전에" 호출 → 넉백 이동도 벽 충돌 처리를 거친다
	void update(float deltaTime, LowPolyTank& tank);

	glm::vec3 cameraShakeOffset() const { return shakeOffset; }

	void reset(LowPolyTank& tank);

private:
	float invulnerableTime = 0.f;
	float flashTime = 0.f;
	float shakeTime = 0.f;
	glm::vec3 knockVelocity{ 0.f };
	glm::vec3 shakeOffset{ 0.f };
	float blinkClock = 0.f;

	std::unordered_map<Mesh*, glm::vec3> baseColors; // 메시별 원래 색

	void applyTint(LowPolyTank& tank);
};
