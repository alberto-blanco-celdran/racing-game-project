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
	Vehicle* player;
	Texture2D background;
	Texture2D carP;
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

	std::map<int, Texture2D&> skins {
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

public:
	ModuleGame(Application* app, bool start_enabled = true);
	// ~ModuleGame();

	bool Start();
	update_status Update();
	bool CleanUp();

	// void OnCollision(PhysBody* bodyA, PhysBody* bodyB) override;

	void CamUpdate();
	void DestroyEntity(PhysicsEntity* entity);
	void DestroyAllEntities();

	bool debug = true; // TODO: change to 'false' before Release
	std::vector<PhysicsEntity*> entities;
};
