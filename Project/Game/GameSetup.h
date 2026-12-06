#pragma once
#include "../Graphics/OpenGLInit.h"

class LowPolyTank;
class CollisionSystem;
void initGame(LowPolyTank& tank, CollisionSystem& collision);
void cleanupGame(LowPolyTank* tank);
void cleanupCameras();
void resetGame();
void callback(GLFWwindow* window, int key, int scancode, int action, int mods);

class OpenGLCleanup {
public:
	~OpenGLCleanup();
};
