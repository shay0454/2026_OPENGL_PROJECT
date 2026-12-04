#include "UIRenderer.h"
#include <cctype>
#include <iterator>
#include <map>
#include <vector>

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

	// 5x7 픽셀 폰트. 한 줄에 5글자('1' = 칠함), 위에서 아래로 7줄
	const std::map<char, const char*>& glyphs() {
		static const std::map<char, const char*> table = {
			{ 'A', "01110" "10001" "10001" "11111" "10001" "10001" "10001" },
			{ 'B', "11110" "10001" "10001" "11110" "10001" "10001" "11110" },
			{ 'C', "01110" "10001" "10000" "10000" "10000" "10001" "01110" },
			{ 'D', "11110" "10001" "10001" "10001" "10001" "10001" "11110" },
			{ 'E', "11111" "10000" "10000" "11110" "10000" "10000" "11111" },
			{ 'F', "11111" "10000" "10000" "11110" "10000" "10000" "10000" },
			{ 'G', "01110" "10001" "10000" "10111" "10001" "10001" "01111" },
			{ 'H', "10001" "10001" "10001" "11111" "10001" "10001" "10001" },
			{ 'I', "01110" "00100" "00100" "00100" "00100" "00100" "01110" },
			{ 'J', "00111" "00010" "00010" "00010" "00010" "10010" "01100" },
			{ 'K', "10001" "10010" "10100" "11000" "10100" "10010" "10001" },
			{ 'L', "10000" "10000" "10000" "10000" "10000" "10000" "11111" },
			{ 'M', "10001" "11011" "10101" "10101" "10001" "10001" "10001" },
			{ 'N', "10001" "10001" "11001" "10101" "10011" "10001" "10001" },
			{ 'O', "01110" "10001" "10001" "10001" "10001" "10001" "01110" },
			{ 'P', "11110" "10001" "10001" "11110" "10000" "10000" "10000" },
			{ 'Q', "01110" "10001" "10001" "10001" "10101" "10010" "01101" },
			{ 'R', "11110" "10001" "10001" "11110" "10100" "10010" "10001" },
			{ 'S', "01111" "10000" "10000" "01110" "00001" "00001" "11110" },
			{ 'T', "11111" "00100" "00100" "00100" "00100" "00100" "00100" },
			{ 'U', "10001" "10001" "10001" "10001" "10001" "10001" "01110" },
			{ 'V', "10001" "10001" "10001" "10001" "10001" "01010" "00100" },
			{ 'W', "10001" "10001" "10001" "10101" "10101" "10101" "01010" },
			{ 'X', "10001" "10001" "01010" "00100" "01010" "10001" "10001" },
			{ 'Y', "10001" "10001" "01010" "00100" "00100" "00100" "00100" },
			{ 'Z', "11111" "00001" "00010" "00100" "01000" "10000" "11111" },
			{ '0', "01110" "10001" "10011" "10101" "11001" "10001" "01110" },
			{ '1', "00100" "01100" "00100" "00100" "00100" "00100" "01110" },
			{ '2', "01110" "10001" "00001" "00010" "00100" "01000" "11111" },
			{ '3', "11111" "00010" "00100" "00010" "00001" "10001" "01110" },
			{ '4', "00010" "00110" "01010" "10010" "11111" "00010" "00010" },
			{ '5', "11111" "10000" "11110" "00001" "00001" "10001" "01110" },
			{ '6', "00110" "01000" "10000" "11110" "10001" "10001" "01110" },
			{ '7', "11111" "00001" "00010" "00100" "01000" "01000" "01000" },
			{ '8', "01110" "10001" "10001" "01110" "10001" "10001" "01110" },
			{ '9', "01110" "10001" "10001" "01111" "00001" "00010" "01100" },
			{ '/', "00001" "00010" "00010" "00100" "01000" "01000" "10000" },
			{ ':', "00000" "01100" "01100" "00000" "01100" "01100" "00000" },
			{ '!', "00100" "00100" "00100" "00100" "00100" "00000" "00100" },
			{ '-', "00000" "00000" "00000" "11111" "00000" "00000" "00000" },
			{ '.', "00000" "00000" "00000" "00000" "00000" "01100" "01100" },
			{ '+', "00000" "00100" "00100" "11111" "00100" "00100" "00000" },
		};
		return table;
	}

	constexpr int atlasColumns = 16;
	constexpr int glyphWidth = 5;
	constexpr int glyphHeight = 7;
	constexpr int cellWidth = 6;
	constexpr int cellHeight = 8;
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

	// 기존 5x7 글꼴을 초기화 시 한 번만 RGBA 아틀라스에 굽는다.
	const int atlasWidth = atlasColumns * cellWidth;
	const int atlasHeight = ((int)glyphs().size() + atlasColumns - 1) / atlasColumns * cellHeight;
	std::vector<unsigned char> pixels(atlasWidth * atlasHeight * 4, 0);
	int index = 0;
	for (const auto& glyph : glyphs()) {
		const int baseX = (index % atlasColumns) * cellWidth;
		const int baseY = (index / atlasColumns) * cellHeight;
		for (int row = 0; row < glyphHeight; ++row) {
			for (int col = 0; col < glyphWidth; ++col) {
				const int offset = ((baseY + row) * atlasWidth + baseX + col) * 4;
				pixels[offset] = pixels[offset + 1] = pixels[offset + 2] = 255;
				pixels[offset + 3] = glyph.second[row * glyphWidth + col] == '1' ? 255 : 0;
			}
		}
		++index;
	}
	glGenTextures(1, &fontAtlas);
	glBindTexture(GL_TEXTURE_2D, fontAtlas);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, atlasWidth, atlasHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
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
	const auto& table = glyphs();
	auto it = table.find((char)std::toupper((unsigned char)c));
	if (it == table.end()) return; // 공백·미지원 문자는 빈칸
	const int index = (int)std::distance(table.begin(), it);
	const float atlasWidth = (float)(atlasColumns * cellWidth);
	const float atlasHeight = (float)(((int)table.size() + atlasColumns - 1) / atlasColumns * cellHeight);
	glUniform4f(rectLoc, x, y, glyphWidth * pixel, glyphHeight * pixel);
	glUniform4f(uvRectLoc,
		(index % atlasColumns * cellWidth) / atlasWidth,
		(index / atlasColumns * cellHeight) / atlasHeight,
		glyphWidth / atlasWidth, glyphHeight / atlasHeight);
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
