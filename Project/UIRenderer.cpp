#include "UIRenderer.h"
#include <cctype>
#include "stb_image.h"

namespace {
	const char* UI_VERTEX_SHADER = R"(
#version 330 core
layout(location = 0) in vec2 aPos;
uniform mat4 uProjection;
uniform vec4 uRect; // x, y, w, h (pixels)
uniform vec4 uUVRect;
out vec2 vUV;
void main() {
	vec2 p = uRect.xy + aPos * uRect.zw;
	gl_Position = uProjection * vec4(p, 0.0, 1.0);
	vUV = uUVRect.xy + aPos * uUVRect.zw;
}
)";

	const char* UI_FRAGMENT_SHADER = R"(
#version 330 core
uniform vec4 uColor;
uniform sampler2D uFontAtlas;
uniform bool uTextured;
in vec2 vUV;
out vec4 FragColor;
void main() {
	FragColor = vec4(uColor.rgb, uColor.a * (uTextured ? texture(uFontAtlas, vUV).a : 1.0));
}
)";

	GLuint compileShader(GLenum type, const char* source) {
		GLuint shader = glCreateShader(type);
		glShaderSource(shader, 1, &source, nullptr);
		glCompileShader(shader);

		GLint ok = 0;
		glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
		if (!ok) {
			char log[512];
			glGetShaderInfoLog(shader, 512, nullptr, log);
			std::cerr << "[UI] shader compile error: " << log << "\n";
		}
		return shader;
	}

	// PNG의 6x8 칸 순서. ASCII 문자 순서로 배치했다.
	const std::string glyphOrder = "!+-./0123456789:ABCDEFGHIJKLMNOPQRSTUVWXYZ";

	constexpr int atlasColumns = 16;
	constexpr int glyphWidth = 5;
	constexpr int glyphHeight = 7;
	constexpr int cellWidth = 6;
	constexpr int cellHeight = 8;
}

UIRenderer::~UIRenderer() {
	if (fontAtlas) glDeleteTextures(1, &fontAtlas);
	if (vbo) glDeleteBuffers(1, &vbo);
	if (vao) glDeleteVertexArrays(1, &vao);
	if (program) glDeleteProgram(program);
}

bool UIRenderer::init() {
	GLuint vs = compileShader(GL_VERTEX_SHADER, UI_VERTEX_SHADER);
	GLuint fs = compileShader(GL_FRAGMENT_SHADER, UI_FRAGMENT_SHADER);

	program = glCreateProgram();
	glAttachShader(program, vs);
	glAttachShader(program, fs);
	glLinkProgram(program);
	glDeleteShader(vs);
	glDeleteShader(fs);

	GLint ok = 0;
	glGetProgramiv(program, GL_LINK_STATUS, &ok);
	if (!ok) {
		char log[512];
		glGetProgramInfoLog(program, 512, nullptr, log);
		std::cerr << "[UI] program link error: " << log << "\n";
		return false;
	}

	projectionLoc = glGetUniformLocation(program, "uProjection");
	rectLoc = glGetUniformLocation(program, "uRect");
	colorLoc = glGetUniformLocation(program, "uColor");
	uvRectLoc = glGetUniformLocation(program, "uUVRect");
	texturedLoc = glGetUniformLocation(program, "uTextured");

	// 0~1 단위 사각형 (삼각형 2개)
	const float quad[] = {
		0.f, 0.f,  1.f, 0.f,  1.f, 1.f,
		0.f, 0.f,  1.f, 1.f,  0.f, 1.f,
	};

	glGenVertexArrays(1, &vao);
	glGenBuffers(1, &vbo);
	glBindVertexArray(vao);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
	glBindVertexArray(0);

	// 16열, 6x8 칸으로 배치한 PNG를 불러온다.
	int atlasWidth = 0, atlasHeight = 0, channels = 0;
	stbi_set_flip_vertically_on_load(true);
	unsigned char* pixels = stbi_load("assets/textures/ui/font_atlas.png",
		&atlasWidth, &atlasHeight, &channels, STBI_rgb_alpha);
	const int expectedHeight = ((int)glyphOrder.size() + atlasColumns - 1) / atlasColumns * cellHeight;
	if (!pixels || atlasWidth != atlasColumns * cellWidth || atlasHeight != expectedHeight) {
		std::cerr << "[UI] font atlas missing or invalid: assets/textures/ui/font_atlas.png\n";
		stbi_image_free(pixels);
		return false;
	}
	glGenTextures(1, &fontAtlas);
	glBindTexture(GL_TEXTURE_2D, fontAtlas);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, atlasWidth, atlasHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
	stbi_image_free(pixels);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glBindTexture(GL_TEXTURE_2D, 0);
	glUseProgram(program);
	glUniform1i(glGetUniformLocation(program, "uFontAtlas"), 0);
	glUseProgram(0);

	ready = true;
	return true;
}

