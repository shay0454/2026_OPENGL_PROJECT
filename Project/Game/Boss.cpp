#include "Boss.h"
#include "../Collision/Collision.h"
#include "../global.h"
#include <algorithm>
#include <cmath>

namespace {
	float distanceXZ(const glm::vec3& a, const glm::vec3& b) {
		float dx = a.x - b.x;
		float dz = a.z - b.z;
		return std::sqrt(dx * dx + dz * dz);
	}

	glm::vec3 flatNormalize(glm::vec3 v) {
		v.y = 0.f;
		float len = std::sqrt(v.x * v.x + v.z * v.z);
		return len > 1e-5f ? v / len : glm::vec3(0.f);
	}

	// XZ 평면에서 y축 기준 회전
	glm::vec3 rotateY(const glm::vec3& v, float degrees) {
		float r = glm::radians(degrees);
		float c = std::cos(r), s = std::sin(r);
		return glm::vec3(v.x * c + v.z * s, 0.f, -v.x * s + v.z * c);
	}

	// from → to 부호 있는 각도(도). 양수면 rotateY(+)
	float signedAngle(const glm::vec3& from, const glm::vec3& to) {
		float cross = from.z * to.x - from.x * to.z;
		float dot = from.x * to.x + from.z * to.z;
		return glm::degrees(std::atan2(cross, dot));
	}

	// 맵 경계(투명벽)·배리어와 겹치지 않는 위치인지
	bool canStandOnMap(const Map& map, const glm::vec3& position, float radius) {
		for (const MapBoundary& boundary : map.getBoundaries()) {
			if (collidesCircleBox(position, radius, boundary.position, boundary.collider.halfSize)) return false;
		}
		const Collider& wall = map.getBarrierCollider();
		if (wall.type != ColliderType::Box) return true;
		for (const glm::vec3& center : map.getBarrierPositions()) {
			if (collidesCircleBox(position, radius, center, wall.halfSize)) return false;
		}
		return true;
	}

	// 포탄 이동 구간(start → end)이 경계·배리어에 처음 닿는 지점
	bool shellHitsWall(const Map& map, const glm::vec3& start, const glm::vec3& end, glm::vec3& hitPosition) {
		float closest = 2.f, time;
		for (const MapBoundary& boundary : map.getBoundaries()) {
			if (segmentBox(start, end, boundary.position, boundary.collider.halfSize, time) && time < closest) closest = time;
		}
		const Collider& wall = map.getBarrierCollider();
		if (wall.type == ColliderType::Box) {
			for (const glm::vec3& center : map.getBarrierPositions()) {
				if (segmentBox(start, end, center, wall.halfSize, time) && time < closest) closest = time;
			}
		}
		if (closest > 1.f) return false;
		hitPosition = glm::mix(start, end, closest);
		return true;
	}
}

Boss::Boss(ParsingObj& loader) {
	tank = new LowPolyTank(loader);
	tank->setWeapon(LowPolyTank::Weapon::Cannon);

	// 보스 색: 검붉은 차체 + 어두운 바퀴·궤도
	for (Mesh* mesh : tank->meshes) {
		glm::vec3 c = mesh->color;
		float brightness = (c.r + c.g + c.b) / 3.f;
		glm::vec3 bossColor = brightness < 0.25f
			? glm::vec3(0.12f, 0.1f, 0.1f)                 // 궤도·바퀴
			: glm::vec3(0.55f, 0.12f, 0.1f) * (brightness / 0.45f); // 차체·포탑
		mesh->color = glm::clamp(bossColor, glm::vec3(0.f), glm::vec3(1.f));
		baseColors[mesh] = mesh->color;
	}

	// 포탑 위 조명을 붉은 경고등으로
	Light& light = tank->getTopLight();
	light.color = glm::vec3(1.f, 0.15f, 0.1f);
	light.intensity = 0.f;
}

Boss::~Boss() {
	setVisible(false);
	delete tank;
}

void Boss::setVisible(bool visible) {
	if (visible && !inModels) {
		models.push_back(tank);
		inModels = true;
	}
	else if (!visible && inModels) {
		models.erase(std::remove(models.begin(), models.end(), tank), models.end());
		inModels = false;
	}

	if (visible && !lightRegistered) {
		lightManger.add(tank->getTopLight());
		lightRegistered = true;
	}
	else if (!visible && lightRegistered) {
		lightManger.remove(tank->getTopLight());
		lightRegistered = false;
	}
}

