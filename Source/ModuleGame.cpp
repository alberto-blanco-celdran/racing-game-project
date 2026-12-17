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
	const float INERTIA_DAMP = 0.01f;
	const float DRAG_FORCE = 0.32; // how much wheels are slowed down by the floor
	const float MAX_LATERAL_IMPULSE = 0.42f; // used to calculate the wheel's grip
	const float BRAKES_DAMP = 4.0f;
	const float HANDBRAKE_DAMP = 1.1f;

public:
	float boost = 1.0f;

	Wheel(ModulePhysics* physics)
		: PhysicsEntity(physics->CreateRectangle(0, 0, 4, 8, 0, 0))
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
		float dragForce = DRAG_FORCE;
		float maxLateralImpulse = MAX_LATERAL_IMPULSE;

		// braking (and handbraking)
		if (handbrake)
		{
			dragForce *= handbrakeForce;
			maxLateralImpulse /= handbrakeForce / HANDBRAKE_DAMP;
		}
		else
		{
			if (brakes > 0)
			{
				dragForce *= 1.0f + (brakesForce - 1.0f) * brakes;
				maxLateralImpulse /= 1.0f + (brakesForce / BRAKES_DAMP - 1.0f) * brakes;
			}
		}

		// make it roll
		b2Vec2 impulse = body->body->GetMass() * -GetLateralVelocity();
		float impulseLen = impulse.Length();
		if (impulseLen > maxLateralImpulse) impulse *= maxLateralImpulse / impulseLen; // allow skidding
		body->body->ApplyLinearImpulse(impulse, body->body->GetWorldCenter(), false);
		body->body->ApplyAngularImpulse(INERTIA_DAMP * body->body->GetInertia() * -body->body->GetAngularVelocity(), false);

		// apply drag
		b2Vec2 forwardNormal = GetForwardVelocity();
		float forwardSpeed = forwardNormal.Normalize();
		float dragForceMag = -dragForce * forwardSpeed;
		body->body->ApplyForce(dragForceMag * forwardNormal, body->body->GetWorldCenter(), true );
	}

	void UpdateDrive()
	{
		if (throttle == 0) return;
		float desiredSpeed = throttle > 0 ? maxForwardSpeed * throttle * boost: maxBackwardSpeed * throttle * boost;

		// get current speed
		b2Vec2 forwardNormal = body->body->GetWorldVector(FORWARD);
		float speed = b2Dot(GetForwardVelocity(), forwardNormal);

		// apply force
		if (desiredSpeed == speed) return;
		float force = desiredSpeed > speed ? maxDriveForce * boost : -maxDriveForce * boost;

		body->body->ApplyForce(force * forwardNormal, body->body->GetWorldCenter(), true);

	}

	void Update() override
	{
		UpdateFriction();
		UpdateDrive();
	}

	float maxForwardSpeed = 64.0f;
	float maxBackwardSpeed = 12.0f;
	float maxDriveForce = 24.0f;
	float brakesForce = 4.0f;
	float handbrakeForce = 2.0f;
	float throttle = 0;
	float brakes = 0;
	bool handbrake = false;
};

// Drivable vehicle.
class Vehicle : public PhysicsEntity
{
private:
	const float STEERING_ANGLE = 35.0f * DEGTORAD; // 35.0f
	const float STEERING_SPEED = 240.f * DEGTORAD; // 160.0f

protected:
	std::vector<Wheel*> wheels;
	std::vector<b2RevoluteJoint*> joints;

public:
	float turboBoost = 0.0f;
	float turboTimer = 0.0f;
	float turboCDtimer = 0.0f;
	float boost = 1.0f;
	uint32 turboFx;
	uint32 accelFx;
	uint32 brakeFx;

	Vehicle(ModuleGame* game, ModulePhysics* physics, ModuleAudio* audio, int x, int y, float angle, Texture2D& _texture, uint _sound)
		: PhysicsEntity(physics->CreateRectangle(x, y, 16, 32))
		, Audio(audio), texture(_texture), Sound(_sound)
	{
		body->body->SetTransform(body->body->GetPosition(), angle); // HACK: tried using the default angle parameter when creating the body -- didn't work, so we're doing it Max Power style :)
		game->entities.push_back(CreateWheel(physics, -10, -20, angle));
		game->entities.push_back(CreateWheel(physics, 10, -20, angle));
		game->entities.push_back(CreateWheel(physics, -10, 20, angle));
		game->entities.push_back(CreateWheel(physics, 10, 20, angle));
		body->listener = game;
	}

