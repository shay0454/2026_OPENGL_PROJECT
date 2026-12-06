#include "Enemy.h"
#include "CreateCodes.h"
#include "../global.h"

void Enemy::spawn(const glm::vec3& spawnPos, int startHp, float speed) {
	active = true;
	hp = startHp;
	maxHp = startHp;

	position = spawnPos;
	position.y = 0.f;
	moveSpeed = speed;
	moveDirection = glm::vec3(0.f);
	walkTime = 0.f;

	contactCooldown = 0.f;
	hitFlashTime = 0.f;
	attackTime = -1.f;
	hitPending = false;
	hitReady = false;

	// 스폰 직후 맵 중앙 쪽을 바라보게
	glm::vec3 toCenter = -glm::vec3(position.x, 0.f, position.z);
	if (glm::dot(toCenter, toCenter) > 1e-6f) {
		heading = std::atan2(toCenter.x, toCenter.z);
	}

	update(0.f);
}

void Enemy::kill() {
	active = false;
	hp = 0;
	moveDirection = glm::vec3(0.f);
	attackTime = -1.f;
	hitPending = false;
	hitReady = false;
}

void Enemy::startAttack() {
	attackTime = 0.f;
	hitPending = true;
	hitReady = false;
	moveDirection = glm::vec3(0.f);
}

void Enemy::faceTowards(const glm::vec3& target) {
	glm::vec3 to = target - position;
	to.y = 0.f;
	if (glm::dot(to, to) > 1e-6f) {
		heading = std::atan2(to.x, to.z);
	}
}

void Enemy::setJointPose(const char* name, float degrees, const glm::vec3& offset) {
	Node* node = getJoint(name);
	node->rotation.x = degrees;
	node->mesh->transform =
		glm::translate(glm::mat4(1.f), node->position + offset)
		* glm::rotate(glm::mat4(1.f), glm::radians(degrees), glm::vec3(1.f, 0.f, 0.f));
}

void Enemy::resetUpperBodyPose() {
	// 몸통은 Robot::update가 건드리지 않으므로 직접 원위치
	setJointPose("torso", 0.f);
}

void Enemy::applyAttackPose() {
	// 로봇은 +z를 바라본다. x축 기준 음수 각도 = 팔이 앞으로 올라감
	float t = attackTime;
	float arm, lean, lunge;

	auto easeOut = [](float k) { return 1.f - (1.f - k) * (1.f - k); };
	auto smooth = [](float k) { return k * k * (3.f - 2.f * k); };

	if (t < ATTACK_WINDUP_END) {
		// 준비: 팔을 머리 위로, 몸은 살짝 뒤로 젖힘
		float k = easeOut(t / ATTACK_WINDUP_END);
		arm = -160.f * k;
		lean = -8.f * k;
		lunge = -0.3f * k;
	}
	else if (t < ATTACK_STRIKE_END) {
		// 타격: 빠르게 앞으로 내려찍음
		float k = (t - ATTACK_WINDUP_END) / (ATTACK_STRIKE_END - ATTACK_WINDUP_END);
		arm = glm::mix(-160.f, -50.f, k);
		lean = glm::mix(-8.f, 18.f, k);
		lunge = glm::mix(-0.3f, 0.9f, k);
	}
	else {
		// 회복: 원래 자세로
		float k = smooth(glm::clamp((t - ATTACK_STRIKE_END) / (ATTACK_DURATION - ATTACK_STRIKE_END), 0.f, 1.f));
		arm = glm::mix(-50.f, 0.f, k);
		lean = glm::mix(18.f, 0.f, k);
		lunge = glm::mix(0.9f, 0.f, k);
	}

	// 몸통을 앞으로 내밀며 기울인다 (충돌 위치는 그대로 두고 모습만 움직임)
	setJointPose("torso", lean, glm::vec3(0.f, 0.f, lunge));
	setJointPose("leftShoulder", arm);
	setJointPose("rightShoulder", arm);
	// 다리는 몸통의 자식이라 같이 기울어지므로, 반대로 돌려 바닥에 수직으로 세운다
	setJointPose("leftHip", -lean);
	setJointPose("rightHip", -lean);
}

