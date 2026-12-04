#include<iostream>
#include"OpenGLInit.h"
#include"OpenGLShaderInit.h"
#include"Texture.h"
#include"Mesh.h"
#include"global.h"
#include"Random.h"
#include"TextureLoader.h"
#include"Light.h"
#include"LowPolyTank.h"
#include"Bullet.h"
#include"Map.h"
#include"EnemyManager.h"
#include"BloodPool.h"
#include"GameUI.h"
#include"PlayerHitFeedback.h"
#include"Boss.h"
#include"ExplosionEffect.h"

EnemyManager enemyManager;
BloodPoolManager bloodPools;
LowPolyTank* activeTank = nullptr;
std::vector<Bullet>* activeBullets = nullptr;
int tankHp = 100;
const float tankRadius = 0.4f;
std::string lastTitle;

GameState gameState = GameState::Title;
GameUI gameUI;
PlayerHitFeedback hitFeedback;
Boss* boss = nullptr;
ExplosionEffect explosions;
bool bossSpawned = false;
float victoryDelay = 0.f; // 보스 처치 후 결과 화면까지 잠깐 기다림

void resetGame() {
	enemyManager.reset();
	bloodPools.reset();
	tankHp = 100;
	if (activeTank) {
		activeTank->transform = glm::mat4(1.f);
		activeTank->moveDirection = glm::vec3(0.f);
	}
	if (activeBullets) activeBullets->clear();
	gameUI.reset(tankHp);
	if (activeTank) hitFeedback.reset(*activeTank);
	if (boss) boss->reset();
	explosions.reset();
	bossSpawned = false;
	victoryDelay = 0.f;
}

// 플레이어 피해 처리 (적·보스 공통). 무적 중이면 무시
void applyPlayerDamage(int damage, const glm::vec3& hitDirection, const glm::vec3& tankPos) {
	if (damage <= 0 || hitFeedback.isInvulnerable()) return;
	tankHp = glm::max(0, tankHp - damage);
	hitFeedback.trigger(hitDirection);
	gameUI.onPlayerDamaged(damage, tankPos);
	if (tankHp <= 0) gameState = GameState::Defeat;
}

void callback(GLFWwindow* window, int key, int scancode, int action, int mods) {
	if (action == GLFW_PRESS) {
		if (key == GLFW_KEY_ESCAPE) {
			glfwSetWindowShouldClose(window, true);
		}
		// 시작 화면: Enter로 게임 시작
		else if ((key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER) && gameState == GameState::Title) {
			resetGame();
			gameState = GameState::Playing;
		}
		// [디버그] 전투 중 B: 웨이브를 건너뛰고 바로 보스전 (제출 전 삭제하거나 발표용으로 유지)
		else if (key == GLFW_KEY_B && gameState == GameState::Playing && !bossSpawned) {
			enemyManager.debugSkipToBoss();
		}
		// 결과 화면: R로 재시작
		else if (key == GLFW_KEY_R &&
			(gameState == GameState::Victory || gameState == GameState::Defeat)) {
			resetGame();
			gameState = GameState::Playing;
		}
	}
}

