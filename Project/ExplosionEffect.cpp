#include "ExplosionEffect.h"
#include "global.h"
#include <cmath>

void ExplosionEffect::makeSphere(int slices, int stacks, std::vector<Vertex>& vertices, std::vector<Arr3>& indices) {
	vertices.clear();
	indices.clear();

	const float pi = 3.14159265f;
	for (int i = 0; i <= stacks; ++i) {
		float v = (float)i / stacks;
		float phi = v * pi; // 0(위) ~ pi(아래)
		for (int j = 0; j <= slices; ++j) {
			float u = (float)j / slices;
			float theta = u * 2.f * pi;
			glm::vec3 n(std::sin(phi) * std::cos(theta), std::cos(phi), std::sin(phi) * std::sin(theta));

			Vertex vert;
			vert.position = n;
			vert.Normal = n;
			vert.TexCoords = glm::vec2(u, v);
			vertices.push_back(vert);
		}
	}

	int row = slices + 1;
	for (int i = 0; i < stacks; ++i) {
		for (int j = 0; j < slices; ++j) {
			GLuint a = (GLuint)(i * row + j);
			GLuint b = (GLuint)((i + 1) * row + j);
			GLuint c = (GLuint)((i + 1) * row + j + 1);
			GLuint d = (GLuint)(i * row + j + 1);
			indices.push_back(Arr3{ a, b, c });
			indices.push_back(Arr3{ a, c, d });
		}
	}
}

void ExplosionEffect::init(int maxCount) {
	std::vector<Vertex> vertices;
	std::vector<Arr3> indices;
	makeSphere(14, 10, vertices, indices);

	explosions.resize(maxCount);
	for (Explosion& e : explosions) {
		e.mesh = new Mesh(vertices, indices, std::vector<Texture>{});
		e.mesh->opacity = 0.f;
	}

	flashLight.intensity = 0.f;
	lightManger.add(flashLight);
}

void ExplosionEffect::reset() {
	for (Explosion& e : explosions) {
		e.active = false;
		if (e.mesh) e.mesh->opacity = 0.f;
	}
	flashTime = 0.f;
	flashLight.intensity = 0.f;
}

void ExplosionEffect::spawn(const glm::vec3& position, float size, float duration) {
	if (explosions.empty()) return;

	// 빈 자리, 없으면 가장 오래된 것 재사용
	Explosion* target = nullptr;
	for (Explosion& e : explosions) {
		if (!e.active) { target = &e; break; }
	}
	if (!target) {
		target = &explosions[0];
		for (Explosion& e : explosions) {
			if (e.age / e.duration > target->age / target->duration) target = &e;
		}
	}

	target->active = true;
	target->position = position;
	target->age = 0.f;
	target->duration = duration;
	target->maxRadius = size;

	// 폭발 위쪽에서 비추는 섬광 (구 안쪽에 두면 바깥면이 어두워져서 위에 둔다)
	flashLight.position = position + glm::vec3(0.f, size + 0.6f, 0.f);
	flashPeak = glm::max(flashPeak * (flashTime / flashDuration), 4.f + 6.f * size);
	flashTime = flashDuration;
}

void ExplosionEffect::update(float deltaTime) {
	for (Explosion& e : explosions) {
		if (!e.active) continue;

		e.age += deltaTime;
		float t = e.age / e.duration;
		if (t >= 1.f) {
			e.active = false;
			e.mesh->opacity = 0.f;
			continue;
		}

		// 크기: 처음에 빠르게 커지고 끝에서 천천히 (ease-out)
		float grow = 1.f - (1.f - t) * (1.f - t) * (1.f - t);
		float radius = glm::mix(0.15f * e.maxRadius, e.maxRadius, grow);

		// 색: 밝은 노랑 → 주황 → 검붉은 연기
		glm::vec3 hot(1.f, 0.92f, 0.45f);
		glm::vec3 fire(1.f, 0.45f, 0.08f);
		glm::vec3 smoke(0.25f, 0.08f, 0.05f);
		e.mesh->color = t < 0.35f
			? glm::mix(hot, fire, t / 0.35f)
			: glm::mix(fire, smoke, (t - 0.35f) / 0.65f);

		// 투명도: 처음엔 진하게, 점점 투명하게
		e.mesh->opacity = 0.85f * (1.f - t * t);

		e.mesh->transform =
			glm::translate(glm::mat4(1.f), e.position)
			* glm::scale(glm::mat4(1.f), glm::vec3(radius));
	}

	flashTime = glm::max(0.f, flashTime - deltaTime);
	flashLight.intensity = flashPeak * (flashTime / flashDuration);
	if (flashTime <= 0.f) flashPeak = 0.f;
}

void ExplosionEffect::draw() {
	// 반투명 구가 뒤쪽 물체를 가리지 않도록 깊이 쓰기를 끄고 그린다
	glDepthMask(GL_FALSE);
	for (Explosion& e : explosions) {
		if (e.active) e.mesh->draw();
	}
	glDepthMask(GL_TRUE);
}

void ExplosionEffect::release() {
	lightManger.remove(flashLight);
	for (Explosion& e : explosions) {
		delete e.mesh;
		e.mesh = nullptr;
	}
	explosions.clear();
}
