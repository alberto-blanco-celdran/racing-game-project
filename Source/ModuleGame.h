#pragma once

#include "Globals.h"
#include "Module.h"

#include "p2Point.h"

#include "raylib.h"
#include <vector>
#include <map>

class PhysBody;
class PhysicsEntity;
class Vehicle;

class ModuleGame : public Module
{
protected:
	Texture2D background;
	Vehicle* player;

	Texture2D p1;
	Texture2D p2;
	Texture2D p3;
	Texture2D p4;
	Texture2D p5;
	Texture2D p6;
	Texture2D p7;
	Texture2D p8;
	Texture2D p9;
	Texture2D p10;

	uint32 ap1;
	uint32 ap2;
	uint32 ap3;
	uint32 ap4;
	uint32 ap5;
	uint32 ap6;
	uint32 ap7;
	uint32 ap8;
	uint32 ap9;
	uint32 ap0;
	uint32 aturbo;
	uint32 aacelerar;
	uint32 abrake;
	std::map<int, Texture2D&> skins
	{
		{ KEY_ONE, p1 },
		{ KEY_TWO, p2 },
		{ KEY_THREE, p3 },
		{ KEY_FOUR, p4 },
		{ KEY_FIVE, p5 },
		{ KEY_SIX, p6 },
		{ KEY_SEVEN, p7 },
		{ KEY_EIGHT, p8 },
		{ KEY_NINE, p9 },
		{ KEY_ZERO, p10 },
	};

	std::map<int, uint32&> audio
	{
		{ KEY_ONE, ap1 },
		{ KEY_TWO, ap2 },
		{ KEY_THREE, ap3 },
		{ KEY_FOUR, ap4 },
		{ KEY_FIVE, ap5 },
		{ KEY_SIX, ap6 },
		{ KEY_SEVEN, ap7 },
		{ KEY_EIGHT, ap8 },
		{ KEY_NINE, ap9 },
		{ KEY_ZERO, ap0 },
	};

public:
	ModuleGame(Application* app, bool start_enabled = true);
	// ~ModuleGame();

	bool Start();
	update_status Update();
	bool CleanUp();

	void OnCollision(PhysBody* bodyA, PhysBody* bodyB) override;

	void CamUpdate();
	void DestroyEntity(PhysicsEntity* entity);
	void DestroyAllEntities();
	
	std::vector<PhysicsEntity*> entities;

	float lapTime = 0;
	float bestTime = 0;
	float lastTime = 0;
	bool canDoLap = false;
	float startCountdown = 0;
};
