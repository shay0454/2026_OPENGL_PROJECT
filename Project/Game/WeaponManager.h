#pragma once
#include "LowPolyTank.h"
#include "Bullet.h"
#include "../Graphics/Light.h"
#include <vector>

class WeaponManager {
private:
	LowPolyTank& tank;
	std::vector<Bullet>& bullets;
	Light& muzzleFlash;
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

public:
	WeaponManager(LowPolyTank& tank, std::vector<Bullet>& bullets, Light& muzzleFlash);
	void reset();
	void selectWeapon(LowPolyTank::Weapon weapon);
	void refillForWave(int clearedWave);
	void prepareBossDebug();
	void update(float deltaTime, bool firing);
	int getAutomaticAmmo() const { return automaticAmmo; }
	int getCannonAmmo() const { return cannonAmmo; }
};
