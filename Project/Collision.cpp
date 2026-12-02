#pragma once
#include"Collision.h"
#include <cmath>

OBB makeOBB(Mesh& mesh, glm::mat4& world) {
    OBB box;

    if (mesh.vertices.empty())
        return box;

    // mesh 자체의 최소·최대 좌표
    glm::vec3 minPos = mesh.vertices.front().position;
    glm::vec3 maxPos = minPos;

    for (const Vertex& vertex : mesh.vertices) {
        minPos = glm::min(minPos, vertex.position);
        maxPos = glm::max(maxPos, vertex.position);
    }

    glm::vec3 localCenter = (minPos + maxPos) * 0.5f;
    glm::vec3 localHalfSize = (maxPos - minPos) * 0.5f;

    // Mesh::draw()와 동일한 origin 보정
    glm::mat4 final =
        world * glm::translate(glm::mat4(1.f), -mesh.origin);

    box.center = glm::vec3(
        final * glm::vec4(localCenter, 1.f)
    );

    for (int i = 0; i < 3; ++i) {
        glm::vec3 direction(final[i]);
        float scale = glm::length(direction);

        if (scale > 0.f)
            box.axis[i] = direction / scale;

        box.halfSize[i] = localHalfSize[i] * scale;
    }

    return box;
}

bool separatedOnAxis(OBB& a,OBB& b,glm::vec3& axis) {
    float lengthSquared = glm::dot(axis, axis);

    // 평행한 축끼리 외적하면 방향이 거의 0이 된다.
    if (lengthSquared < 1e-12f)
        return false;

    float distance =
        std::abs(glm::dot(b.center - a.center, axis));

    float radiusA = 0.f;
    float radiusB = 0.f;

    for (int i = 0; i < 3; ++i) {
        radiusA += a.halfSize[i]
            * std::abs(glm::dot(a.axis[i], axis));

        radiusB += b.halfSize[i]
            * std::abs(glm::dot(b.axis[i], axis));
    }

    float tolerance = 1e-5f * std::sqrt(lengthSquared);

    return distance > radiusA + radiusB + tolerance;
}

bool intersects(OBB& a, OBB& b) {
    // 각 상자의 축 3개씩
    for (int i = 0; i < 3; ++i) {
        if (separatedOnAxis(a, b, a.axis[i]))
            return false;

        if (separatedOnAxis(a, b, b.axis[i]))
            return false;
    }

    // 두 상자의 축을 외적한 방향 9개
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            glm::vec3 axis =
                glm::cross(a.axis[i], b.axis[j]);

            if (separatedOnAxis(a, b, axis))
                return false;
        }
    }

    return true;
}

bool collidesCircleBox(const glm::vec3& circlePos, float radius,
    const glm::vec3& boxPos, const glm::vec2& halfSize) {
    glm::vec2 p(circlePos.x, circlePos.z);
    glm::vec2 center(boxPos.x, boxPos.z);
    glm::vec2 closest = glm::clamp(p, center - halfSize, center + halfSize);
    glm::vec2 offset = p - closest;
    return glm::dot(offset, offset) < radius * radius;
}

bool segmentBox(const glm::vec3& start, const glm::vec3& end,
    const glm::vec3& boxPos, const glm::vec2& halfSize, float& time) {
    glm::vec2 a(start.x, start.z), d(end.x - start.x, end.z - start.z);
    glm::vec2 center(boxPos.x, boxPos.z);
    float enter = 0.f, exit = 1.f;
    for (int axis = 0; axis < 2; ++axis) {
        float lo = center[axis] - halfSize[axis];
        float hi = center[axis] + halfSize[axis];
        if (std::abs(d[axis]) < 1e-6f) {
            if (a[axis] < lo || a[axis] > hi) return false;
            continue;
        }
        float t1 = (lo - a[axis]) / d[axis];
        float t2 = (hi - a[axis]) / d[axis];
        enter = glm::max(enter, glm::min(t1, t2));
        exit = glm::min(exit, glm::max(t1, t2));
        if (enter > exit) return false;
    }
    time = enter;
    return true;
}

bool segmentCircle(const glm::vec3& start, const glm::vec3& end,
    const glm::vec3& center, float radius, float& time) {
    glm::vec2 p(start.x - center.x, start.z - center.z);
    glm::vec2 d(end.x - start.x, end.z - start.z);
    float c = glm::dot(p, p) - radius * radius;
    if (c <= 0.f) { time = 0.f; return true; }
    float a = glm::dot(d, d);
    if (a < 1e-12f) return false;
    float b = glm::dot(p, d);
    float discriminant = b * b - a * c;
    if (discriminant < 0.f) return false;
    float t = (-b - std::sqrt(discriminant)) / a;
    if (t < 0.f || t > 1.f) return false;
    time = t;
    return true;
}