void inputProcess(float deltaTime, LowPolyTank& tank) {
	tank.moveDirection = {
		static_cast<float>(glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) - static_cast<float>(glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS),
		0.f,
		static_cast<float>(glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) - static_cast<float>(glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
	};
	if (glfwGetKey(window, GLFW_KEY_1) == GLFW_PRESS) tank.setWeapon(LowPolyTank::Weapon::SingleShot);
	if (glfwGetKey(window, GLFW_KEY_2) == GLFW_PRESS) tank.setWeapon(LowPolyTank::Weapon::Automatic);
	if (glfwGetKey(window, GLFW_KEY_3) == GLFW_PRESS) tank.setWeapon(LowPolyTank::Weapon::Cannon);
}

void aimTankAtMouse(LowPolyTank& tank) {
	int windowWidth, windowHeight;
	int framebufferWidth, framebufferHeight;
	glfwGetWindowSize(window, &windowWidth, &windowHeight);
	glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
	if (windowWidth == 0 || windowHeight == 0 || framebufferWidth == 0 || framebufferHeight == 0) return;

	double mouseX, mouseY;
	glfwGetCursorPos(window, &mouseX, &mouseY);
	float x = 2.f * static_cast<float>(mouseX) / windowWidth - 1.f;
	float y = 1.f - 2.f * static_cast<float>(mouseY) / windowHeight;

	// 화면 좌표를 카메라의 가까운 면과 먼 면에 있는 월드 좌표로 변환.
	float aspect = static_cast<float>(framebufferWidth) / framebufferHeight;
	glm::mat4 inverseViewProjection = glm::inverse(curCamera->getProjection(aspect) * curCamera->getView());
	glm::vec4 nearPoint = inverseViewProjection * glm::vec4(x, y, -1.f, 1.f);
	glm::vec4 farPoint = inverseViewProjection * glm::vec4(x, y, 1.f, 1.f);
	nearPoint /= nearPoint.w;
	farPoint /= farPoint.w;

	// 마우스 방향의 직선과 바닥(y = 0)이 만나는 위치를 구한다.
	glm::vec3 direction = glm::vec3(farPoint - nearPoint);
	if (glm::abs(direction.y) < 1e-6f) return;
	float distance = -nearPoint.y / direction.y;
	if (distance < 0.f) return;
	tank.aimAt(glm::vec3(nearPoint) + direction * distance);
}

void update(float deltaTime, LowPolyTank& tank, std::vector<Bullet>& bullets,
	Light& explosionLight, float& explosionTime, float explosionDuration, const Map& map) {
	glm::vec3 previousTankPosition(tank.transform[3]);
	tank.update(deltaTime);
	hitFeedback.update(deltaTime, tank); // 넉백 이동도 아래 벽 충돌 처리를 거친다
	glm::vec3 displacement = glm::vec3(tank.transform[3]) - previousTankPosition;
	const float tankRadius = 0.55f;
	int steps = glm::max(1, static_cast<int>(std::ceil(glm::length(glm::vec2(displacement.x, displacement.z)) / 0.1f)));
	glm::vec3 step = displacement / static_cast<float>(steps);
	glm::vec3 position = previousTankPosition;
	for (int i = 0; i < steps; ++i) {
		glm::vec3 candidate = position;
		candidate.x += step.x;
		if (map.canOccupy(candidate, tankRadius) && !(boss && boss->blocks(candidate, tankRadius))) position.x = candidate.x;
		candidate = position;
		candidate.z += step.z;
		if (map.canOccupy(candidate, tankRadius) && !(boss && boss->blocks(candidate, tankRadius))) position.z = candidate.z;
	}
	tank.transform[3].x = position.x;
	tank.transform[3].z = position.z;
	tank.syncTopLightPosition();
	explosionTime = glm::max(0.f, explosionTime - deltaTime);
	for (size_t i = 0; i < bullets.size();) {
		glm::vec3 previousPosition = bullets[i].position;
		bullets[i].update(deltaTime);
		glm::vec3 hitPosition;
    bool hitWall = map.hitBarrier(previousPosition, bullets[i].position, hitPosition);

    if (hitWall)
        bullets[i].position = hitPosition;

    bool hitEnemy = enemyManager.hitByBullet(
        bullets[i].position,
        0.06f,
        bullets[i].explosive ? 30 : 10
    );

    bool hitBoss = !hitWall && !hitEnemy && boss &&
        boss->hitByBullet(bullets[i].position, 0.06f, bullets[i].explosive ? 30 : 10);

  if (hitWall || hitEnemy || hitBoss || bullets[i].isExpired()) {
			if (bullets[i].explosive) {
				explosions.spawn(bullets[i].position, 0.7f, 0.45f);
				explosionLight.position = bullets[i].position;
				float halfWidth = Map::totalWidth * 0.5f;
				float halfDepth = Map::totalDepth * 0.5f;
				explosionLight.position.x = glm::clamp(explosionLight.position.x, -halfWidth, halfWidth);
				explosionLight.position.z = glm::clamp(explosionLight.position.z, -halfDepth, halfDepth);
				explosionTime = explosionDuration;
			}
			bullets.erase(bullets.begin() + i);
		}
		else ++i;
	}
	explosionLight.intensity = 10.f * explosionTime / explosionDuration;

	const glm::vec3 tankPos(tank.transform[3]);
	enemyManager.update(deltaTime, tankPos, tankRadius);
	for (const glm::vec3& pos : enemyManager.takeKilledPositions()) bloodPools.spawn(pos);
	bloodPools.update(deltaTime);
	int bonus = 0;
	if (int clearedWave = enemyManager.takeClearedWave(&bonus)) {
		gameUI.onWaveCleared(clearedWave, bonus);
	}

	// 5웨이브 클리어 → 보스가 상단 출입구로 진입
	if (enemyManager.allWavesCleared && !bossSpawned && boss) {
		float gateZ = Map::totalDepth * 0.5f + 1.5f;
		boss->spawn(glm::vec3(0.f, 0.f, -gateZ), glm::vec3(0.f, 0.f, -(Map::totalDepth * 0.5f - 3.5f)));
		bossSpawned = true;
		gameUI.onBossAppear();
	}
	if (boss) {
		boss->update(deltaTime, tankPos, tankRadius, map);
		for (const Boss::ExplosionEvent& e : boss->takeExplosions()) explosions.spawn(e.position, e.size);
	}
	explosions.update(deltaTime);

	// 적은 내려찍는 순간, 보스는 포탄이 맞은 순간에만 피해. 맞은 직후 잠깐은 무적
	glm::vec3 hitDirection(0.f);
	applyPlayerDamage(enemyManager.checkPlayerContact(tankPos, tankRadius, &hitDirection), hitDirection, tankPos);
	if (boss) {
		glm::vec3 shellDirection(0.f);
		applyPlayerDamage(boss->takePlayerHits(&shellDirection), shellDirection, tankPos);
	}

	// 승리: 보스 처치 (연쇄 폭발이 끝난 뒤 잠깐 기다렸다가 결과 화면)
	if (boss && boss->isDefeated() && gameState == GameState::Playing) {
		victoryDelay += deltaTime;
		if (victoryDelay >= 1.2f) gameState = GameState::Victory;
	}
	std::string title = enemyManager.statusText() + " | HP " + std::to_string(tankHp);
	if (title != lastTitle) {
		glfwSetWindowTitle(window, title.c_str());
		lastTitle = title;
	}
}

int main() {
	if (OPENGLinit() != 0) {
		glfwTerminate();
		return 1;
	}

	texture = textureLoader.loadImg("assets/textures/palettes/gradient.png");
	make_vertexShaders();
	make_fragmentShaders();
	shaderProgramID = make_shaderProgram();

	Mesh* plane = pg.loadMeshlFromObj("assets/models/primitives/plane.obj");
	if (!plane) {
		glfwDestroyWindow(window);
		glfwTerminate();
		return 1;
	}
	plane->scale(glm::vec3(Map::totalWidth, 1.f, Map::totalDepth));
	plane->color = { 0.776f, 0.710f, 0.541f };
	meshes.push_back(plane);

	Map* map = new Map(pg);
	if (!map->isReady()) {
		delete map;
		delete plane;
		meshes.clear();
		glfwDestroyWindow(window);
		glfwTerminate();
		return 1;
	}

	LowPolyTank* tank = new LowPolyTank(pg);
	boss = new Boss(pg); // 보스는 등장 전까지 그려지지 않음
	tank->syncTopLightPosition();
	models.push_back(tank);
	lightManger.add(tank->getTopLight());
	Light tankSpotLight({ 0.f, 0.f, 0.f }, { 1.f, 0.9f, 0.76f }, 2.f);
	tankSpotLight.type = LightType::Spot;
	tankSpotLight.innerAngle = 15.f;
	tankSpotLight.outerAngle = 22.f;
	lightManger.add(tankSpotLight);

	Mesh* bulletMesh = pg.loadMeshlFromObj("assets/models/primitives/box.obj");
	bulletMesh->color = { 1.f, 0.8f, 0.2f };
	Mesh* bossShellMesh = pg.loadMeshlFromObj("assets/models/primitives/box.obj");
	bossShellMesh->color = { 1.f, 0.3f, 0.1f };
	explosions.init(24);
	std::vector<Bullet> bullets;
	const float bulletSpeed = 28.f;
	const float bulletLifetime = 2.f;
	const float automaticFireInterval = 60.f / 800.f;
	float fireCooldown = 0.f;
	bool wasFiring = false;
	const float flashDuration = 0.08f;
	float flashTime = 0.f;
	Light muzzleFlash({ 0.f, 0.f, 0.f }, { 1.f, 0.65f, 0.2f }, 0.f);
	lightManger.add(muzzleFlash);
	const float explosionDuration = 0.35f;
	float explosionTime = 0.f;
	Light explosionLight({ 0.f, 0.f, 0.f }, { 1.f, 0.45f, 0.1f }, 0.f);
	lightManger.add(explosionLight);


	// 바닥 뒤에 등록하여 반투명 피웅덩이를 바닥 위에 그린다.
	bloodPools.init(80); // 5웨이브 적 72마리 → 한 판 동안 자국이 모두 남음
	enemyManager.init(30, Map::totalWidth, Map::totalDepth);
	enemyManager.canOccupy = [map](const glm::vec3& position, float radius) {
		return map->canOccupy(position, radius);
	};
	activeTank = tank;
	activeBullets = &bullets;
	resetGame();
	gameUI.init();
	gameState = GameState::Title;

	InitBuffer();
	glfwSetWindowUserPointer(window, curCamera);
	glfwSetKeyCallback(window, callback);

	float wallHeight = 1.f;
	float cameraMargin = 0.3f;
	glm::vec3 cameraOffset(0.f, 8.f, 6.f);
	glm::vec3 viewDirection = glm::normalize(cameraOffset);
	curCamera->cameraTarget = { 0.f, wallHeight * 0.5f, 0.f };
	curCamera->cameraPosition = curCamera->cameraTarget + cameraOffset;
	const glm::vec3 baseCameraTarget = curCamera->cameraTarget; // 화면 흔들림 기준
	curCamera->perspectiveMode = false;
	curCamera->orthoHalfHeight =
		(Map::totalDepth * viewDirection.y + wallHeight * viewDirection.z) * 0.5f + cameraMargin;
	curCamera->orthoMinHalfWidth = Map::totalWidth * 0.5f + cameraMargin;

	float curTime = glfwGetTime();
	while (!glfwWindowShouldClose(window)) {
		float deltaTime = glfwGetTime() - curTime;
		curTime = glfwGetTime();
		// 전투 중일 때만 게임이 진행된다 (시작·결과 화면에서는 멈춤)
		bool playing = gameState == GameState::Playing;
		if (playing) {
			inputProcess(deltaTime, *tank);
			update(deltaTime, *tank, bullets, explosionLight, explosionTime, explosionDuration, *map);
		}
		aimTankAtMouse(*tank);
		glm::vec3 turretDirection = tank->getTurretDirection();
		tankSpotLight.position = tank->getTopLightPosition();
		tankSpotLight.direction = glm::normalize(turretDirection + glm::vec3(0.f, -0.22f, 0.f));

		flashTime = glm::max(0.f, flashTime - deltaTime);
		bool firing = playing && glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
		bool automatic = tank->getWeapon() == LowPolyTank::Weapon::Automatic;
		if (!firing) fireCooldown = 0.f;
		else if (wasFiring && automatic) fireCooldown -= deltaTime;

		// 단발은 클릭할 때 한 발, 기관총은 누르는 동안 일정한 간격으로 발사한다.
		while (firing && (automatic ? fireCooldown <= 0.f : !wasFiring)) {
			glm::vec3 muzzlePosition = tank->getMuzzlePosition();
			float elapsed = automatic ? -fireCooldown : 0.f;
			bool cannon = tank->getWeapon() == LowPolyTank::Weapon::Cannon;
			// 임시로 포탄은 0.1초 후 폭발한다.
			float lifetime = cannon ? 0.1f : bulletLifetime;
			glm::vec3 bulletPosition = muzzlePosition + turretDirection * bulletSpeed * glm::min(elapsed, lifetime);
			glm::vec3 hitPosition;
			if (map->hitBarrier(muzzlePosition, bulletPosition, hitPosition)) {
				if (cannon) {
					explosionLight.position = hitPosition;
					explosionTime = explosionDuration;
					explosions.spawn(hitPosition, 0.7f, 0.45f);
				}
			}
			else {
				bullets.emplace_back(bulletPosition, turretDirection, bulletSpeed, lifetime - elapsed, cannon);
			}
			muzzleFlash.position = muzzlePosition + turretDirection * 0.03f + glm::vec3(0.f, 0.02f, 0.f);
			flashTime = flashDuration;
			if (!automatic) break;
			fireCooldown += automaticFireInterval;
		}
		wasFiring = firing;
		muzzleFlash.intensity = 3.f * flashTime / flashDuration;
		// 피격 시 화면 흔들림
		curCamera->cameraTarget = baseCameraTarget + hitFeedback.cameraShakeOffset();
		curCamera->cameraPosition = curCamera->cameraTarget + cameraOffset;

		UpdateBuffer();
		drawScene();
		map->drawBarriers();
		for (auto& bullet : bullets) {
			bullet.draw(*bulletMesh);
		}
		boss->drawShells(*bossShellMesh);
		explosions.draw(); // 반투명이라 장면을 다 그린 뒤

		// UI는 3D 장면 위에 마지막으로 그린다
		HudInfo hud;
		hud.hp = tankHp;
		hud.maxHp = 100;
		hud.score = enemyManager.score;
		hud.wave = enemyManager.waveNumber();
		hud.totalWaves = enemyManager.totalWaves();
		hud.enemies = enemyManager.remainingInWave();
		hud.bossActive = boss->isAlive() || boss->getState() == Boss::State::Dying;
		hud.bossHp = boss->getHp();
		hud.bossMaxHp = boss->maxHp;
		hud.bossEnraged = boss->isEnraged();
		hud.waveBreak = !enemyManager.waveRunning && !enemyManager.allWavesCleared;
		hud.nextWave = enemyManager.currentWave + 2;
		hud.breakTimeLeft = enemyManager.breakTimer;
		hud.weapon = static_cast<int>(tank->getWeapon());
		{
			int fbW = 1, fbH = 1;
			glfwGetFramebufferSize(window, &fbW, &fbH);
			float aspect = fbH > 0 ? static_cast<float>(fbW) / fbH : 1.f;
			hud.viewProjection = curCamera->getProjection(aspect) * curCamera->getView();
		}
		gameUI.update(deltaTime, tankHp);
		gameUI.draw(gameState, hud);
		glfwSwapBuffers(window);
		glfwPollEvents();
	}

	lightManger.remove(tank->getTopLight());
	lightManger.remove(tankSpotLight);
	lightManger.remove(muzzleFlash);
	lightManger.remove(explosionLight);
	delete bulletMesh;
	delete bossShellMesh;
	delete boss;
	boss = nullptr;
	explosions.release();
	delete map;
	delete plane;
	models.clear();
	delete tank;
	meshes.clear();
	glfwDestroyWindow(window);
	glfwTerminate();
}
