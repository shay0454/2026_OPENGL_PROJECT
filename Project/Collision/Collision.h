#pragma once
#include"glm/glm.hpp"
#include"../Graphics/Vertex.h"
#include"../Graphics/Mesh.h"
#include "Collider.h"

struct OBB {
    glm::vec3 center;    // 월드 중심
    glm::vec3 axis[3];   // 회전된 상자의 X, Y, Z 방향
    glm::vec3 halfSize;  // 각 방향으로의 반길이
};

bool separatedOnAxis(OBB& a, OBB& b, glm::vec3& aixs);
OBB makeOBB(Mesh& mesh, glm::mat4& world);
bool intersects(OBB& a, OBB& b);

// 각 객체는 메시의 모양을 공유하되 월드 위치는 따로 전달한다.
bool collidesCircleBox(const glm::vec3& circlePos, float radius,
    const glm::vec3& boxPos, const glm::vec2& halfSize);

bool segmentBox(const glm::vec3& start, const glm::vec3& end,
    const glm::vec3& boxPos, const glm::vec2& halfSize, float& time);

bool segmentCircle(const glm::vec3& start, const glm::vec3& end,
    const glm::vec3& center, float radius, float& time);