void UIRenderer::begin(int framebufferWidth, int framebufferHeight) {
	width = framebufferWidth;
	height = framebufferHeight;
	if (!ready) return;

	glViewport(0, 0, width, height);
	glDisable(GL_DEPTH_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	glUseProgram(program);
	glUniform1i(texturedLoc, GL_FALSE);
	glm::mat4 projection = glm::ortho(0.f, (float)width, (float)height, 0.f, -1.f, 1.f);
	glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));
	glBindVertexArray(vao);
}

void UIRenderer::end() {
	glBindVertexArray(0);
	glEnable(GL_DEPTH_TEST);
	glUseProgram(0);
}

void UIRenderer::rect(float x, float y, float w, float h, const glm::vec4& color) {
	if (!ready || w <= 0.f || h <= 0.f || color.a <= 0.f) return;
	glUniform4f(rectLoc, x, y, w, h);
	glUniform4fv(colorLoc, 1, glm::value_ptr(color));
	glUniform1i(texturedLoc, GL_FALSE);
	glDrawArrays(GL_TRIANGLES, 0, 6);
}

void UIRenderer::rectOutline(float x, float y, float w, float h, float t, const glm::vec4& color) {
	rect(x, y, w, t, color);
	rect(x, y + h - t, w, t, color);
	rect(x, y + t, t, h - 2.f * t, color);
	rect(x + w - t, y + t, t, h - 2.f * t, color);
}

void UIRenderer::drawGlyph(char c, float x, float y, float pixel) {
	const size_t index = glyphOrder.find((char)std::toupper((unsigned char)c));
	if (index == std::string::npos) return; // 공백·미지원 문자는 빈칸
	const float atlasWidth = (float)(atlasColumns * cellWidth);
	const float atlasHeight = (float)(((int)glyphOrder.size() + atlasColumns - 1) / atlasColumns * cellHeight);
	glUniform4f(rectLoc, x, y, glyphWidth * pixel, glyphHeight * pixel);
	glUniform4f(uvRectLoc,
		(index % atlasColumns * cellWidth) / atlasWidth,
		1.f - (index / atlasColumns * cellHeight) / atlasHeight,
		glyphWidth / atlasWidth, -glyphHeight / atlasHeight);
	glDrawArrays(GL_TRIANGLES, 0, 6);
}

void UIRenderer::text(const std::string& str, float x, float y, float pixel, const glm::vec4& color) {
	if (!ready || color.a <= 0.f) return;
	glUniform4fv(colorLoc, 1, glm::value_ptr(color));
	glUniform1i(texturedLoc, GL_TRUE);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, fontAtlas);

	float cursor = x;
	for (char c : str) {
		drawGlyph(c, cursor, y, pixel);
		cursor += 6.f * pixel; // 글자 5칸 + 간격 1칸
	}
	glBindTexture(GL_TEXTURE_2D, 0);
	glUniform1i(texturedLoc, GL_FALSE);
}

float UIRenderer::textWidth(const std::string& str, float pixel) const {
	if (str.empty()) return 0.f;
	return (6.f * str.size() - 1.f) * pixel;
}

void UIRenderer::textCentered(const std::string& str, float centerX, float y, float pixel, const glm::vec4& color) {
	text(str, centerX - textWidth(str, pixel) * 0.5f, y, pixel, color);
}

void UIRenderer::textRight(const std::string& str, float rightX, float y, float pixel, const glm::vec4& color) {
	text(str, rightX - textWidth(str, pixel), y, pixel, color);
}
