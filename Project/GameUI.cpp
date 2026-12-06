#include "GameUI.h"
#include <cmath>
#include <string>
#include <algorithm>

namespace {
	const glm::vec4 WHITE(1.f, 1.f, 1.f, 1.f);
	const glm::vec4 GRAY(0.65f, 0.65f, 0.7f, 1.f);
	const glm::vec4 GOLD(1.f, 0.82f, 0.25f, 1.f);
	const glm::vec4 RED(0.95f, 0.22f, 0.2f, 1.f);
	const glm::vec4 PANEL(0.05f, 0.05f, 0.08f, 0.7f);

	// HP 비율에 따라 초록 → 노랑 → 빨강
	glm::vec4 hpColor(float ratio) {
		glm::vec3 green(0.3f, 0.85f, 0.35f);
		glm::vec3 yellow(0.95f, 0.8f, 0.2f);
		glm::vec3 red(0.9f, 0.2f, 0.2f);
		glm::vec3 c = ratio > 0.5f
			? glm::mix(yellow, green, (ratio - 0.5f) * 2.f)
			: glm::mix(red, yellow, ratio * 2.f);
		return glm::vec4(c, 1.f);
	}

	glm::vec4 withAlpha(glm::vec4 c, float a) { c.a *= a; return c; }
}

bool GameUI::init() {
	return ui.init();
}

void GameUI::reset(int hp) {
	displayedHp = (float)hp;
	damageFlash = 0.f;
	popups.clear();
	displayedBossHp = -1.f;
	clearBannerTime = 0.f;
	bossWarningTime = 0.f;
}

void GameUI::onWaveCleared(int wave, int bonus) {
	clearedWave = wave;
	clearedBonus = bonus;
	clearBannerTime = CLEAR_BANNER_DURATION;
}

void GameUI::onBossAppear() {
	bossWarningTime = BOSS_WARNING_DURATION;
}

void GameUI::onPlayerDamaged(int damage, const glm::vec3& worldPos) {
	damageFlash = 1.f;
	popups.push_back({ worldPos, damage, 0.f });
}

void GameUI::update(float deltaTime, int hp) {
	time += deltaTime;
	lastDeltaTime = deltaTime;
	damageFlash = glm::max(0.f, damageFlash - deltaTime * 2.5f);
	clearBannerTime = glm::max(0.f, clearBannerTime - deltaTime);
	bossWarningTime = glm::max(0.f, bossWarningTime - deltaTime);

	for (DamagePopup& p : popups) p.age += deltaTime;
	popups.erase(
		std::remove_if(popups.begin(), popups.end(),
			[](const DamagePopup& p) { return p.age >= POPUP_LIFETIME; }),
		popups.end());

	// 잔상 HP: 실제 HP보다 높으면 천천히 따라 내려감, 회복 시 바로 맞춤
	if (displayedHp > hp) displayedHp = glm::max((float)hp, displayedHp - 40.f * deltaTime);
	else displayedHp = (float)hp;
}

bool GameUI::blink(float period) const {
	return std::fmod(time, period) < period * 0.6f;
}

void GameUI::draw(GameState state, const HudInfo& info) {
	int fbWidth = 0, fbHeight = 0;
	glfwGetFramebufferSize(window, &fbWidth, &fbHeight);
	if (fbWidth <= 0 || fbHeight <= 0) return;

	ui.begin(fbWidth, fbHeight);

	switch (state) {
	case GameState::Title:   drawTitle(); break;
	case GameState::Playing: drawHud(info); break;
	case GameState::Victory: drawResult(true, info); break;
	case GameState::Defeat:  drawResult(false, info); break;
	}

	ui.end();
}

