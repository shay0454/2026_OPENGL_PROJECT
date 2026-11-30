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

	// 탱크를 XZ 평면의 원으로, 배리어를 사각형으로 보고 충돌을 검사한다.
	bool canOccupy(const glm::vec3& position, float radius) const {
		if (std::abs(position.x) + radius > totalWidth * 0.5f ||
			std::abs(position.z) + radius > totalDepth * 0.5f) return false;

		for (const glm::vec3& center : barrierPositions) {
			float closestX = glm::clamp(position.x, center.x - 0.5f, center.x + 0.5f);
			float closestZ = glm::clamp(position.z, center.z - 0.5f, center.z + 0.5f);
			float dx = position.x - closestX;
			float dz = position.z - closestZ;
			if (dx * dx + dz * dz < radius * radius) return false;
		}
		return true;
	}

	// 탄의 이동 구간과 배리어 사각형의 교차점 중 가장 가까운 곳을 구한다.
	bool hitBarrier(const glm::vec3& from, const glm::vec3& to, glm::vec3& hitPosition) const {
		glm::vec3 delta = to - from;
		float closest = 1.f;
		bool hit = false;
		for (const glm::vec3& center : barrierPositions) {
			float enter = 0.f;
			float exit = 1.f;
			bool intersects = true;
			for (int axis : { 0, 2 }) {
				float minEdge = center[axis] - 0.5f;
				float maxEdge = center[axis] + 0.5f;
				if (std::abs(delta[axis]) < 1e-6f) {
					if (from[axis] < minEdge || from[axis] > maxEdge) { intersects = false; break; }
					continue;
				}
				float a = (minEdge - from[axis]) / delta[axis];
				float b = (maxEdge - from[axis]) / delta[axis];
				enter = glm::max(enter, glm::min(a, b));
				exit = glm::min(exit, glm::max(a, b));
				if (enter > exit) { intersects = false; break; }
			}
			if (intersects && enter <= closest) {
				closest = enter;
				hit = true;
			}
		}
		if (hit) hitPosition = from + delta * closest;
		return hit;
	}

	void drawBarriers() {
		if (!barrier) return;
		for (const glm::vec3& position : barrierPositions) {
			barrier->transform = glm::translate(glm::mat4(1.f), position);
			barrier->draw();
		}
	}
};
