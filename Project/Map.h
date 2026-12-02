#pragma once
#include <cmath>
#include <vector>
#include "ParsingObj.h"

// 플레이 공간 바깥에 1칸 두께의 배리어를 배치한다.
class Map {
private:
	Mesh* barrier = nullptr;
	std::vector<glm::vec3> barrierPositions;

public:
	static const int width = 20;
	static const int depth = 16;
	static const int barrierSize = 1;
	static const int totalWidth = width + barrierSize * 2;
	static const int totalDepth = depth + barrierSize * 2;

	explicit Map(ParsingObj& loader) {
		barrier = loader.loadMeshlFromObj("assets/models/primitives/barrier.obj");
		if (!barrier) return;
		barrier->color = { 0.42f, 0.40f, 0.36f };
		barrier->collider = Collider::box({ 0.5f, 0.5f });

		const float barrierX = totalWidth * 0.5f - 0.5f;
		const float barrierZ = totalDepth * 0.5f - 0.5f;
		// 상단과 하단의 중앙, 좌우 중앙에 각각 2칸은 출입구로 설정
		for (int i = 0; i < totalWidth; ++i) {
			float x = -barrierX + i;
			if (std::abs(x) < 1.f) continue;
			barrierPositions.push_back({ x, 0.f, -barrierZ });
			barrierPositions.push_back({ x, 0.f, barrierZ });
		}
		for (int i = 1; i < totalDepth - 1; ++i) {
			float z = -barrierZ + i;
			if (std::abs(z) < 1.f) continue;
			barrierPositions.push_back({ -barrierX, 0.f, z });
			barrierPositions.push_back({ barrierX, 0.f, z });
		}
	}

	~Map() { delete barrier; }
	Map(const Map&) = delete;
	Map& operator=(const Map&) = delete;

	bool isReady() const { return barrier != nullptr; }
	const Collider& getBarrierCollider() const { return barrier->collider; }
	const std::vector<glm::vec3>& getBarrierPositions() const { return barrierPositions; }

	void drawBarriers() {
		if (!barrier) return;
		for (const glm::vec3& position : barrierPositions) {
			barrier->transform = glm::translate(glm::mat4(1.f), position);
			barrier->draw();
		}
	}
};
