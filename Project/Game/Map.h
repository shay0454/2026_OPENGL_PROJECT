#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "../Utils/ParsingObj.h"
#include "../Graphics/LightManager.h"

extern LightManager lightManger;
extern std::vector<Mesh*> meshes;

struct MapBoundary {
	glm::vec3 position;
	Collider collider;
};

// 플레이 공간 바깥에 1칸 두께의 배리어를 배치한다.
class Map {
private:
	Mesh* floor = nullptr;
	Mesh* barrier = nullptr;
	Mesh* cornerLightMesh = nullptr;
	std::vector<Light> cornerLights;
	std::vector<glm::vec3> barrierPositions;
	std::vector<MapBoundary> boundaries;

public:
	static const int width = 20;
	static const int depth = 16;
	static const int barrierSize = 1;
	static const int totalWidth = width + barrierSize * 2;
	static const int totalDepth = depth + barrierSize * 2;

	Map(ParsingObj& loader) {
		floor = loader.loadMeshlFromObj("assets/models/primitives/plane.obj");
		if (!floor) return;
		floor->scale(glm::vec3(totalWidth, 1.f, totalDepth));
		floor->color = { 0.776f, 0.710f, 0.541f };
		meshes.push_back(floor);

		barrier = loader.loadMeshlFromObj("assets/models/primitives/barrier.obj");
		if (!barrier) return;
		barrier->color = { 0.42f, 0.40f, 0.36f };
		barrier->collider = Collider::box({ 0.5f, 0.5f });
		cornerLightMesh = loader.loadMeshlFromObj("assets/models/map/corner_light.obj");
		if (cornerLightMesh) cornerLightMesh->color = { 0.85f, 0.82f, 0.70f };

		cornerLights.reserve(4);
		const float lightX = width * 0.5f + 0.5f;
		const float lightZ = depth * 0.5f + 0.5f;
		for (int x = -1; x <= 1; x += 2) {
			for (int z = -1; z <= 1; z += 2) {
				glm::vec3 position(x * lightX, 1.5f, z * lightZ);
				cornerLights.emplace_back(position, glm::vec3(1.f, 0.92f, 0.78f), 5.f);
				Light& light = cornerLights.back();
				light.type = LightType::Spot;
				light.direction = glm::normalize(glm::vec3(-position.x, -0.9f, -position.z));
				light.innerAngle = 40.f;
				light.outerAngle = 55.f;
			}
		}
		for (Light& light : cornerLights) lightManger.add(light);

		// 맵 바깥에 투명벽을 두어 출입구 끝까지 이동할 수 있게 한다.
		const float halfWidth = totalWidth * 0.5f;
		const float halfDepth = totalDepth * 0.5f;
		const float halfThickness = 0.05f;
		boundaries = {
			{ { -halfWidth - halfThickness, 0.f, 0.f }, Collider::box({ halfThickness, halfDepth + 2.f * halfThickness }) },
			{ { halfWidth + halfThickness, 0.f, 0.f }, Collider::box({ halfThickness, halfDepth + 2.f * halfThickness }) },
			{ { 0.f, 0.f, -halfDepth - halfThickness }, Collider::box({ halfWidth + 2.f * halfThickness, halfThickness }) },
			{ { 0.f, 0.f, halfDepth + halfThickness }, Collider::box({ halfWidth + 2.f * halfThickness, halfThickness }) }
		};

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

	~Map() {
		for (Light& light : cornerLights) lightManger.remove(light);
		meshes.erase(std::remove(meshes.begin(), meshes.end(), floor), meshes.end());
		delete floor;
		delete cornerLightMesh;
		delete barrier;
	}
	Map(const Map&) = delete;
	Map& operator=(const Map&) = delete;

	bool isReady() const { return floor != nullptr && barrier != nullptr && cornerLightMesh != nullptr; }
	const Collider& getBarrierCollider() const { return barrier->collider; }
	const std::vector<glm::vec3>& getBarrierPositions() const { return barrierPositions; }
	const std::vector<MapBoundary>& getBoundaries() const { return boundaries; }

	void drawBarriers() {
		if (!barrier) return;
		for (const glm::vec3& position : barrierPositions) {
			barrier->transform = glm::translate(glm::mat4(1.f), position);
			barrier->draw();
		}
		if (!cornerLightMesh) return;
		for (const Light& light : cornerLights) {
			float yaw = std::atan2(-light.direction.x, -light.direction.z);
			cornerLightMesh->transform = glm::translate(glm::mat4(1.f), light.position);
			cornerLightMesh->transform = glm::rotate(cornerLightMesh->transform, yaw, glm::vec3(0.f, 1.f, 0.f));
			cornerLightMesh->draw();
		}
	}
};