void Boss::spawn(const glm::vec3& gatePos, const glm::vec3& target) {
	state = State::Entering;
	hp = maxHp;
	entryTarget = target;
	fireCooldown = 2.f; // 등장 직후 바로 쏘지 않게
	chargeTimer = -1.f;
	strafeTimer = 0.f;
	moveState = MoveState::Strafe;
	hitFlash = 0.f;
	dyingTime = 0.f;
	shells.clear();
	pendingDamage = 0;
	pendingExplosions.clear();

	tank->reset();
	tank->transform = glm::translate(glm::mat4(1.f), glm::vec3(gatePos.x, 0.f, gatePos.z))
		* glm::scale(glm::mat4(1.f), glm::vec3(bodyScale));
	aimDirection = flatNormalize(target - gatePos);
	tank->aimAt(getPosition() + aimDirection * 5.f);

	setVisible(true);
	applyColors();
}

void Boss::reset() {
	state = State::Inactive;
	shells.clear();
	pendingDamage = 0;
	pendingExplosions.clear();
	hitFlash = 0.f;
	setVisible(false);
}

void Boss::update(float deltaTime, const glm::vec3& playerPos, float playerRadius, const Map& map) {
	if (state == State::Inactive || state == State::Dead) return;

	hitFlash = glm::max(0.f, hitFlash - deltaTime);
	lightPulse += deltaTime;

	if (state == State::Dying) {
		updateDying(deltaTime);
		updateShells(deltaTime, playerPos, playerRadius, map);
		applyColors();
		return;
	}

	if (state == State::Entering) {
		// 출입구에서 지정 위치까지 직진 (맵 밖에서 들어오므로 벽 판정 없음)
		glm::vec3 pos = getPosition();
		glm::vec3 to = entryTarget - pos;
		to.y = 0.f;
		if (glm::dot(to, to) < 0.05f) {
			tank->moveDirection = glm::vec3(0.f);
			state = State::Fighting;
		}
		else {
			tank->setMoveSpeed(enterSpeed);
			tank->moveDirection = flatNormalize(to);
			tank->update(deltaTime);
		}
	}
	else {
		moveBody(deltaTime, playerPos, playerRadius, map);
	}

	// 발사 예고 중에도 차체 회전과 관계없이 조준 방향을 유지한다.
	if (chargeTimer >= 0.f) {
		tank->aimAt(getPosition() + aimDirection * 5.f);
		chargeTimer -= deltaTime;
		if (chargeTimer < 0.f) fire();
	}
	else {
		rotateTurret(deltaTime, playerPos);
		if (state == State::Fighting) tryFire(playerPos);
	}
	updateShells(deltaTime, playerPos, playerRadius, map);

	// 경고등: 평소엔 붉게 맥동(분노 시 빠르게), 발사 예고 중엔 밝은 주황으로 번쩍임
	Light& light = tank->getTopLight();
	fireFlash = glm::max(0.f, fireFlash - deltaTime);
	if (fireFlash > 0.f) {
		light.color = glm::vec3(1.f, 0.75f, 0.3f);
		light.intensity = 10.f;
	}
	else if (chargeTimer >= 0.f) {
		float k = 1.f - chargeTimer / telegraphTime; // 0 → 1
		bool on = std::fmod(k * telegraphTime, 0.1f) < 0.06f;
		light.color = glm::vec3(1.f, 0.6f, 0.15f);
		light.intensity = on ? 6.f + 6.f * k : 1.5f;
	}
	else {
		float speed = isEnraged() ? 9.f : 3.f;
		light.color = glm::vec3(1.f, 0.15f, 0.1f);
		light.intensity = 2.f + 1.5f * (0.5f + 0.5f * std::sin(lightPulse * speed));
	}

	applyColors();
}

