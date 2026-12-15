#pragma once

#include "Module.h"
#include "Globals.h"

#include "box2d/box2d.h"
#include "ModuleGame.h"

// Gravity in m/s^2. Screen Y grows DOWNWARDS and we convert meters <-> pixels without flipping Y,
// so a POSITIVE Y gravity makes bodies fall down on screen. That is why the world receives -GRAVITY_Y.
#define GRAVITY_X 0.0f
#define GRAVITY_Y 0.0f

// Units: Box2D works in meters (float), raylib draws in pixels (int)
#define PIXELS_PER_METER 30.0f // if touched change METER_PER_PIXEL too
#define METER_PER_PIXEL (1.0f / PIXELS_PER_METER)  // this is 1 / PIXELS_PER_METER !

#define METERS_TO_PIXELS(m) ((int) floor(PIXELS_PER_METER * (m)))
#define PIXEL_TO_METERS(p)  ((float) METER_PER_PIXEL * (p))

// Relative vectors
#define FORWARD	b2Vec2(0.0f, -1.0f)
#define RIGHT	b2Vec2(1.0f, 0.0f)


// Small class to return to other modules to track position and rotation of physics bodies
class PhysBody
{
public:
	PhysBody() : body(NULL), listener(NULL), owner(NULL)
	{}

	void GetPosition(int& x, int& y) const;
	float GetRotation() const;
	bool Contains(int x, int y) const;
	int RayCast(int x1, int y1, int x2, int y2, float& normal_x, float& normal_y) const;

	b2Body* body;
	Module* listener; // Module that listens to the collisions of this body
	PhysicsEntity* owner;
};

// Module --------------------------------------
class ModulePhysics : public Module, public b2ContactListener
{
public:
	ModulePhysics(Application* app, bool start_enabled = true);
	~ModulePhysics();

	bool Start();
	update_status PreUpdate();
	update_status PostUpdate();
	bool CleanUp();

	PhysBody* CreateCircle(int x, int y, int radius, uint64_t categoryBits = 1, uint64_t maskBits = UINT64_MAX);
	PhysBody* CreateStaticCircle(int x, int y, int radius, uint64_t categoryBits = 1, uint64_t maskBits = UINT64_MAX);
	PhysBody* CreateRectangle(int x, int y, int half_width, int half_height, uint64_t categoryBits = 1, uint64_t maskBits = UINT64_MAX);
	PhysBody* CreateStaticRectangle(int x, int y, int half_width, int half_height, uint64_t categoryBits = 1, uint64_t maskBits = UINT64_MAX);
	PhysBody* CreateRectangleSensor(int x, int y, int half_width, int half_height, uint64_t categoryBits = 1, uint64_t maskBits = UINT64_MAX);
	PhysBody* CreateChain(int x, int y, const int* points, int size, uint64_t categoryBits = 1, uint64_t maskBits = UINT64_MAX);
	PhysBody* CreateOpenChain(int x, int y, const int* points, int size, uint64_t categoryBits = 1, uint64_t maskBits = UINT64_MAX);
	PhysBody* CreatePolygon(int x, int y, const int* points, int size, uint64_t categoryBits = 1, uint64_t maskBits = UINT64_MAX);
	b2Joint* CreateJoint(b2JointDef& def);

	void BeginContact(b2Contact* contact) override;
	void DestroyBody(PhysBody* pbody);

	bool debug;

private:
	b2World* world;
	b2Body* ground;
	b2MouseJoint* mouse_joint;
};