	~Vehicle()
	{
		for (const auto& wheel : wheels) wheel->markedForDeletion = true;
	}

	Wheel* CreateWheel(ModulePhysics* physics, int x, int y, float angle)
	{
		b2RevoluteJointDef jointDef;
		jointDef.bodyA = body->body;
		jointDef.enableLimit = true;
		jointDef.lowerAngle = 0;
		jointDef.upperAngle = 0;
		jointDef.localAnchorB.SetZero(); // anchor is on the center of the wheel

		b2Vec2 position = body->body->GetPosition();
		Wheel* wheel = new Wheel(physics);
		wheel->body->body->SetTransform(body->body->GetPosition(), angle); // HACK: my ignorance of Box2D has forced my hand
		wheels.push_back(wheel);

		jointDef.bodyB = wheel->body->body;
		jointDef.localAnchorA.Set(PIXEL_TO_METERS(x), PIXEL_TO_METERS(y));
		b2RevoluteJoint* joint = (b2RevoluteJoint*)physics->CreateJoint(jointDef);
		joints.push_back(joint);

		return wheel;
	}

	void Turbo() {
		if (turboCDtimer > 0.0f) return;
		turboTimer = 1.0f;
		turboCDtimer = 5.0f;
		std::cout << "Turbo activated!" << std::endl;
		Audio->PlayFx(turboFx);
	}

	void Timers(float dt) {
		if (turboTimer > 0.0f)
		{
			turboTimer -= dt;
		}
		else
		{
			if (turboCDtimer > 0.0f) turboCDtimer -= dt;
		}
		boost = turboTimer > 0.0 ? 2.0f : 1.0f;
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
		Timers(GetFrameTime());

		// steering
		float turnRate = STEERING_SPEED * GetFrameTime();
		float angle = joints[0]->GetJointAngle();
		float desiredAngle = STEERING_ANGLE * steering;
		angle += b2Clamp(desiredAngle - angle, -turnRate, turnRate); // calculate how much do the wheels rotate on this frame

		// switching gears
		if (body->body->GetLinearVelocity().LengthSquared() < 8.0f) forwardGear = throttle > 0;

		// throttle and brakes
		float wheelThrottle = throttle;
		float wheelBrakes = 0;

		if ((throttle < 0 && forwardGear) || (throttle >= 0 && !forwardGear))
		{
			wheelThrottle = 0;
			wheelBrakes = std::abs(throttle);
		}

		// sound effects
		if (std::abs(wheelThrottle) > 0) Audio->PlayLoopFx(accelFx);
		if (std::abs(wheelBrakes) > 0 || handbrake) Audio->PlayLoopFx(brakeFx);

		// update wheels
		for (int i = 0; i < 4; i++)
		{
			wheels[i]->brakes = wheelBrakes;
			if (i >= 2)
			{
				wheels[i]->throttle = wheelThrottle;
				wheels[i]->handbrake = handbrake;
				continue;
			}
			joints[i]->SetLimits(angle, angle);
			wheels[i + 2]->throttle = throttle;
			wheels[i + 2]->boost = boost;
		}

		// draw body
		Draw();
	}

	float throttle = 0;
	float steering = 0;
	bool handbrake = false;
	bool forwardGear = true;
	Texture2D texture;
	ModuleAudio* Audio;
	uint32 Sound;
};

// I'm sorry little one.
// YOU WILL NOT BE FORGOTTEN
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

// Lap detector
class LapSensor : public PhysicsEntity
{
public:
	LapSensor(ModulePhysics* physics, Module* listener, int x, int y, int hw, int hh)
		: PhysicsEntity(physics->CreateRectangleSensor(x, y, hw, hh))
	{
		body->listener = listener;
	}
	void Update() override {}

	bool isCheckpoint = false;
};

