#include "PlayerHitFeedback.h"
#include "../Utils/Random.h"
#include <cmath>

void PlayerHitFeedback::trigger(const glm::vec3& hitDirection) {
	invulnerableTime = invulnerableDuration;
	flashTime = flashDuration;
	shakeTime = shakeDuration;
	blinkClock = 0.f;

	glm::vec3 dir(hitDirection.x, 0.f, hitDirection.z);
	knockVelocity = glm::dot(dir, dir) > 1e-6f ? glm::normalize(dir) * knockbackSpeed : glm::vec3(0.f);
}

void PlayerHitFeedback::update(float deltaTime, LowPolyTank& tank) {
	invulnerableTime = glm::max(0.f, invulnerableTime - deltaTime);
	flashTime = glm::max(0.f, flashTime - deltaTime);
	shakeTime = glm::max(0.f, shakeTime - deltaTime);
	blinkClock += deltaTime;

	// 넉백: 빠르게 감속하며 밀려남
	if (glm::dot(knockVelocity, knockVelocity) > 1e-4f) {
		tank.move(knockVelocity * deltaTime);
		knockVelocity *= std::exp(-12.f * deltaTime);
	}
	else {
		knockVelocity = glm::vec3(0.f);
	}

	// 화면 흔들림: 시간이 지날수록 약해짐
	if (shakeTime > 0.f) {
		float s = shakeStrength * (shakeTime / shakeDuration);
		shakeOffset = glm::vec3(Random::flt(-s, s), 0.f, Random::flt(-s, s));
	}
	else {
		shakeOffset = glm::vec3(0.f);
	}

	applyTint(tank);
}

void PlayerHitFeedback::applyTint(LowPolyTank& tank) {
	const glm::vec3 hitRed(1.f, 0.12f, 0.08f);

	for (Mesh* mesh : tank.meshes) {
		auto it = baseColors.find(mesh);
		if (it == baseColors.end()) {
			it = baseColors.emplace(mesh, mesh->color).first;
		}
		const glm::vec3& base = it->second;

		if (flashTime > 0.f) {
			// 맞은 직후: 강하게 붉게
			mesh->color = glm::mix(base, hitRed, 0.85f * (flashTime / flashDuration) + 0.15f);
		}
		else if (invulnerableTime > 0.f) {
			// 무적 시간: 밝게 깜빡임
			bool on = std::fmod(blinkClock, 0.12f) < 0.06f;
			mesh->color = on ? glm::mix(base, glm::vec3(1.f), 0.6f) : base;
		}
		else {
			mesh->color = base;
		}
	}
}

void PlayerHitFeedback::reset(LowPolyTank& tank) {
	invulnerableTime = 0.f;
	flashTime = 0.f;
	shakeTime = 0.f;
	knockVelocity = glm::vec3(0.f);
	shakeOffset = glm::vec3(0.f);
	applyTint(tank); // 원래 색으로 복구
}
