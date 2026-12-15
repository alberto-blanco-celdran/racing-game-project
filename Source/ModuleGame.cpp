#include "Globals.h"
#include "Application.h"
#include "ModuleRender.h"
#include "ModuleGame.h"
#include "ModuleAudio.h"
#include "ModulePhysics.h"
#include "ModuleWindow.h"

#include <algorithm>
#include <iostream> // DEBUG

// Base class for everything in the scene that has a physics body.
class PhysicsEntity
{
protected:
	PhysicsEntity(PhysBody* _body)
		: body(_body), markedForDeletion(false)
	{
		_body->owner = this;
	}

public:
	virtual ~PhysicsEntity() = default;
	virtual void Update() = 0;

	PhysBody* body;
	bool markedForDeletion;
};

// A vehicle's wheel.
class Wheel : public PhysicsEntity
{
private:
	const float INERTIA_DAMP = 0.1f;
	const float DRAG_FORCE = 2.0f;
	const float STEER_TORQUE = 15.0f;
	const float MAX_LATERAL_IMPULSE = 2.5f; // NOTE: used to calculate the wheel's grip

public:
	Wheel(ModulePhysics* physics)
		: PhysicsEntity(physics->CreateRectangle(0, 0, 4, 8, 0, 0)) // NOTE: tutorial tire size was 0.5f, 1.25f -- take into account when adjusting properties
	{
		
	}

	b2Vec2 GetForwardVelocity()
	{
		b2Vec2 forward = body->body->GetWorldVector(FORWARD);
		return b2Dot(forward, body->body->GetLinearVelocity()) * forward;
	}

	b2Vec2 GetLateralVelocity()
	{
		b2Vec2 right = body->body->GetWorldVector(RIGHT);
		return b2Dot(right, body->body->GetLinearVelocity()) * right;
	}

	void UpdateFriction()
	{
		// make it roll
		b2Vec2 impulse = body->body->GetMass() * -GetLateralVelocity();
		float impulseLen = impulse.Length();
		if (impulseLen > MAX_LATERAL_IMPULSE) impulse *= MAX_LATERAL_IMPULSE / impulseLen; // allow skidding
		body->body->ApplyLinearImpulse(impulse, body->body->GetWorldCenter(), false);
		body->body->ApplyAngularImpulse(INERTIA_DAMP * body->body->GetInertia() * -body->body->GetAngularVelocity(), false);

		// apply drag
		b2Vec2 forwardNormal = GetForwardVelocity();
		float forwardSpeed = forwardNormal.Normalize();
		float dragForceMag = -DRAG_FORCE * forwardSpeed;
		body->body->ApplyForce(dragForceMag * forwardNormal, body->body->GetWorldCenter(), true );
	}

	void UpdateDrive()
	{
		float desiredSpeed = throttle > 0 ? maxForwardSpeed * throttle : maxBackwardSpeed * throttle;

		// get current speed
		b2Vec2 forwardNormal = body->body->GetWorldVector(FORWARD);
		float speed = b2Dot(GetForwardVelocity(), forwardNormal);

		// apply force
		float force = desiredSpeed > speed ? maxDriveForce : -maxDriveForce;
		if (std::abs(force) < 0.01f) return; // NOTE: avoids unnecessary near zero forces being applied
		body->body->ApplyForce(force * forwardNormal, body->body->GetWorldCenter(), true);
	}

	void UpdateTurn()
	{
		body->body->ApplyTorque(STEER_TORQUE * steering, true);
	}

	void Update() override
	{
		UpdateFriction();
		UpdateDrive();
		UpdateTurn();
	}

	float maxForwardSpeed = 100.0f;
	float maxBackwardSpeed = 20.0f;
	float maxDriveForce = 150.0f;
	float throttle = 0;
	float steering = 0;
};

// Drivable vehicle.
class Vehicle : public PhysicsEntity
{
protected:
	std::vector<Wheel*> wheels;
	std::vector<b2RevoluteJoint*> steeringJoints;

public:
	Vehicle(ModuleGame* game, ModulePhysics* physics, int x, int y, Texture2D& _texture)
		: PhysicsEntity(physics->CreateRectangle(x, y, 16, 32))
		, texture(_texture)
	{
		game->entities.push_back(CreateFrontWheel(physics, -10, -20));
		game->entities.push_back(CreateFrontWheel(physics, 10, -20));
		game->entities.push_back(CreateRearWheel(physics, -10, 20));
		game->entities.push_back(CreateRearWheel(physics, 10, 20));
	}