// ===== 전투 HUD =====
void GameUI::drawHud(const HudInfo& info) {
	float w = (float)ui.width;
	float h = (float)ui.height;

	// 피격 시 화면 전체가 살짝, 가장자리는 진하게 붉어짐 (안쪽으로 갈수록 옅어지는 3겹)
	if (damageFlash > 0.f) {
		ui.rect(0.f, 0.f, w, h, glm::vec4(0.9f, 0.05f, 0.05f, 0.12f * damageFlash));
		for (int layer = 0; layer < 3; ++layer) {
			float edge = 26.f * (layer + 1);
			glm::vec4 c(0.9f, 0.05f, 0.05f, 0.22f * damageFlash);
			ui.rect(0.f, 0.f, w, edge, c);
			ui.rect(0.f, h - edge, w, edge, c);
			ui.rect(0.f, edge, edge, h - 2.f * edge, c);
			ui.rect(w - edge, edge, edge, h - 2.f * edge, c);
		}
	}

	drawDamagePopups(info);

	drawHpBar(info);

	// 오른쪽 위: 점수·웨이브·남은 적 (보스전에는 BOSS FIGHT)
	float right = w - 20.f;
	ui.rect(right - 230.f, 12.f, 240.f, 84.f, PANEL);
	ui.textRight("SCORE " + std::to_string(info.score), right - 4.f, 22.f, 4.f, GOLD);
	if (info.bossActive) {
		ui.textRight("BOSS FIGHT", right - 4.f, 58.f, 3.f, RED);
	}
	else {
		ui.textRight("WAVE " + std::to_string(info.wave) + "/" + std::to_string(info.totalWaves),
			right - 4.f, 56.f, 2.5f, WHITE);
		ui.textRight("ENEMY " + std::to_string(info.enemies), right - 4.f, 76.f, 2.f, GRAY);
	}

	if (info.bossActive) drawBossBar(info);
	drawBanners(info);
	drawWeaponSlots(info);
}

void GameUI::drawBossBar(const HudInfo& info) {
	float w = (float)ui.width;
	float barW = 340.f, barH = 20.f;
	float barX = (w - barW) * 0.5f;
	float barY = 38.f;
	float maxHp = (float)glm::max(1, info.bossMaxHp);
	float ratio = glm::clamp(info.bossHp / maxHp, 0.f, 1.f);

	// 잔상: 천천히 따라 내려감
	if (displayedBossHp < 0.f || displayedBossHp < info.bossHp) displayedBossHp = (float)info.bossHp;
	displayedBossHp = glm::max((float)info.bossHp, displayedBossHp - maxHp * 0.25f * lastDeltaTime);
	float trailRatio = glm::clamp(displayedBossHp / maxHp, 0.f, 1.f);

	ui.rect(barX - 10.f, 8.f, barW + 20.f, barH + 40.f, PANEL);
	ui.text("BOSS", barX, 16.f, 2.5f, RED);
	if (info.bossEnraged && blink(0.4f)) {
		ui.textRight("ENRAGED", barX + barW, 16.f, 2.5f, GOLD);
	}

	ui.rect(barX, barY, barW, barH, glm::vec4(0.15f, 0.1f, 0.1f, 1.f));
	ui.rect(barX, barY, barW * trailRatio, barH, glm::vec4(1.f, 0.85f, 0.6f, 0.6f));
	glm::vec4 fill = info.bossEnraged ? glm::vec4(0.95f, 0.15f, 0.05f, 1.f) : glm::vec4(0.75f, 0.1f, 0.12f, 1.f);
	ui.rect(barX, barY, barW * ratio, barH, fill);
	ui.rect(barX, barY, barW * ratio, barH * 0.3f, glm::vec4(1.f, 1.f, 1.f, 0.18f));
	// 절반 지점 표시 (분노 진입선)
	ui.rect(barX + barW * 0.5f - 1.f, barY, 2.f, barH, glm::vec4(0.f, 0.f, 0.f, 0.6f));
	ui.rectOutline(barX, barY, barW, barH, 2.f, glm::vec4(0.f, 0.f, 0.f, 0.85f));
}

