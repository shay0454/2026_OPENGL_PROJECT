#include<iostream>
#include"Graphics/OpenGLInit.h"
#include"Graphics/OpenGLShaderInit.h"
#include"Graphics/Texture.h"
#include"Graphics/Mesh.h"
#include"global.h"
#include"Utils/Random.h"
#include"Graphics/TextureLoader.h"
#include"Graphics/Light.h"
#include"Game/LowPolyTank.h"
#include"Game/Bullet.h"
#include"Game/Map.h"
#include"Game/EnemyManager.h"
#include"Game/BloodPool.h"
#include"Collision/CollisionSystem.h"
#include"Game/Explosion.h"
#include"UI/GameUI.h"
#include"Game/PlayerHitFeedback.h"
#include"Game/Boss.h"
#include"Game/CreateCodes.h"
#include"Game/WeaponManager.h"
#include"Game/BulletManager.h"
#include"Game/GameSetup.h"

int tankHp = 100;
std::string lastTitle;
bool showCollisionDebug = false;

// 시작 화면 → 전투 → 결과(승리/패배)
PlayerHitFeedback hitFeedback;
bool bossSpawned = false;
float victoryDelay = 0.f; // 보스 처치 후 결과 화면까지 잠깐 기다림

WeaponManager* weaponManager = nullptr;
float explosionTime = 0.f;
const float explosionDuration = 0.35f;

void resetGame() {
	enemyManager->reset();
	weaponManager->reset();
	bloodPools->reset();
	tankHp = 100;
	if (activeTank) {
		activeTank->reset();
		activeTank->setWeapon(LowPolyTank::Weapon::SingleShot);
	}
	if (activeBullets) activeBullets->clear();
	if (explosionManager) explosionManager->reset();
	gameUI->reset(tankHp);
	if (activeTank) hitFeedback.reset(*activeTank);
	if (boss) boss->reset();
	bossSpawned = false;
	victoryDelay = 0.f;
}

// 플레이어 피해 처리 (적·보스 공통). 맞은 직후 잠깐은 무적
void applyPlayerDamage(int damage, const glm::vec3& hitDirection, const glm::vec3& tankPos) {
	if (damage <= 0 || hitFeedback.isInvulnerable()) return;
	tankHp = glm::max(0, tankHp - damage);
	hitFeedback.trigger(hitDirection);
	gameUI->onPlayerDamaged(damage, tankPos);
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
		// 결과 화면: R로 재시작
		else if (key == GLFW_KEY_R &&
			(gameState == GameState::Victory || gameState == GameState::Defeat)) {
			resetGame();
			gameState = GameState::Playing;
		}
		// [디버그] 전투 중 B: 웨이브를 건너뛰고 바로 보스전 (발표 시연용)
		else if (key == GLFW_KEY_B && gameState == GameState::Playing && !bossSpawned) {
			enemyManager->debugSkipToBoss();
			weaponManager->prepareBossDebug();
		}
		else if (key == GLFW_KEY_F3) {
			showCollisionDebug = !showCollisionDebug;
		}
	}
}

