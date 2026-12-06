#pragma once
#include"OpenGLInit.h"
#include<vector>
#include"Model.h"
#include"Camera.h"
#include "LightManager.h"
#include"ParsingObj.h"
#include"TextureLoader.h"
#include "BulletManager.h"
#include "EnemyManager.h"
#include "BloodPool.h"
#include "LowPolyTank.h"
#include "Bullet.h"
#include "CollisionSystem.h"
#include "Explosion.h"
#include "GameUI.h"
#include "Boss.h"
#include "Map.h"

// 기본 셋팅
extern GLuint shaderProgramID ;
extern GLuint vertexShader ;
extern GLuint fragmentShader ;
extern GLuint VAO , VBO , EBO ;
extern GLuint modelTextureID ;

// 배경 값
extern glm::vec3 backgroundColor;

extern bool curlingMode;

// shader 접근 변수
extern GLint modelLocation ;
extern GLint textureLocation ;
extern GLint uvLocation ;
extern GLint useTextureLocation ;

extern GLint lightPosLocation;
extern GLint lightColorLocation;
extern GLint objColorLocation;
extern GLint viewPosLocation;

extern GLboolean isPerspective;

// 카메라 변수
extern std::vector<CameraManager*> cameras;
extern CameraManager* curCamera;
extern glm::mat4 view;

// 빛 변수
extern LightManager lightManger;

// 축 변수
extern GLuint axisVAO;
extern GLuint axisVBO;

// 매쉬와 모델
extern std::vector<Mesh*> meshes;
extern std::vector<Model*> models;

// 텍스처 로더
extern ParsingObj pg;
extern TextureLoader textureLoader;

extern Texture texture;

extern BulletManager* bulletManager;

extern EnemyManager* enemyManager;
extern BloodPoolManager* bloodPools;
extern LowPolyTank* activeTank;
extern std::vector<Bullet>* activeBullets;
extern GameState gameState;
extern GameUI* gameUI;
extern Boss* boss;
extern Mesh* bossShellMesh;
extern Map* map;
extern Mesh* bulletMesh;
extern std::vector<Bullet> bullets;
extern CollisionSystem* collisionSystem;
extern ExplosionManager* explosionManager;
extern Light tankSpotLight;
extern Light muzzleFlash;
extern Light explosionLight;