void GameUI::drawBanners(const HudInfo& info) {
	float w = (float)ui.width;
	float h = (float)ui.height;
	float y = h * 0.3f;

	// 보스 등장 경고: 붉은 띠가 깜빡임
	if (bossWarningTime > 0.f) {
		float k = bossWarningTime / BOSS_WARNING_DURATION;
		float alpha = glm::min(1.f, k * 3.f);
		float pulse = 0.5f + 0.5f * std::sin(time * 12.f);
		ui.rect(0.f, y - 24.f, w, 120.f, glm::vec4(0.35f, 0.f, 0.f, 0.55f * alpha));
		ui.rect(0.f, y - 24.f, w, 6.f, glm::vec4(1.f, 0.15f, 0.1f, alpha * pulse));
		ui.rect(0.f, y + 90.f, w, 6.f, glm::vec4(1.f, 0.15f, 0.1f, alpha * pulse));
		ui.textCentered("WARNING", w * 0.5f, y, 8.f, withAlpha(RED, alpha * (0.6f + 0.4f * pulse)));
		ui.textCentered("BOSS APPROACHING", w * 0.5f, y + 64.f, 3.f, withAlpha(WHITE, alpha));
		return;
	}

	// 웨이브 클리어: 클리어 직후 잠깐
	if (clearBannerTime > 0.f) {
		float k = clearBannerTime / CLEAR_BANNER_DURATION;
		float alpha = glm::min(1.f, k * 3.f);
		float pop = 1.f + 0.4f * glm::max(0.f, (k - 0.8f) * 5.f); // 처음에 크게 튀어나옴
		ui.rect(0.f, y - 20.f, w, 110.f, withAlpha(PANEL, alpha));
		ui.textCentered("WAVE " + std::to_string(clearedWave) + " CLEAR", w * 0.5f, y, 7.f * pop,
			withAlpha(glm::vec4(0.45f, 1.f, 0.5f, 1.f), alpha));
		ui.textCentered("+" + std::to_string(clearedBonus), w * 0.5f, y + 62.f, 4.f, withAlpha(GOLD, alpha));
		return;
	}

	// 다음 웨이브 안내
	if (info.waveBreak) {
		float fadeIn = glm::clamp((3.f - info.breakTimeLeft) * 2.f, 0.f, 1.f);
		ui.rect(0.f, y - 20.f, w, 110.f, withAlpha(PANEL, fadeIn));
		ui.textCentered("WAVE " + std::to_string(info.nextWave), w * 0.5f, y, 8.f, withAlpha(GOLD, fadeIn));
		std::string sub = info.nextWave == 3 ? "SIDE GATES OPEN" : "GET READY";
		ui.textCentered(sub, w * 0.5f, y + 66.f, 3.f, withAlpha(WHITE, fadeIn));
	}
}

void GameUI::drawHpBar(const HudInfo& info) {
	float x = 20.f, y = 16.f;
	float barX = x + 60.f, barW = 280.f, barH = 26.f;
	float maxHp = (float)glm::max(1, info.maxHp);
	float ratio = glm::clamp(info.hp / maxHp, 0.f, 1.f);
	float trailRatio = glm::clamp(displayedHp / maxHp, 0.f, 1.f);

	ui.rect(x - 8.f, y - 8.f, barW + 76.f, barH + 16.f, PANEL);
	ui.text("HP", x, y + 3.f, 3.f, WHITE);

	ui.rect(barX, y, barW, barH, glm::vec4(0.15f, 0.15f, 0.18f, 1.f));
	ui.rect(barX, y, barW * trailRatio, barH, glm::vec4(1.f, 1.f, 1.f, 0.55f)); // 잔상
	ui.rect(barX, y, barW * ratio, barH, hpColor(ratio));
	ui.rect(barX, y, barW * ratio, barH * 0.3f, glm::vec4(1.f, 1.f, 1.f, 0.18f)); // 윗면 하이라이트
	ui.rectOutline(barX, y, barW, barH, 2.f, glm::vec4(0.f, 0.f, 0.f, 0.8f));

	std::string hpText = std::to_string(glm::max(0, info.hp));
	ui.textRight(hpText, barX + barW - 6.f, y + 6.f, 2.f, glm::vec4(0.f, 0.f, 0.f, 0.85f));

	// HP가 낮으면 바 테두리 깜빡임
	if (ratio <= 0.3f && blink(0.5f)) {
		ui.rectOutline(barX - 2.f, y - 2.f, barW + 4.f, barH + 4.f, 2.f, RED);
	}
}

void GameUI::drawWeaponSlots(const HudInfo& info) {
	const char* names[3] = { "GUN", "MINI", "CANNON" };
	float slotW = 84.f, slotH = 56.f, gap = 10.f;
	float totalW = 3.f * slotW + 2.f * gap;
	float x0 = (ui.width - totalW) * 0.5f;
	float y = ui.height - slotH - 18.f;

	for (int i = 0; i < 3; ++i) {
		float x = x0 + i * (slotW + gap);
		bool selected = (i == info.weapon);

		ui.rect(x, y, slotW, slotH, selected ? glm::vec4(0.25f, 0.2f, 0.05f, 0.85f) : PANEL);
		ui.rectOutline(x, y, slotW, slotH, selected ? 3.f : 1.f, selected ? GOLD : withAlpha(GRAY, 0.6f));
		ui.text(std::to_string(i + 1), x + 6.f, y + 6.f, 2.f, selected ? GOLD : GRAY);
		ui.textCentered(names[i], x + slotW * 0.5f, y + 23.f, 2.f, selected ? WHITE : GRAY);
		std::string ammo = i == 0 ? "INF" : std::to_string(i == 1 ? info.automaticAmmo : info.cannonAmmo);
		ui.textCentered(ammo, x + slotW * 0.5f, y + 41.f, 1.f, selected ? WHITE : GRAY);
	}
}