void Boss::moveBody(float deltaTime, const glm::vec3& playerPos, float playerRadius, const Map& map) {
	glm::vec3 pos = getPosition();
	glm::vec3 toPlayer = flatNormalize(playerPos - pos);
	float dist = distanceXZ(playerPos, pos);

	// 상태마다 전환 거리를 다르게 해 경계에서 반복 전환을 방지한다.
	if (dist >= preferredMax + distanceMargin) {
		moveState = MoveState::Approach;
	}
	else if (dist <= preferredMin - distanceMargin) {
		moveState = MoveState::Retreat;
	}
	else if ((moveState == MoveState::Approach && dist <= preferredMax - distanceMargin) ||
		(moveState == MoveState::Retreat && dist >= preferredMin + distanceMargin)) {
		moveState = MoveState::Strafe;
	}

	glm::vec3 dir(0.f);
	float speed = moveSpeed;
	if (moveState == MoveState::Approach) {
		dir = toPlayer;
	}
	else if (moveState == MoveState::Retreat) {
		dir = -toPlayer;
	}
	else {
		strafeTimer -= deltaTime;
		if (strafeTimer <= 0.f) {
			strafeSign = Random::flt(0.f, 1.f) < 0.5f ? -1.f : 1.f;
			strafeTimer = Random::flt(2.f, 3.5f);
		}
		dir = glm::vec3(-toPlayer.z, 0.f, toPlayer.x) * strafeSign;
		speed = moveSpeed * 0.6f;
	}

	if (glm::dot(dir, dir) < 1e-6f) {
		tank->moveDirection = glm::vec3(0.f);
		return;
	}

	tank->setMoveSpeed(speed);
	tank->moveDirection = dir;
	tank->update(deltaTime);

	// 벽·플레이어와 겹치면 축별로 되돌린다 (벽을 따라 미끄러짐)
	glm::vec3 after = getPosition();
	float minPlayerDist = radius + playerRadius;
	auto canStand = [&](const glm::vec3& p) {
		return canStandOnMap(map, p, radius) && distanceXZ(p, playerPos) >= minPlayerDist;
	};

	glm::vec3 resolved = pos;
	glm::vec3 candidate = resolved;
	candidate.x = after.x;
	if (canStand(candidate)) resolved.x = candidate.x;
	candidate = resolved;
	candidate.z = after.z;
	if (canStand(candidate)) resolved.z = candidate.z;
	else if (strafeTimer > 0.f) strafeSign = -strafeSign; // 벽에 막히면 반대로 돌기

	tank->transform[3].x = resolved.x;
	tank->transform[3].z = resolved.z;
	tank->syncTopLightPosition();
}

void Boss::rotateTurret(float deltaTime, const glm::vec3& playerPos) {
	glm::vec3 target = flatNormalize(playerPos - getPosition());
	if (glm::dot(target, target) < 1e-6f) return;

	float angle = signedAngle(aimDirection, target);
	float maxStep = (isEnraged() ? enragedTurnRate : turnRate) * deltaTime;
	float step = glm::clamp(angle, -maxStep, maxStep);
	aimDirection = flatNormalize(rotateY(aimDirection, step));

	tank->aimAt(getPosition() + aimDirection * 5.f);
}

void Boss::tryFire(const glm::vec3& playerPos) {
	// 쿨다운은 updateShells 전에 프레임마다 줄어든다
	if (fireCooldown > 0.f) return;

	glm::vec3 pos = getPosition();
	if (distanceXZ(playerPos, pos) > fireRange) return;

	glm::vec3 target = flatNormalize(playerPos - pos);
	if (std::abs(signedAngle(aimDirection, target)) > aimTolerance) return;

	// 바로 쏘지 않고 예고 시작 (조준 방향은 이 순간 고정)
	chargeTimer = telegraphTime;
}

void Boss::fire() {
	chargeTimer = -1.f;
	if (state != State::Fighting) return;

	glm::vec3 muzzle = tank->getMuzzlePosition();
	float lifetime = fireRange / shellSpeed + 0.5f;

	if (isEnraged()) {
		for (float offset : { -spreadAngle, 0.f, spreadAngle }) {
			shells.emplace_back(muzzle, rotateY(aimDirection, offset), shellSpeed, lifetime, true);
		}
		fireCooldown = enragedFireInterval;
	}
	else {
		shells.emplace_back(muzzle, aimDirection, shellSpeed, lifetime, true);
		fireCooldown = fireInterval;
	}

	// 발사 순간 경고등을 강하게 번쩍임
	fireFlash = 0.12f;
}

