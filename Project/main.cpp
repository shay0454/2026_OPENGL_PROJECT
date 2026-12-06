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
#include"CollisionSystem.h"
#include"Explosion.h"
#include"GameUI.h"
#include"PlayerHitFeedback.h"
#include"Boss.h"

EnemyManager* enemyManager = nullptr;
BloodPoolManager* bloodPools = nullptr;
LowPolyTank* activeTank = nullptr;
std::vector<Bullet>* activeBullets = nullptr;
int tankHp = 100;
std::string lastTitle;
bool showCollisionDebug = false;

// 시작 화면 → 전투 → 결과(승리/패배)
GameState gameState = GameState::Title;
GameUI* gameUI = nullptr;
PlayerHitFeedback hitFeedback;
Boss* boss = nullptr;
Mesh* bossShellMesh = nullptr;
bool bossSpawned = false;
float victoryDelay = 0.f; // 보스 처치 후 결과 화면까지 잠깐 기다림

struct FireState {
	float singleCooldown = 0.f;
	float automaticCooldown = 0.f;
	float cannonCooldown = 0.f;
	float flashTime = 0.f;
	bool wasFiring = false;
	const int maxAutomaticAmmo = 200;
	const int maxCannonAmmo = 10;
	const int automaticAmmoRefill = 50;
	const int cannonAmmoRefill = 5;
	int automaticAmmo = 0;
	int cannonAmmo = 0;
	const float bulletSpeed = 28.f;
	const float bulletLifetime = 2.f;
	const float automaticInterval = 60.f / 800.f;
	const float singleInterval = 0.3f;
	const float cannonInterval = 1.f;
	const float flashDuration = 0.08f;
};

Map* map = nullptr;
Mesh* bulletMesh = nullptr;
std::vector<Bullet> bullets;
CollisionSystem* collisionSystem = nullptr;
ExplosionManager* explosionManager = nullptr;
FireState fire;
Light tankSpotLight({ 0.f, 0.f, 0.f }, { 1.f, 0.9f, 0.76f }, 2.f);
Light muzzleFlash({ 0.f, 0.f, 0.f }, { 1.f, 0.65f, 0.2f }, 0.f);
Light explosionLight({ 0.f, 0.f, 0.f }, { 1.f, 0.45f, 0.1f }, 0.f);
float explosionTime = 0.f;
const float explosionDuration = 0.35f;
const float explosionRadius = 1.5f;

