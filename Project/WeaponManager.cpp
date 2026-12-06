#include "WeaponManager.h"

WeaponManager::WeaponManager(LowPolyTank& tank, std::vector<Bullet>& bullets, Light& muzzleFlash)
	: tank(tank), bullets(bullets), muzzleFlash(muzzleFlash) {}

void WeaponManager::reset() {
	automaticAmmo = cannonAmmo = 0;
	singleCooldown = automaticCooldown = cannonCooldown = flashTime = 0.f;
	wasFiring = false;
}

void WeaponManager::selectWeapon(LowPolyTank::Weapon weapon) {
	if (weapon == LowPolyTank::Weapon::Automatic && automaticAmmo <= 0) return;
	if (weapon == LowPolyTank::Weapon::Cannon && cannonAmmo <= 0) return;
	tank.setWeapon(weapon);
}

void WeaponManager::refillForWave(int clearedWave) {
	automaticAmmo = glm::min(maxAutomaticAmmo, automaticAmmo + automaticAmmoRefill);
	if (clearedWave >= 3) cannonAmmo = glm::min(maxCannonAmmo, cannonAmmo + cannonAmmoRefill);
}

void WeaponManager::prepareBossDebug() {
	automaticAmmo = glm::max(automaticAmmo, automaticAmmoRefill);
	cannonAmmo = glm::max(cannonAmmo, cannonAmmoRefill);
}

void WeaponManager::update(float deltaTime, bool firing) {
	glm::vec3 turretDirection = tank.getTurretDirection();
	flashTime = glm::max(0.f, flashTime - deltaTime);
	bool automatic = tank.getWeapon() == LowPolyTank::Weapon::Automatic;
	bool cannon = tank.getWeapon() == LowPolyTank::Weapon::Cannon;
	singleCooldown = glm::max(0.f, singleCooldown - deltaTime);
	cannonCooldown = glm::max(0.f, cannonCooldown - deltaTime);
	automaticCooldown -= deltaTime;
	if (!firing || !automatic || !wasFiring)
		automaticCooldown = glm::max(0.f, automaticCooldown);

	while (firing && (automatic ? automaticCooldown <= 0.f :
		!wasFiring && (cannon ? cannonCooldown <= 0.f : singleCooldown <= 0.f))) {
		if ((automatic && automaticAmmo <= 0) || (cannon && cannonAmmo <= 0)) {
			automaticCooldown = glm::max(0.f, automaticCooldown);
			break;
		}
		glm::vec3 muzzlePosition = tank.getMuzzlePosition();
		float elapsed = automatic ? -automaticCooldown : 0.f;
		float lifetime = bulletLifetime;
		glm::vec3 bulletPosition = muzzlePosition + turretDirection * bulletSpeed * glm::min(elapsed, lifetime);
		bullets.emplace_back(bulletPosition, turretDirection, bulletSpeed, lifetime - elapsed, cannon);
		bullets.back().damage = automatic ? 10 : 20;
		if (automatic) automaticAmmo--;
		if (cannon) cannonAmmo--;
		bullets.back().previousPosition = muzzlePosition;
		bullets.back().sweepPending = true;
		muzzleFlash.position = muzzlePosition + turretDirection * 0.03f + glm::vec3(0.f, 0.02f, 0.f);
		flashTime = flashDuration;
		if (!automatic) {
			if (cannon) cannonCooldown = cannonInterval;
			else singleCooldown = singleInterval;
			break;
		}
		automaticCooldown += automaticInterval;
	}
	wasFiring = firing;
	muzzleFlash.intensity = 3.f * flashTime / flashDuration;
}