void Boss::updateShells(float deltaTime, const glm::vec3& playerPos, float playerRadius, const Map& map) {
	fireCooldown = glm::max(0.f, fireCooldown - deltaTime);

	float hitReach = playerRadius + shellRadius;
	for (size_t i = 0; i < shells.size();) {
		Bullet& shell = shells[i];
		glm::vec3 previous = shell.position;
		shell.update(deltaTime);

		bool remove = false;
		glm::vec3 hitPosition;
		if (shellHitsWall(map, previous, shell.position, hitPosition)) {
			pendingExplosions.push_back({ hitPosition, 0.45f });
			remove = true;
		}
		else if (distanceXZ(shell.position, playerPos) <= hitReach) {
			pendingDamage += shellDamage;
			pendingHitDir += shell.direction;
			pendingExplosions.push_back({ shell.position, 0.55f });
			remove = true;
		}
		else if (shell.isExpired()) {
			pendingExplosions.push_back({ shell.position, 0.35f });
			remove = true;
		}

		if (remove) shells.erase(shells.begin() + i);
		else ++i;
	}
}

void Boss::updateDying(float deltaTime) {
	dyingTime += deltaTime;
	tank->moveDirection = glm::vec3(0.f);

	// 차체 곳곳에서 연쇄 폭발
	nextDyingBlast -= deltaTime;
	if (nextDyingBlast <= 0.f) {
		glm::vec3 offset(Random::flt(-0.7f, 0.7f), Random::flt(0.2f, 0.8f), Random::flt(-0.7f, 0.7f));
		pendingExplosions.push_back({ getPosition() + offset, Random::flt(0.5f, 0.9f) });
		nextDyingBlast = Random::flt(0.12f, 0.25f);
	}

	Light& light = tank->getTopLight();
	light.color = glm::vec3(1.f, 0.15f, 0.1f);
	light.intensity = 3.f * (1.f - dyingTime / dyingDuration);

	if (dyingTime >= dyingDuration) {
		// 마지막 큰 폭발 후 사라짐
		pendingExplosions.push_back({ getPosition() + glm::vec3(0.f, 0.5f, 0.f), 1.8f });
		state = State::Dead;
		setVisible(false);
	}
}

bool Boss::takeDamage(int damage) {
	if (!isAlive()) return false;

	hp -= damage;
	hitFlash = 0.08f;

	if (hp <= 0) {
		hp = 0;
		state = State::Dying;
		dyingTime = 0.f;
		chargeTimer = -1.f;
		nextDyingBlast = 0.f;
		shells.clear();
	}
	return true;
}

bool Boss::blocks(const glm::vec3& pos, float r) const {
	if (!isVisible()) return false;
	return distanceXZ(pos, glm::vec3(tank->transform[3])) < radius + r;
}

int Boss::takePlayerHits(glm::vec3* hitDirection) {
	int damage = pendingDamage;
	if (hitDirection && damage > 0) {
		*hitDirection = flatNormalize(pendingHitDir);
	}
	pendingDamage = 0;
	pendingHitDir = glm::vec3(0.f);
	return damage;
}

std::vector<Boss::ExplosionEvent> Boss::takeExplosions() {
	std::vector<ExplosionEvent> result;
	result.swap(pendingExplosions);
	return result;
}

void Boss::drawShells(Mesh& shellMesh) {
	for (const Bullet& shell : shells) {
		float yaw = std::atan2(-shell.direction.x, -shell.direction.z);
		shellMesh.transform = glm::translate(glm::mat4(1.f), shell.position);
		shellMesh.transform = glm::rotate(shellMesh.transform, yaw, glm::vec3(0.f, 1.f, 0.f));
		shellMesh.transform = glm::scale(shellMesh.transform, glm::vec3(0.12f, 0.12f, 0.22f));
		shellMesh.draw();
	}
}

void Boss::applyColors() {
	float dying = state == State::Dying ? glm::clamp(dyingTime / dyingDuration, 0.f, 1.f) : 0.f;

	for (Mesh* mesh : tank->meshes) {
		auto it = baseColors.find(mesh);
		if (it == baseColors.end()) continue;

		glm::vec3 c = it->second;
		if (hitFlash > 0.f) c = glm::mix(c, glm::vec3(1.f), 0.7f);           // 피격: 하얗게
		if (dying > 0.f) c = glm::mix(c, glm::vec3(0.05f), dying * 0.8f);     // 사망: 그을림
		mesh->color = c;
	}
}