void inputProcess(float deltaTime) {
	LowPolyTank& tank = *activeTank;
	tank.moveDirection = {
		static_cast<float>(glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) - static_cast<float>(glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS),
		0.f,
		static_cast<float>(glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) - static_cast<float>(glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
	};
	// 무기 전환
	if (glfwGetKey(window, GLFW_KEY_1) == GLFW_PRESS) weaponManager->selectWeapon(LowPolyTank::Weapon::SingleShot);
	if (glfwGetKey(window, GLFW_KEY_2) == GLFW_PRESS) weaponManager->selectWeapon(LowPolyTank::Weapon::Automatic);
	if (glfwGetKey(window, GLFW_KEY_3) == GLFW_PRESS) weaponManager->selectWeapon(LowPolyTank::Weapon::Cannon);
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

void update(float deltaTime) {
    LowPolyTank& tank = *activeTank;
    glm::vec3 previousTankPosition(tank.transform[3]);
    tank.update(deltaTime);
    hitFeedback.update(deltaTime, tank); // 넉백 이동도 아래 충돌 보정을 거친다
    bulletManager->update(deltaTime);
    enemyManager->update(deltaTime, glm::vec3(tank.transform[3]), tank.getCollider().radius);

    // 이동 후 충돌 검사와 위치 보정을 한 번에 수행한다.
    int damage = collisionSystem->update(previousTankPosition);
    explosionManager->update(deltaTime);
    explosionTime = glm::max(0.f, explosionTime - deltaTime);
    bulletManager->processImpacts(*collisionSystem, *explosionManager, explosionLight, explosionTime, explosionDuration);
    explosionLight.intensity = 10.f * explosionTime / explosionDuration;
    for (const glm::vec3& pos : enemyManager->takeKilledPositions()) bloodPools->spawn(pos);
    bloodPools->update(deltaTime);
    int waveBonus = 0;
    if (int clearedWave = enemyManager->takeClearedWave(&waveBonus)) {
        weaponManager->refillForWave(clearedWave);
        gameUI->onWaveCleared(clearedWave, waveBonus);
    }
    glm::vec3 tankPos(tank.transform[3]);
    float tankRadius = tank.getCollider().radius;

    // 5웨이브 클리어 → 보스가 상단 출입구로 진입
    if (enemyManager->allWavesCleared && !bossSpawned) {
        float gateZ = Map::totalDepth * 0.5f + 1.5f;
        boss->spawn(glm::vec3(0.f, 0.f, -gateZ), glm::vec3(0.f, 0.f, -(Map::totalDepth * 0.5f - 3.5f)));
        bossSpawned = true;
        gameUI->onBossAppear();
    }
    boss->update(deltaTime, tankPos, tankRadius, *map);
    for (const Boss::ExplosionEvent& e : boss->takeExplosions()) {
        explosionManager->spawn(e.position, 0.3f + 0.2f * e.size, e.size * 1.3f);
        if (e.size >= 0.45f) {
            explosionLight.position = e.position + glm::vec3(0.f, 0.3f, 0.f);
            explosionTime = explosionDuration;
        }
    }

    // 적은 내려찍는 순간, 보스는 포탄이 맞은 순간에 피해
    applyPlayerDamage(damage, collisionSystem->getLastHitDirection(), tankPos);
    glm::vec3 shellDirection(0.f);
    applyPlayerDamage(boss->takePlayerHits(&shellDirection), shellDirection, tankPos);

    // 승리: 보스 처치 (연쇄 폭발이 끝난 뒤 잠깐 기다렸다가 결과 화면)
    if (boss->isDefeated() && gameState == GameState::Playing) {
        victoryDelay += deltaTime;
        if (victoryDelay >= 1.2f) gameState = GameState::Victory;
    }
    std::string title = enemyManager->statusText() + " | HP " + std::to_string(tankHp);
    if (title != lastTitle) {
        glfwSetWindowTitle(window, title.c_str());
        lastTitle = title;
    }

	// 조준과 발사 조명은 이동·충돌 처리가 끝난 탱크 위치를 사용한다.
	aimTankAtMouse(tank);
	glm::vec3 turretDirection = tank.getTurretDirection();
	tankSpotLight.position = tank.getTopLightPosition();
	tankSpotLight.direction = glm::normalize(turretDirection + glm::vec3(0.f, -0.22f, 0.f));

	weaponManager->update(deltaTime, glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS);
}
void drawGame(float deltaTime) {
	drawScene();
	boss->drawShells(*bossShellMesh);
	HudInfo hud = createHudInfo(tankHp, *enemyManager, *activeTank, *boss, *weaponManager);
	gameUI->update(deltaTime, tankHp);
	gameUI->draw(gameState, hud);
}

int main() {
	if (OPENGLinit() != 0) {
		cleanupCameras();
		glfwTerminate();
		return 1;
	}
	OpenGLCleanup openGLCleanup;
	EnemyManager localEnemyManager;
	BloodPoolManager localBloodPools;
	GameUI localGameUI;
	enemyManager = &localEnemyManager;
	bloodPools = &localBloodPools;
	gameUI = &localGameUI;

	texture = textureLoader.loadImg("assets/textures/palettes/gradient.png");
	make_vertexShaders();
	make_fragmentShaders();
	shaderProgramID = make_shaderProgram();

	map = new Map(pg);
	if (!map->isReady()) {
		delete map;
		return 1;
	}
	explosionManager = new ExplosionManager(pg);
	if (!explosionManager->isReady()) {
		delete explosionManager;
		delete map;
		return 1;
	}
	LowPolyTank* tank = createTank();
	boss = createBoss(); // 보스는 등장 전까지 그려지지 않음
	bulletMesh = createPlayerBulletMesh();
	bossShellMesh = createBossShellMesh();
	if (!bulletMesh || !bossShellMesh) {
		cleanupGame(tank);
		return 1;
	}
	initGameLights(tankSpotLight, muzzleFlash, explosionLight);
	BulletManager localBulletManager(bullets, *bulletMesh);
	bulletManager = &localBulletManager;
	WeaponManager localWeaponManager(*tank, bullets, muzzleFlash);
	weaponManager = &localWeaponManager;


	CollisionSystem collision(*map, *tank, *enemyManager, bullets, *bulletMesh);
	initGame(*tank, collision);

	glm::vec3 cameraOffset(0.f, 8.f, 6.f);
	const glm::vec3 baseCameraTarget = initGameCamera(cameraOffset); // 화면 흔들림 기준

	float curTime = glfwGetTime();
	while (!glfwWindowShouldClose(window)) {
		float deltaTime = glfwGetTime() - curTime;
		curTime = glfwGetTime();
		// 전투 중일 때만 게임이 진행된다 (시작·결과 화면에서는 멈춤)
		if (gameState == GameState::Playing) {
			inputProcess(deltaTime);
			update(deltaTime);
		}
		// 피격 시 화면 흔들림
		curCamera->cameraTarget = baseCameraTarget + hitFeedback.cameraShakeOffset();
		curCamera->cameraPosition = curCamera->cameraTarget + cameraOffset;

		UpdateBuffer();
		drawGame(deltaTime);

		glfwSwapBuffers(window);
		glfwPollEvents();
	}

	cleanupGame(tank);
	return 0;
}