bool Enemy::takeDamage(int damage) {
	if (!active) return false;

	hp -= damage;
	hitFlashTime = 0.08f;

	if (hp <= 0) {
		kill();
		return true;
	}
	return false;
}

void Enemy::chase(const glm::vec3& target, float stopDistance) {
	glm::vec3 toTarget = target - position;
	toTarget.y = 0.f;

	float distSq = glm::dot(toTarget, toTarget);

	if (distSq <= stopDistance * stopDistance) {
		// 플레이어에 붙었으면 제자리. 바라보는 방향만 맞춘다.
		moveDirection = glm::vec3(0.f);
		if (distSq > 1e-6f) {
			heading = std::atan2(toTarget.x, toTarget.z);
		}
		return;
	}

	// Robot::update에서 정규화하므로 방향만 넘긴다.
	moveDirection = toTarget;
}

void Enemy::update(float deltaTime) {
	if (!active) return;

	if (contactCooldown > 0.f) contactCooldown -= deltaTime;
	if (hitFlashTime > 0.f) hitFlashTime -= deltaTime;

	// 공격 진행: 공격 중에는 제자리에서 휘두른다
	if (isAttacking()) {
		moveDirection = glm::vec3(0.f);
		attackTime += deltaTime;
		if (hitPending && attackTime >= ATTACK_HIT_TIME) {
			hitPending = false;
			hitReady = true;
		}
		if (attackTime >= ATTACK_DURATION) {
			attackTime = -1.f;
		}
	}

	// 이동 + 걷기 애니메이션 (transform = translate * rotate)
	previousPosition = position;
	Robot::update(deltaTime);

	// 걷기 자세 위에 공격 자세를 덮어쓴다
	if (isAttacking()) applyAttackPose();
	else resetUpperBodyPose();

	// 원본 Robot이 너무 크므로 축소
	transform = transform * glm::scale(glm::mat4(1.f), glm::vec3(bodyScale));

	// 피격 깜빡임
	bool flashing = hitFlashTime > 0.f;
	for (size_t i = 0; i < meshes.size() && i < baseColors.size(); ++i) {
		meshes[i]->color = flashing ? glm::vec3(1.f) : baseColors[i];
	}
}

void Enemy::draw() {
	if (!active) return;
	Robot::draw();
}

void Enemy::saveBaseColors() {
	baseColors.clear();
	for (Mesh* mesh : meshes) {
		baseColors.push_back(mesh->color);
	}
}

Enemy* createEnemy() {
	Enemy* enemy = new Enemy();

	if (!buildRobotParts(enemy)) {
		delete enemy;
		return nullptr;
	}

	// 일반 적 색상 (플레이어 탱크와 구분되도록 붉은 계열)
	const glm::vec3 skin(0.85f, 0.72f, 0.58f);
	const glm::vec3 shirt(0.62f, 0.14f, 0.12f);
	const glm::vec3 sleeve(0.52f, 0.12f, 0.10f);
	const glm::vec3 pants(0.18f, 0.18f, 0.24f);

	enemy->getJoint("torso")->mesh->color = shirt;
	enemy->getJoint("torso")->mesh->collider = Collider::circle(enemy->radius);
	enemy->getJoint("head")->mesh->color = skin;
	enemy->getJoint("nose")->mesh->color = skin * 0.9f;
	enemy->getJoint("leftShoulder")->mesh->color = sleeve;
	enemy->getJoint("rightShoulder")->mesh->color = sleeve;
	enemy->getJoint("leftHip")->mesh->color = pants;
	enemy->getJoint("rightHip")->mesh->color = pants;

	enemy->saveBaseColors();
	enemy->active = false;

	models.push_back(enemy);
	return enemy;
}
