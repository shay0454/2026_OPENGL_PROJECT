#pragma once
#include "../Graphics/OpenGLInit.h"
#include <string>

// 화면 위에 2D 사각형·글자를 그리는 렌더러
// - 직교 투영(픽셀 좌표, 왼쪽 위가 (0,0))
// - 공용 셰이더의 UI 모드로 조명 영향을 받지 않는다
// - 5x7 글자가 담긴 PNG 텍스처 아틀라스에서 필요한 글자를 그린다
class UIRenderer {
public:
	UIRenderer() = default;
	~UIRenderer();
	UIRenderer(const UIRenderer&) = delete;
	UIRenderer& operator=(const UIRenderer&) = delete;
	int width = 0;   // 현재 프레임버퍼 크기
	int height = 0;

	bool init();
	void begin(int framebufferWidth, int framebufferHeight);
	void end();

	void rect(float x, float y, float w, float h, const glm::vec4& color);
	void rectOutline(float x, float y, float w, float h, float thickness, const glm::vec4& color);

	// pixel: 폰트 한 칸의 크기(픽셀). 글자 하나 = 5칸 너비, 7칸 높이
	void text(const std::string& str, float x, float y, float pixel, const glm::vec4& color);
	void textCentered(const std::string& str, float centerX, float y, float pixel, const glm::vec4& color);
	void textRight(const std::string& str, float rightX, float y, float pixel, const glm::vec4& color);
	float textWidth(const std::string& str, float pixel) const;
	static float textHeight(float pixel) { return 7.f * pixel; }

private:
	GLuint program = 0;
	GLuint vao = 0;
	GLuint vbo = 0;
	GLuint fontAtlas = 0;
	GLint uiModeLoc = -1;
	GLint projectionLoc = -1;
	GLint rectLoc = -1;
	GLint colorLoc = -1;
	GLint uvRectLoc = -1;
	GLint texturedLoc = -1;
	bool ready = false;

	void drawGlyph(char c, float x, float y, float pixel);
};
