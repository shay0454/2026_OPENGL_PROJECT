#include "GameSetup.h"
#include "../global.h"
#include "../Graphics/OpenGLShaderInit.h"
#include "LowPolyTank.h"
#include "../Collision/CollisionSystem.h"
#include "EnemyManager.h"
#include "BloodPool.h"
#include "Explosion.h"
#include "../UI/GameUI.h"
#include "Boss.h"
#include "Map.h"
#include "Bullet.h"

void initGame(LowPolyTank& tank, CollisionSystem& collision) {
	bloodPools->init(80);
	enemyManager->init(30, Map::totalWidth, Map::totalDepth);
	collisionSystem = &collision;
	collision.setBoss(boss);
	activeTank = &tank;
	activeBullets = &bullets;
	resetGame();

	InitBuffer();
	gameUI->init();
	gameState = GameState::Title;
	glfwSetWindowUserPointer(window, curCamera);
	glfwSetKeyCallback(window, callback);
}

void cleanupGame(LowPolyTank* tank) {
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
}

void cleanupCameras() {
	for (CameraManager* camera : cameras) delete camera;
	cameras.clear();
	curCamera = nullptr;
}

OpenGLCleanup::~OpenGLCleanup() {
	if (shaderProgramID) glDeleteProgram(shaderProgramID);
	if (texture.id != 0 && texture.id != static_cast<GLuint>(-1)) glDeleteTextures(1, &texture.id);
	cleanupCameras();
	glfwDestroyWindow(window);
	glfwTerminate();
}