	~Vehicle()
	{
		for (const auto& wheel : wheels) wheel->markedForDeletion = true;
	}

	Wheel* CreateFrontWheel(ModulePhysics* physics, int x, int y)
	{
		b2RevoluteJointDef jointDef;
		jointDef.bodyA = body->body;
		jointDef.enableLimit = true;
		jointDef.lowerAngle = 0; // DEBUG
		jointDef.upperAngle = 0; // DEBUG
		jointDef.localAnchorB.SetZero(); // anchor is on the center of the wheel

		Wheel* wheel = new Wheel(physics);
		jointDef.bodyB = wheel->body->body;
		jointDef.localAnchorA.Set(PIXEL_TO_METERS(x), PIXEL_TO_METERS(y));
		wheels.push_back(wheel); // register as a wheel from this vehicle
		steeringJoints.push_back((b2RevoluteJoint*)physics->CreateJoint(jointDef)); // create (and register) joint

		return wheel;
	}

	Wheel* CreateRearWheel(ModulePhysics* physics, int x, int y)
	{
		b2WeldJointDef jointDef;
		jointDef.bodyA = body->body;
		jointDef.localAnchorB.SetZero(); // anchor is on the center of the wheel

		Wheel* wheel = new Wheel(physics);
		jointDef.bodyB = wheel->body->body;
		jointDef.localAnchorA.Set(PIXEL_TO_METERS(x), PIXEL_TO_METERS(y));
		wheels.push_back(wheel); // register as wheel from this vehicle
		physics->CreateJoint(jointDef); // create joint

		return wheel;
	}

	void Draw()
	{
		int x, y;
		body->GetPosition(x, y);
		Rectangle source = { 0.0f, 0.0f, (float)texture.width, (float)texture.height };
		Rectangle dest = { (float)x, (float)y, (float)texture.width, (float)texture.height };
		Vector2 origin = { (float)texture.width / 2.0f, (float)texture.height / 2.0f };
		DrawTexturePro(texture, source, dest, origin, body->GetRotation() * RAD2DEG, WHITE);
	}

	void Update() override
	{
		for (int i = 0; i < 2; i++)
		{
			wheels[i]->steering = steering;
			wheels[i + 2]->throttle = throttle;
		}
		Draw();
	}

	float throttle = 0;
	float steering = 0;
	Texture2D texture;
};

// Drivable vehicle.
/*class Vehicle : public PhysicsEntity
{

public:
	Vehicle(ModulePhysics* physics, int x, int y, Texture2D& _texture)
		: PhysicsEntity(physics->CreateRectangle(x, y, 8, 16)), texture(_texture)
	{
		friction = 0.5f;
		engineTorque = 1.0f;
		maxSteerAngle = 20.0f;
		body->body->SetTransform(body->body->GetWorldCenter(), PI); // HACK


	}

	void Update() override
	{
		b2Vec2 velocity = body->body->GetLinearVelocity();
		b2Vec2 forward = body->body->GetWorldVector(FORWARD);
		b2Vec2 engineForce = throttle * engineTorque * forward;
		float steerAngle = maxSteerAngle * steering;
		b2Vec2 direction = { forward.x * cos(steerAngle) - forward.y * sin(steerAngle), forward.x * sin(steerAngle) + forward.y * cos(steerAngle) };
		b2Vec2 directionRight = { -direction.y, direction.x };
		b2Vec2 frictionForce = -(b2Dot(velocity, directionRight) * friction * directionRight); // TODO: add friction limit
		// b2Vec2 targetForce = engineForce + frictionForce;
		body->body->ApplyForceToCenter(engineForce, true);
		body->body->ApplyForceToCenter(frictionForce, true);
		body->body->SetAngularVelocity(-b2Dot(velocity, directionRight));

		// Debug
		b2Vec2 pos = body->body->GetWorldCenter();
		DrawLine(METERS_TO_PIXELS(pos.x), METERS_TO_PIXELS(pos.y), METERS_TO_PIXELS(pos.x + engineForce.x), METERS_TO_PIXELS(pos.y + engineForce.y), BLUE);
		DrawLine(METERS_TO_PIXELS(pos.x), METERS_TO_PIXELS(pos.y), METERS_TO_PIXELS(pos.x + direction.x), METERS_TO_PIXELS(pos.y + direction.y), PURPLE);
		DrawLine(METERS_TO_PIXELS(pos.x), METERS_TO_PIXELS(pos.y), METERS_TO_PIXELS(pos.x + directionRight.x), METERS_TO_PIXELS(pos.y + directionRight.y), {0, 255, 255, 255});
		DrawLine(METERS_TO_PIXELS(pos.x + engineForce.x), METERS_TO_PIXELS(pos.y + engineForce.y), METERS_TO_PIXELS(pos.x + engineForce.x + frictionForce.x), METERS_TO_PIXELS(pos.y + engineForce.y + frictionForce.y), RED);
		// DrawLine(METERS_TO_PIXELS(pos.x), METERS_TO_PIXELS(pos.y), METERS_TO_PIXELS(pos.x + targetForce.x), METERS_TO_PIXELS(pos.y + targetForce.y), BLACK);
		DrawText("ENGINE", 8, 32, 10, BLUE);
		DrawText("DIRECTION", 8, 48, 10, PURPLE);
		DrawText("FRICTION", 8, 64, 10, RED);
		// DrawText("TARGET", 8, 80, 10, BLACK);

		Draw();
	}

	void Draw() {

		int x, y;
		body->GetPosition(x, y);
		Rectangle source = { 0.0f, 0.0f, (float)texture.width, (float)texture.height };
		Rectangle dest = { (float)x, (float)y, (float)texture.width, (float)texture.height };
		Vector2 origin = { (float)texture.width / 2.0f, (float)texture.height / 2.0f };
		DrawTexturePro(texture, source, dest, origin, body->GetRotation() * RAD2DEG, WHITE);
	}

	// NOTE: consider have different cars of different pokemon, having different weights, handling, ...
	float friction;
	float engineTorque;
	float maxSteerAngle;
	float throttle = 0;
	float steering = 0;
	Texture2D texture;

};*/