void GameUI::drawDamagePopups(const HudInfo& info) {
	for (const DamagePopup& p : popups) {
		float k = p.age / POPUP_LIFETIME;

		// 위로 떠오르며 투명해짐
		glm::vec3 pos = p.worldPos + glm::vec3(0.f, 0.6f + 0.8f * k, 0.f);
		glm::vec4 clip = info.viewProjection * glm::vec4(pos, 1.f);
		if (clip.w <= 0.f) continue;

		float sx = (clip.x / clip.w * 0.5f + 0.5f) * ui.width;
		float sy = (1.f - (clip.y / clip.w * 0.5f + 0.5f)) * ui.height;

		// 처음엔 크게 튀었다가 작아짐
		float pixel = 4.f + 2.f * glm::max(0.f, 1.f - k * 4.f);
		float alpha = 1.f - k * k;
		std::string text = "-" + std::to_string(p.amount);

		ui.textCentered(text, sx + 2.f, sy + 2.f, pixel, glm::vec4(0.f, 0.f, 0.f, 0.7f * alpha));
		ui.textCentered(text, sx, sy, pixel, glm::vec4(1.f, 0.25f, 0.2f, alpha));
	}
}

// ===== 시작 화면 =====
void GameUI::drawTitle() {
	float w = (float)ui.width;
	float h = (float)ui.height;

	ui.rect(0.f, 0.f, w, h, glm::vec4(0.f, 0.f, 0.03f, 0.6f));

	float titleY = h * 0.26f;
	// 그림자 + 본문
	ui.textCentered("CUBE ARENA", w * 0.5f + 5.f, titleY + 5.f, 11.f, glm::vec4(0.f, 0.f, 0.f, 0.6f));
	ui.textCentered("CUBE ARENA", w * 0.5f, titleY, 11.f, GOLD);
	ui.textCentered("QUARTER-VIEW WAVE SURVIVAL", w * 0.5f, titleY + 100.f, 3.f, GRAY);

	if (blink()) {
		ui.textCentered("PRESS ENTER TO START", w * 0.5f, h * 0.58f, 4.f, WHITE);
	}

	float helpY = h * 0.74f;
	ui.rect(w * 0.5f - 300.f, helpY - 16.f, 600.f, 96.f, PANEL);
	ui.textCentered("WASD  MOVE      MOUSE  AIM", w * 0.5f, helpY, 2.5f, GRAY);
	ui.textCentered("CLICK  FIRE     1-3  WEAPON", w * 0.5f, helpY + 28.f, 2.5f, GRAY);
	ui.textCentered("ESC  QUIT", w * 0.5f, helpY + 56.f, 2.5f, GRAY);
}

// ===== 결과 화면 =====
void GameUI::drawResult(bool victory, const HudInfo& info) {
	float w = (float)ui.width;
	float h = (float)ui.height;

	glm::vec4 overlay = victory
		? glm::vec4(0.02f, 0.12f, 0.06f, 0.65f)
		: glm::vec4(0.18f, 0.0f, 0.0f, 0.65f);
	glm::vec4 headColor = victory ? glm::vec4(0.45f, 1.f, 0.5f, 1.f) : RED;
	std::string head = victory ? "VICTORY!" : "GAME OVER";

	ui.rect(0.f, 0.f, w, h, overlay);

	float y = h * 0.28f;
	ui.textCentered(head, w * 0.5f + 5.f, y + 5.f, 11.f, glm::vec4(0.f, 0.f, 0.f, 0.6f));
	ui.textCentered(head, w * 0.5f, y, 11.f, headColor);

	ui.rect(w * 0.5f - 220.f, y + 110.f, 440.f, 110.f, PANEL);
	ui.textCentered("SCORE " + std::to_string(info.score), w * 0.5f, y + 126.f, 5.f, GOLD);
	ui.textCentered("WAVE " + std::to_string(info.wave) + "/" + std::to_string(info.totalWaves),
		w * 0.5f, y + 180.f, 3.f, WHITE);

	if (blink()) {
		ui.textCentered("PRESS R TO RESTART", w * 0.5f, h * 0.72f, 4.f, WHITE);
	}
	ui.textCentered("ESC  QUIT", w * 0.5f, h * 0.72f + 50.f, 2.5f, GRAY);
}
