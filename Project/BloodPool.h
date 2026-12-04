#pragma once
#include "Mesh.h"
#include <vector>

// 바닥에 깔리는 반투명 원판 하나
// meshes 벡터에 들어가 drawScene에서 그려지지만, 비활성이면 그리지 않는다.
class BloodPoolMesh : public Mesh {
public:
	bool active = false;

	glm::vec3 position{ 0.f };
	float age = 0.f;
	float maxRadius = 0.5f;
	float heightOffset = 0.002f; // 바닥과 깜빡임(z-fighting) 방지용

	BloodPoolMesh(std::vector<Vertex> v, std::vector<Arr3> i)
		: Mesh(v, i, std::vector<Texture>{}) {}

	void draw(glm::mat4 mat = glm::mat4(1.f)) override {
		if (!active) return;
		Mesh::draw(mat);
	}
};

// 적 처치 위치에 피웅덩이를 만들고, 점점 퍼졌다가 서서히 사라지게 관리
//
// 사용법:
//   init()  : 바닥(plane)을 meshes에 넣은 "뒤"에 호출 (반투명은 불투명 바닥 다음에 그려야 함)
//   spawn() : 처치 위치마다 호출
//   update(): 매 프레임
class BloodPoolManager {
public:
	std::vector<BloodPoolMesh*> pools;

	glm::vec3 color{ 0.55f, 0.03f, 0.03f };
	float maxOpacity = 0.75f;

	float growTime = 0.6f;   // 최대 크기까지 퍼지는 시간
	// 자국이 한 판 동안 맵에 계속 쌓이도록 기본은 사라지지 않음 (재시작 시 초기화)
	// 개수가 가득 차면 가장 오래된 웅덩이를 재사용한다
	bool fadeOut = false;
	float stayTime = 6.f;    // fadeOut일 때: 다 퍼진 뒤 유지되는 시간
	float fadeTime = 2.f;    // fadeOut일 때: 사라지는 시간
	float minRadius = 0.35f; // 최대 반지름 랜덤 범위
	float maxRadius = 0.55f;

	void init(int maxCount);
	void reset();
	void spawn(const glm::vec3& worldPos);
	void update(float deltaTime);

private:
	static void makeDisc(int segments, std::vector<Vertex>& vertices, std::vector<Arr3>& indices);
	void applyTransform(BloodPoolMesh* pool, float radius);
};
