#pragma once
#include "glm/glm.hpp"

// 메시가 사용하는 충돌 모양. 위치는 각 객체의 월드 좌표를 사용
enum class ColliderType { None, Circle, Box };

struct Collider {
	ColliderType type = ColliderType::None;
	float radius = 0.f;
	glm::vec2 halfSize{ 0.f };

	static Collider circle(float radius) {
		Collider c;
		c.type = ColliderType::Circle;
		c.radius = radius;
		return c;
	}
	static Collider box(const glm::vec2& halfSize) {
		Collider c;
		c.type = ColliderType::Box;
		c.halfSize = halfSize;
		return c;
	}
};