ModuleGame::ModuleGame(Application* app, bool start_enabled)
	: Module(app, start_enabled)
{}

// Load assets.
bool ModuleGame::Start()
{
	LOG("Loading assets...");
	carP = LoadTexture("Assets/PNG/Cars/car_black_small_5.png");

	player = new Vehicle(this, App->physics, 160, 320, carP);
	entities.push_back(player);
	CamUpdate();
	background = LoadTexture("Assets/race_map.png");

	return true;
}

// Unload assets.
bool ModuleGame::CleanUp()
{
	LOG("Unloading scene...");
	UnloadTexture(background);
	UnloadTexture(carP);

	return true;
}

// Update.
update_status ModuleGame::Update()
{
	App->renderer->Draw(background, 0, 0);

	// Toggle debug
	if (IsKeyPressed(KEY_F1)) debug = !debug;

	// Update & deletion
	for (PhysicsEntity* entity : entities)
	{
		if (entity->markedForDeletion) {
			DestroyEntity(entity);
			continue;
		}
		entity->Update();
	}

	// Update camera
	CamUpdate();

	// Car input
	if (IsKeyDown(KEY_UP)) {
		player->throttle = 1.0f;
	}
	else if (IsKeyDown(KEY_DOWN)) {
		player->throttle = -1.0f;
	}
	else {
		player->throttle = 0.0f;
	}

	if (IsKeyDown(KEY_LEFT)) {
		player->steering = -1.0f;
	}
	else if (IsKeyDown(KEY_RIGHT)) {
		player->steering = 1.0f;
	}
	else {
		player->steering = 0.0f;
	}

	return UPDATE_CONTINUE;
}

void ModuleGame::CamUpdate() {

	const float scale = 2.0f;
	auto& cam = App->renderer->camera;
	
	int windowW = App->window->GetWidth();
	int windowH = App->window->GetHeight();

	int width = background.height;
	int height = background.width;

	float camw = windowW / scale;
	float camh = windowH / scale;

	b2Vec2 p = player->body->body->GetPosition();

	float px = METERS_TO_PIXELS(p.x);
	float py = METERS_TO_PIXELS(p.y);

	float xcam = (camw / 2.0f - px);
	float ycam = (camh / 2.0f - py);

	float minX = -(width - camw);
	float minY = -(height - camh);

	if (xcam < minX) xcam = minX;
	if (xcam > 0.0f) xcam = 0.0f;
	if (ycam < minY) ycam = minY;
	if (ycam > 0.0f) ycam = 0.0f;

	cam.x = xcam;
	cam.y = ycam;
}

void ModuleGame::DestroyEntity(PhysicsEntity* entity)
{
	entities.erase(std::find(entities.begin(), entities.end(), entity));
	App->physics->DestroyBody(entity->body);
	delete entity;
}

void ModuleGame::DestroyAllEntities()
{
	for (PhysicsEntity* entity : entities)
	{
		App->physics->DestroyBody(entity->body);
		delete entity;
	}
	entities.clear();
}