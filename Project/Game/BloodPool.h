#pragma once
#include "../Graphics/Mesh.h"
#include <vector>

// 바닥에 깔리는 반투명 원판 하나
// meshes 벡터에 들어가 drawScene에서 그려지지만, 비활성이면 그리지 않는다.
class BloodPoolMesh : public Mesh {
public:
	bool active = false;

	glm::vec3 position{ 0.f };
	float age = 0.f;            // 마지막으로 생성·중첩된 뒤 지난 시간 (유지·페이드 기준)
	float growAge = 0.f;        // 퍼지기 애니메이션 경과 시간
	float startRadius = 0.05f;  // 퍼지기 시작 반지름 (중첩 시 현재 크기에서 시작)
	float currentRadius = 0.05f;
	float maxRadius = 0.5f;
	int stack = 1;              // 이 자리에서 처치된 횟수
	glm::vec3 baseColor{ 0.55f, 0.03f, 0.03f };
	float baseOpacity = 0.75f;  // 중첩될수록 높아짐
	float heightOffset = 0.002f; // 바닥과 깜빡임(z-fighting) 방지용

	BloodPoolMesh(std::vector<Vertex> v, std::vector<Arr3> i)
		: Mesh(v, i, std::vector<Texture>{}) {}

	void draw(glm::mat4 mat = glm::mat4(1.f)) override {
		if (!active) return;
		Mesh::draw(mat);
	}
};

// 적 처치 위치에 피웅덩이를 만들고 관리
// - 처치 위치에 원판이 퍼지고, 일정 시간 유지 후 서서히 사라진다
// - 기존 웅덩이 근처에서 또 처치하면 새로 만들지 않고 그 웅덩이가
//   더 커지고 색이 진해진다 (유지 시간도 다시 시작)
//
// 사용법:
//   init()  : 바닥(plane)을 meshes에 넣은 "뒤"에 호출 (반투명은 불투명 바닥 다음에 그려야 함)
//   spawn() : 처치 위치마다 호출
//   update(): 매 프레임
class BloodPoolManager {
public:
	BloodPoolManager() = default;
	~BloodPoolManager();
	BloodPoolManager(const BloodPoolManager&) = delete;
	BloodPoolManager& operator=(const BloodPoolManager&) = delete;
	std::vector<BloodPoolMesh*> pools;

	glm::vec3 color{ 0.55f, 0.03f, 0.03f };
	float maxOpacity = 0.75f;

	float growTime = 0.6f;   // 목표 크기까지 퍼지는 시간
	bool fadeOut = true;     // false면 사라지지 않음 (재시작 시 초기화)
	float stayTime = 30.f;   // 다 퍼진 뒤 유지되는 시간
	float fadeTime = 3.f;    // 사라지는 시간
	float minRadius = 0.35f; // 첫 웅덩이 반지름 랜덤 범위
	float maxRadius = 0.55f;

	// ===== 중첩 =====
	float mergeFactor = 0.9f;        // 기존 웅덩이 반지름 * 이 값 안에서 죽으면 합쳐짐
	float radiusPerStack = 0.15f;    // 중첩 1회당 커지는 반지름
	float maxStackRadius = 1.2f;     // 중첩으로 커질 수 있는 최대 반지름
	float darkenPerStack = 0.85f;    // 중첩 1회당 색 밝기 배율 (작을수록 빨리 검붉어짐)
	float opacityPerStack = 0.05f;   // 중첩 1회당 불투명도 증가
	float maxStackOpacity = 0.95f;

	void init(int maxCount);
	void reset();
	void spawn(const glm::vec3& worldPos);
	void update(float deltaTime);

private:
	void release();
	static void makeDisc(int segments, std::vector<Vertex>& vertices, std::vector<Arr3>& indices);
	void applyTransform(BloodPoolMesh* pool, float radius);
	BloodPoolMesh* findMergeTarget(const glm::vec3& worldPos);
	void merge(BloodPoolMesh* pool, const glm::vec3& worldPos);
};
