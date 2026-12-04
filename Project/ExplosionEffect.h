#pragma once
#include "Mesh.h"
#include "Light.h"
#include <vector>

// 폭발 이펙트: 반투명 구가 빠르게 커졌다가 투명해지며 사라진다.
// - 구 메시는 코드로 생성 (assets에 sphere.obj가 없어서)
// - 폭발 위쪽에 점광원을 잠깐 켜서 주변을 밝힌다
// - 반투명이므로 다른 물체를 다 그린 "뒤" draw()를 호출해야 한다 (깊이 쓰기 끄고 그림)
//
// 사용법:
//   init()  : GL 초기화 후 한 번 (lightManger에 섬광 조명 등록)
//   spawn() : 폭발 위치마다
//   update(): 매 프레임
//   draw()  : 매 프레임, 장면을 다 그린 뒤
class ExplosionEffect {
public:
	struct Explosion {
		Mesh* mesh = nullptr;
		bool active = false;
		glm::vec3 position{ 0.f };
		float age = 0.f;
		float duration = 0.5f;
		float maxRadius = 0.6f;
	};

	std::vector<Explosion> explosions;
	Light flashLight{ glm::vec3(0.f), glm::vec3(1.f, 0.55f, 0.15f), 0.f };

	void init(int maxCount = 24);
	void reset();
	// size: 최대 반지름(월드 단위)
	void spawn(const glm::vec3& position, float size = 0.6f, float duration = 0.5f);
	void update(float deltaTime);
	void draw();
	void release(); // 종료 시 메시·조명 정리

private:
	float flashTime = 0.f;
	float flashDuration = 0.35f;
	float flashPeak = 0.f;

	static void makeSphere(int slices, int stacks, std::vector<Vertex>& vertices, std::vector<Arr3>& indices);
};