class collisions : public PhysicsEntity {
public:
	template <int N>
	collisions(ModulePhysics* physics, const int(&points)[N], bool loop = true)
		: PhysicsEntity(loop ? physics->CreateChain(0, 0, points, N) : physics->CreateOpenChain(0, 0, points, N))
	{
	}

	// Las paredes estan dibujadas en Map_race.png
	void Update() override {}
};

static const int walls_ext[] = {
	1033, 420,
	966, 458,
	926, 518,
	907, 641,
	269, 1920,
	647, 2688,
	267, 3456,
	265, 4625,
	309, 4711,
	392, 4724,
	2434, 4729,
	3450, 4216,
	3537, 4203,
	3634, 4146,
	3682, 4077,
	3700, 3969,
	3704, 2561,
	3188, 1529,
	3976, 1525,
	3978, 1920,
	3984, 1984,
	4009, 2049,
	4099, 2143,
	4227, 2168,
	4490, 2169,
	4498, 2564,
	5007, 3592,
	5000, 4735,
	5003, 4777,
	5040, 4827,
	5102, 4858,
	7298, 4857,
	7394, 4824,
	7417, 4730,
	7413, 3070,
	7028, 2302,
	7419, 1524,
	7408, 692,
	7404, 555,
	7354, 466,
	7239, 401,
	7115, 395,
	1174, 393,
};

static const int wall_int[] = {
	//Te he pillado cariño 67 :(
	// 67, 67, // HACK: No le hagais caso, es para que no pete el programa
	1283, 889,
	6923, 889,
	6922, 1532,
	6535, 2307,
	6922, 3073,
	6921, 4359,
	5495, 4359,
	5495, 3583,
	4983, 2559,
	4980, 1900,
	4943, 1763,
	4835, 1694,
	4474, 1671,
	4471, 1283,
	4454, 1174,
	4405, 1089,
	4283, 1039,
	4205, 1035,
	2943, 1031,
	2835, 1055,
	2745, 1117,
	2702, 1226,
	2698, 1282,
	2699, 1538,
	3210, 2563,
	3211, 3845,
	2428, 4232,
	760, 4230,
	760, 3458,
	1141, 2689,
	757, 1919,
};

ModuleGame::ModuleGame(Application* app, bool start_enabled) 
	: Module(app, start_enabled)
{
}

// Load assets.
bool ModuleGame::Start()
{
	LOG("Loading assets...");
	p10 = LoadTexture("Assets/penguin_kirby.png");
	p1 = LoadTexture("Assets/penguin.png");
	p2 = LoadTexture("Assets/penguin_yellow.png");
	p3 = LoadTexture("Assets/penguin_blue.png");
	p4 = LoadTexture("Assets/penguin_xmas.png");
	p5 = LoadTexture("Assets/penguin_orange.png");
	p6 = LoadTexture("Assets/penguin_purple.png");
	p7 = LoadTexture("Assets/holly_penguin.png");
	p8 = LoadTexture("Assets/penguin_gay.png");
	p9 = LoadTexture("Assets/penguin_lesbian.png");

	ap0 = App->audio->LoadFx("Assets/Audios/poiokirby.wav");
	ap1 = App->audio->LoadFx("Assets/Audios/sexy.wav");
	ap2 = App->audio->LoadFx("Assets/Audios/noot.wav");
	ap3 = App->audio->LoadFx("Assets/Audios/shiny.wav");
	ap4 = App->audio->LoadFx("Assets/Audios/xmas.wav");
	ap5 = App->audio->LoadFx("Assets/Audios/orange.wav");
	ap6 = App->audio->LoadFx("Assets/Audios/purple.wav");
	ap7 = App->audio->LoadFx("Assets/Audios/holly.wav");
	ap8 = App->audio->LoadFx("Assets/Audios/gay.wav");
	ap9 = App->audio->LoadFx("Assets/Audios/lesbian.wav");
	aturbo = App->audio->LoadFx("Assets/Audios/turbo.mp3");
	aacelerar = App->audio->LoadFx("Assets/Audios/acelerar.mp3");
	abrake = App->audio->LoadFx("Assets/Audios/brake.mp3");

	// background
	background = LoadTexture("Assets/Map_race.png");
	App->renderer->SetBackgroundColor({ 39, 174, 96, 255 });
	App->renderer->zoom = 0.67f;

	// player
	player = new Vehicle(this, App->physics, App->audio, 3392, 577, -90 * DEGTORAD, p2, ap2);
	player->turboFx = aturbo;
	player->accelFx = aacelerar;
	player->brakeFx = abrake;
	entities.push_back(player);
	CamUpdate();

	// Carga de las colisiones del mapa
	entities.push_back(new collisions(App->physics, walls_ext));
	entities.push_back(new collisions(App->physics, wall_int));

	// lap sensor
	LapSensor* finishLine = new LapSensor(App->physics, this, 3265, 640, 26, 256);
	entities.push_back(finishLine);

	LapSensor* checkPoint = new LapSensor(App->physics, this, 3260, 1024, 26, 256);
	checkPoint->isCheckpoint = true;
	entities.push_back(checkPoint);

	// start countdown
	startCountdown = 6.0f;

	return true;
}

