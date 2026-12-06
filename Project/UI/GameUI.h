#pragma once
#include "UIRenderer.h"
#include <vector>

// 시작 → 전투 → 결과(승리/패배)
enum class GameState { Title, Playing, Victory, Defeat };

// HUD에 표시할 값 (main에서 매 프레임 채워서 넘긴다)
struct HudInfo {
	int hp = 100;
	int maxHp = 100;
	int score = 0;
	int wave = 0;          // 현재 웨이브(1부터, 0이면 시작 전)
	int totalWaves = 5;
	int enemies = 0;       // 남은 적 수
	bool waveBreak = false;     // 웨이브 사이 휴식 중
	int nextWave = 1;           // 휴식 후 시작할 웨이브
	float breakTimeLeft = 0.f;  // 다음 웨이브까지 남은 시간
	int weapon = 0;        // 0 기본, 1 미니건, 2 대포
	int automaticAmmo = 0;
	int cannonAmmo = 0;
	glm::mat4 viewProjection{ 1.f }; // 피해 숫자를 월드 위치에 띄우기 위한 카메라 행렬

	// 보스
	bool bossActive = false;   // 보스 HP바 표시 여부
	int bossHp = 0;
	int bossMaxHp = 1;
	bool bossEnraged = false;
};

// 화면 UI 전체: 시작 화면, 전투 HUD(HP바·점수·웨이브·무기), 결과 화면
class GameUI {
public:
	UIRenderer ui;

	bool init();
	void reset(int hp);              // 재시작 시 호출
	// 플레이어가 맞았을 때: 화면 가장자리가 붉게 깜빡이고, worldPos 위에 "-피해량"이 떠오른다
	void onPlayerDamaged(int damage, const glm::vec3& worldPos);
	void onWaveCleared(int wave, int bonus); // "WAVE N CLEAR +보너스" 배너
	void onBossAppear();                     // 보스 등장 경고 배너
	void update(float deltaTime, int hp);
	void draw(GameState state, const HudInfo& info);

private:
	float displayedHp = 100.f;  // 천천히 줄어드는 잔상 HP
	float displayedBossHp = -1.f;
	float lastDeltaTime = 0.f;
	float clearBannerTime = 0.f;
	int clearedWave = 0;
	int clearedBonus = 0;
	float bossWarningTime = 0.f;
	static constexpr float CLEAR_BANNER_DURATION = 1.6f;
	static constexpr float BOSS_WARNING_DURATION = 3.f;
	float damageFlash = 0.f;
	float time = 0.f;

	struct DamagePopup {
		glm::vec3 worldPos;
		int amount;
		float age;
	};
	std::vector<DamagePopup> popups;
	static constexpr float POPUP_LIFETIME = 0.8f;

	void drawHud(const HudInfo& info);
	void drawHpBar(const HudInfo& info);
	void drawDamagePopups(const HudInfo& info);
	void drawBossBar(const HudInfo& info);
	void drawBanners(const HudInfo& info);
	void drawWeaponSlots(const HudInfo& info);
	void drawTitle();
	void drawResult(bool victory, const HudInfo& info);
	bool blink(float period = 1.f) const;
};
