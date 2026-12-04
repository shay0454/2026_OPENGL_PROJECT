#include "BloodPool.h"
#include "global.h"
#include "Random.h"
#include <cmath>

// 반지름 1, XZ 평면, 위(+Y)를 향하는 원판 (중심 + 테두리 삼각형 부채꼴)
void BloodPoolManager::makeDisc(int segments, std::vector<Vertex>& vertices, std::vector<Arr3>& indices) {
	vertices.clear();
	indices.clear();

	Vertex center;
	center.position = glm::vec3(0.f);
	center.Normal = glm::vec3(0.f, 1.f, 0.f);
	center.TexCoords = glm::vec2(0.5f, 0.5f);
	vertices.push_back(center);

	for (int i = 0; i < segments; ++i) {
		float angle = glm::radians(360.f * i / segments);

		// 가장자리를 살짝 울퉁불퉁하게 해서 액체 느낌
		float wobble = 1.f + 0.12f * std::sin(angle * 5.f) + 0.06f * std::sin(angle * 9.f + 1.3f);

		Vertex v;
		v.position = glm::vec3(std::cos(angle) * wobble, 0.f, std::sin(angle) * wobble);
		v.Normal = glm::vec3(0.f, 1.f, 0.f);
		v.TexCoords = glm::vec2(0.5f + 0.5f * std::cos(angle), 0.5f + 0.5f * std::sin(angle));
		vertices.push_back(v);
	}

	for (int i = 0; i < segments; ++i) {
		GLuint cur = static_cast<GLuint>(1 + i);
		GLuint next = static_cast<GLuint>(1 + (i + 1) % segments);
		// plane.obj와 같은 감김 방향
		indices.push_back(Arr3{ 0u, next, cur });
	}
}

void BloodPoolManager::init(int maxCount) {
	std::vector<Vertex> vertices;
	std::vector<Arr3> indices;
	makeDisc(28, vertices, indices);

	for (int i = 0; i < maxCount; ++i) {
		BloodPoolMesh* pool = new BloodPoolMesh(vertices, indices);
		pool->color = color;
		pool->opacity = 0.f;
		pool->active = false;

		// 웅덩이끼리 겹칠 때 깜빡이지 않게 높이를 아주 조금씩 다르게
		pool->heightOffset = 0.002f + 0.0004f * i;

		pools.push_back(pool);
		meshes.push_back(pool);
	}
}

void BloodPoolManager::reset() {
	for (BloodPoolMesh* pool : pools) {
		pool->active = false;
		pool->opacity = 0.f;
	}
}

void BloodPoolManager::spawn(const glm::vec3& worldPos) {
	if (pools.empty()) return;

	// 빈 자리가 있으면 사용, 없으면 가장 오래된 웅덩이를 재사용
	BloodPoolMesh* target = nullptr;
	for (BloodPoolMesh* pool : pools) {
		if (!pool->active) { target = pool; break; }
	}
	if (!target) {
		target = pools[0];
		for (BloodPoolMesh* pool : pools) {
			if (pool->age > target->age) target = pool;
		}
	}

	target->active = true;
	target->age = 0.f;
	target->position = glm::vec3(worldPos.x, 0.f, worldPos.z);
	target->maxRadius = Random::flt(minRadius, maxRadius);
	target->opacity = maxOpacity;

	// 웅덩이마다 색을 살짝 다르게
	float shade = Random::flt(0.85f, 1.1f);
	target->color = color * shade;

	applyTransform(target, 0.05f);
}

void BloodPoolManager::applyTransform(BloodPoolMesh* pool, float radius) {
	// 생성 위치로부터 고정된 회전각(위치 기반)으로 모양이 서로 다르게 보이게
	float spin = std::fmod(std::abs(pool->position.x * 37.f + pool->position.z * 91.f), 360.f);

	pool->transform =
		glm::translate(glm::mat4(1.f), pool->position + glm::vec3(0.f, pool->heightOffset, 0.f))
		* glm::rotate(glm::mat4(1.f), glm::radians(spin), glm::vec3(0.f, 1.f, 0.f))
		* glm::scale(glm::mat4(1.f), glm::vec3(radius, 1.f, radius));
}

void BloodPoolManager::update(float deltaTime) {
	for (BloodPoolMesh* pool : pools) {
		if (!pool->active) continue;

		pool->age += deltaTime;

		// 1) 퍼지기: 처음엔 빠르게, 끝에선 천천히 (ease-out)
		float t = glm::clamp(pool->age / growTime, 0.f, 1.f);
		float eased = 1.f - (1.f - t) * (1.f - t) * (1.f - t);
		float radius = glm::mix(0.05f, pool->maxRadius, eased);

		// 2) 유지 후 서서히 투명해짐
		float fadeStart = growTime + stayTime;
		if (fadeOut && pool->age > fadeStart) {
			float f = glm::clamp((pool->age - fadeStart) / fadeTime, 0.f, 1.f);
			pool->opacity = maxOpacity * (1.f - f);

			if (f >= 1.f) {
				pool->active = false;
				pool->opacity = 0.f;
				continue;
			}
		}
		else {
			pool->opacity = maxOpacity;
		}

		applyTransform(pool, radius);
	}
}