void resetGame() {
	enemyManager->reset();
	fire.automaticAmmo = 0;
	fire.cannonAmmo = 0;
	fire.singleCooldown = 0.f;
	fire.automaticCooldown = 0.f;
	fire.cannonCooldown = 0.f;
	fire.flashTime = 0.f;
	fire.wasFiring = false;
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
			fire.automaticAmmo = glm::max(fire.automaticAmmo, fire.automaticAmmoRefill);
			fire.cannonAmmo = glm::max(fire.cannonAmmo, fire.cannonAmmoRefill);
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
	if (glfwGetKey(window, GLFW_KEY_1) == GLFW_PRESS) tank.setWeapon(LowPolyTank::Weapon::SingleShot);
	if (fire.automaticAmmo > 0 && glfwGetKey(window, GLFW_KEY_2) == GLFW_PRESS) tank.setWeapon(LowPolyTank::Weapon::Automatic);
	if (fire.cannonAmmo > 0 && glfwGetKey(window, GLFW_KEY_3) == GLFW_PRESS) tank.setWeapon(LowPolyTank::Weapon::Cannon);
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
    for (Bullet& bullet : bullets) bullet.update(deltaTime);
    enemyManager->update(deltaTime, glm::vec3(tank.transform[3]), tank.getCollider().radius);

    // 이동 후 충돌 검사와 위치 보정을 한 번에 수행한다.
    int damage = collisionSystem->update(previousTankPosition);
    explosionManager->update(deltaTime);
    explosionTime = glm::max(0.f, explosionTime - deltaTime);
    for (size_t i = 0; i < bullets.size();) {
        if (bullets[i].collided || bullets[i].isExpired()) {
            if (bullets[i].explosive && bullets[i].collided) {
                collisionSystem->damageExplosion(bullets[i].position, explosionRadius, 35);
                explosionManager->spawn(bullets[i].position, explosionDuration, explosionRadius);
                // 배리어에 맞았을 때만 조명을 벽 표면 바깥으로 조금 옮긴다.
                explosionLight.position = bullets[i].position + bullets[i].barrierNormal * 0.15f;
                explosionLight.position.x = glm::clamp(explosionLight.position.x, -Map::totalWidth * 0.5f, Map::totalWidth * 0.5f);
                explosionLight.position.z = glm::clamp(explosionLight.position.z, -Map::totalDepth * 0.5f, Map::totalDepth * 0.5f);
                explosionTime = explosionDuration;
            }
            bullets.erase(bullets.begin() + i);
        }
        else ++i;
    }
    explosionLight.intensity = 10.f * explosionTime / explosionDuration;
    for (const glm::vec3& pos : enemyManager->takeKilledPositions()) bloodPools->spawn(pos);
    bloodPools->update(deltaTime);
    int waveBonus = 0;
    if (int clearedWave = enemyManager->takeClearedWave(&waveBonus)) {
        fire.automaticAmmo = glm::min(fire.maxAutomaticAmmo, fire.automaticAmmo + fire.automaticAmmoRefill);
        if (clearedWave >= 3)
            fire.cannonAmmo = glm::min(fire.maxCannonAmmo, fire.cannonAmmo + fire.cannonAmmoRefill);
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

	fire.flashTime = glm::max(0.f, fire.flashTime - deltaTime);
	bool firing = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
	bool automatic = tank.getWeapon() == LowPolyTank::Weapon::Automatic;
	bool cannon = tank.getWeapon() == LowPolyTank::Weapon::Cannon;
	fire.singleCooldown = glm::max(0.f, fire.singleCooldown - deltaTime);
	fire.cannonCooldown = glm::max(0.f, fire.cannonCooldown - deltaTime);
	fire.automaticCooldown -= deltaTime;
	if (!firing || !automatic || !fire.wasFiring)
		fire.automaticCooldown = glm::max(0.f, fire.automaticCooldown);

	// 단발은 클릭 시 한 발, 기관총은 누르는 동안 일정 간격으로 발사한다.
	while (firing && (automatic ? fire.automaticCooldown <= 0.f :
		!fire.wasFiring && (cannon ? fire.cannonCooldown <= 0.f : fire.singleCooldown <= 0.f))) {
		if ((automatic && fire.automaticAmmo <= 0) || (cannon && fire.cannonAmmo <= 0)) {
			fire.automaticCooldown = glm::max(0.f, fire.automaticCooldown);
			break;
		}
		glm::vec3 muzzlePosition = tank.getMuzzlePosition();
		float elapsed = automatic ? -fire.automaticCooldown : 0.f;
		float lifetime = fire.bulletLifetime;
		glm::vec3 bulletPosition = muzzlePosition + turretDirection * fire.bulletSpeed * glm::min(elapsed, lifetime);
		bullets.emplace_back(bulletPosition, turretDirection, fire.bulletSpeed, lifetime - elapsed, cannon);
		bullets.back().damage = automatic ? 10 : 20;
		if (automatic) fire.automaticAmmo--;
		if (cannon) fire.cannonAmmo--;
		bullets.back().previousPosition = muzzlePosition;
		bullets.back().sweepPending = true;
		muzzleFlash.position = muzzlePosition + turretDirection * 0.03f + glm::vec3(0.f, 0.02f, 0.f);
		fire.flashTime = fire.flashDuration;
		if (!automatic) {
			if (cannon) fire.cannonCooldown = fire.cannonInterval;
			else fire.singleCooldown = fire.singleInterval;
			break;
		}
		fire.automaticCooldown += fire.automaticInterval;
	}
	fire.wasFiring = firing;
	muzzleFlash.intensity = 3.f * fire.flashTime / fire.flashDuration;
}
void cleanupCameras() {
	for (CameraManager* camera : cameras) delete camera;
	cameras.clear();
	curCamera = nullptr;
}

class OpenGLCleanup {
public:
	~OpenGLCleanup() {
		if (shaderProgramID) glDeleteProgram(shaderProgramID);
		if (texture.id != 0 && texture.id != static_cast<GLuint>(-1)) glDeleteTextures(1, &texture.id);
		cleanupCameras();
		glfwDestroyWindow(window);
		glfwTerminate();
	}
};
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
	LowPolyTank* tank = new LowPolyTank(pg);
	boss = new Boss(pg); // 보스는 등장 전까지 그려지지 않음
	tank->syncTopLightPosition();
	models.push_back(tank);
	tankSpotLight.type = LightType::Spot;
	tankSpotLight.innerAngle = 15.f;
	tankSpotLight.outerAngle = 22.f;
	lightManger.add(tankSpotLight);

	bulletMesh = pg.loadMeshlFromObj("assets/models/primitives/box.obj");
	bulletMesh->color = { 1.f, 0.8f, 0.2f };
	bulletMesh->collider = Collider::circle(0.06f);
	bossShellMesh = pg.loadMeshlFromObj("assets/models/primitives/box.obj");
	bossShellMesh->color = { 1.f, 0.3f, 0.1f };
	lightManger.add(muzzleFlash);
	lightManger.add(explosionLight);


	// 바닥 뒤에 등록하여 반투명 피웅덩이를 바닥 위에 그림
	bloodPools->init(80); // 중첩되며 커지므로 넉넉하게 (5웨이브 적 72마리)
	enemyManager->init(30, Map::totalWidth, Map::totalDepth);
	CollisionSystem collision(*map, *tank, *enemyManager, bullets, *bulletMesh);
	collisionSystem = &collision;
	collision.setBoss(boss);
	activeTank = tank;
	activeBullets = &bullets;
	resetGame();

	InitBuffer();
	gameUI->init();
	gameState = GameState::Title;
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
		if (gameState == GameState::Playing) {
			inputProcess(deltaTime);
			update(deltaTime);
		}
		// 피격 시 화면 흔들림
		curCamera->cameraTarget = baseCameraTarget + hitFeedback.cameraShakeOffset();
		curCamera->cameraPosition = curCamera->cameraTarget + cameraOffset;

		UpdateBuffer();
		drawScene();
		boss->drawShells(*bossShellMesh);

		// UI는 3D 장면 위에 마지막으로 그린다
		HudInfo hud;
		hud.hp = tankHp;
		hud.maxHp = 100;
		hud.score = enemyManager->score;
		hud.wave = enemyManager->waveNumber();
		hud.totalWaves = enemyManager->totalWaves();
		hud.enemies = enemyManager->remainingInWave();
		hud.waveBreak = !enemyManager->waveRunning && !enemyManager->allWavesCleared;
		hud.nextWave = enemyManager->currentWave + 2;
		hud.breakTimeLeft = enemyManager->breakTimer;
		hud.weapon = static_cast<int>(tank->getWeapon());
		hud.automaticAmmo = fire.automaticAmmo;
		hud.cannonAmmo = fire.cannonAmmo;
		hud.bossActive = boss->isAlive() || boss->getState() == Boss::State::Dying;
		hud.bossHp = boss->getHp();
		hud.bossMaxHp = boss->maxHp;
		hud.bossEnraged = boss->isEnraged();
		{
			int fbW = 1, fbH = 1;
			glfwGetFramebufferSize(window, &fbW, &fbH);
			float aspect = fbH > 0 ? static_cast<float>(fbW) / fbH : 1.f;
			hud.viewProjection = curCamera->getProjection(aspect) * curCamera->getView();
		}
		gameUI->update(deltaTime, tankHp);
		gameUI->draw(gameState, hud);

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
	delete explosionManager;
	delete map;
	models.clear();
	delete tank;
	meshes.clear();
	return 0;
}
