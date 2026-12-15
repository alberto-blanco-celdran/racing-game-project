#pragma once

#include "Globals.h"
#include "Module.h"

#include "p2Point.h"

#include "raylib.h"
#include <vector>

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