// Unload assets.
bool ModuleGame::CleanUp()
{
	LOG("Unloading scene...");
	UnloadTexture(background);
	UnloadTexture(p1);
	UnloadTexture(p2);
	UnloadTexture(p3);
	UnloadTexture(p4);
	UnloadTexture(p5);
	UnloadTexture(p6);
	UnloadTexture(p7);
	UnloadTexture(p8);
	UnloadTexture(p9);
	UnloadTexture(p10);
	return true;
}

// Update.
update_status ModuleGame::Update()
{
	float dt = GetFrameTime();
	App->renderer->Draw(background, 0, 0);

	// Run lap timer
	if (startCountdown < 1.0f) lapTime += dt;

	// Update & deletion
	for (PhysicsEntity* entity : entities)
	{
		if (entity->markedForDeletion)
		{
			DestroyEntity(entity);
			continue;
		}
		entity->Update();
	}

	// Update HUD -- I hate this :))
	App->renderer->startCountdown = startCountdown;
	App->renderer->lapTime = lapTime;
	App->renderer->bestTime = bestTime;
	App->renderer->lastTime = lastTime;
	App->renderer->turbo = player->turboTimer > 0.0 ? player->turboTimer / 1.0f : 1.0f - player->turboCDtimer / 5.0f;

	// Update camera
	CamUpdate();

	// Starting countdown
	if (startCountdown > 0.0f)
	{
		startCountdown -= dt;
		if (startCountdown >= 1.0f) return UPDATE_CONTINUE;
	}

	// Car input
	if (IsKeyDown(KEY_UP))
	{
		player->throttle = 1.0f;
	}
	else if (IsKeyDown(KEY_DOWN))
	{
		player->throttle = -1.0f;
	}
	else
	{
		player->throttle = 0.0f;
	}

	if (IsKeyDown(KEY_LEFT))
	{
		player->steering = -1.0f;
	}
	else if (IsKeyDown(KEY_RIGHT))
	{
		player->steering = 1.0f;
	}
	else
	{
		player->steering = 0.0f;
	}

	player->handbrake = IsKeyDown(KEY_LEFT_SHIFT);

	if (IsKeyDown(KEY_UP) && IsKeyPressed(KEY_SPACE)) player->Turbo();

	for (auto const& pair : skins)
	{
		if (IsKeyPressed(pair.first))
		{
			player->texture = pair.second;
			App->audio->PlayFx(audio.at(pair.first));
		}
	}

	return UPDATE_CONTINUE;
}

void ModuleGame::CamUpdate()
{
	auto& cam = App->renderer->camera;
	b2Vec2 p = player->body->body->GetPosition();
	cam.x = METERS_TO_PIXELS(p.x);
	cam.y = METERS_TO_PIXELS(p.y);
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

void ModuleGame::OnCollision(PhysBody* bodyA, PhysBody* bodyB)
{
	if (LapSensor* lapSensor = dynamic_cast<LapSensor*>(bodyB->owner))
	{
		if (lapSensor->isCheckpoint)
		{
			canDoLap = true;
			return;
		}
		if (!canDoLap) return;
		if (bestTime <= 0 || lapTime < bestTime) bestTime = lapTime;
		lastTime = lapTime;
		lapTime = 0.0f;
		canDoLap = false;
	}
}