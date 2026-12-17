#include "Globals.h"
#include "Application.h"
#include "ModuleWindow.h"
#include "ModuleRender.h"
#include "ModulePhysics.h"
#include <math.h>
#include <string>

ModuleRender::ModuleRender(Application* app, bool start_enabled) : Module(app, start_enabled)
{
    background = RAYWHITE;
}

// Destructor
ModuleRender::~ModuleRender()
{}

// Called before render is available
bool ModuleRender::Init()
{
	LOG("Creating Renderer context");
	
    int width = App->window->GetWidth();
    int height = App->window->GetHeight();
	
    target = LoadRenderTexture(width, height);
    targetSrc = Rectangle{ 0, 0, (float)width, -(float)height };

	return true;
}

// PreUpdate: clear buffer
update_status ModuleRender::PreUpdate()
{
	// NOTE: Draw the game into the render target so we can scale it properly later!
	BeginTextureMode(target);
	ClearBackground(background);

	Camera2D cam2d = {};
	cam2d.offset = { App->window->GetWidth() / 2.0f, App->window->GetHeight() / 2.0f };
	cam2d.target = { camera.x, camera.y };
	cam2d.rotation = 0.0f;
	cam2d.zoom = zoom;

	BeginMode2D(cam2d);

	return UPDATE_CONTINUE;
}

// Update: debug camera
update_status ModuleRender::Update()
{
	return UPDATE_CONTINUE;
}

// PostUpdate present buffer to screen
update_status ModuleRender::PostUpdate()
{
	// world was rendered, end camera
	EndMode2D();

	// HUD
	// HACK: NOT ENOUGH TIME FOR A CLEANER IMPLEMENTATION -- SUE ME
	Font font = GetFontDefault();
	int fontSize = font.baseSize * 2;
	int smallFontSize = font.baseSize;

	// Time HUD
	int lastTimeMin = lastTime / 60;
	int lapTimeMin = lapTime / 60;
	int bestTimeMin = bestTime / 60;
	const char* lastTimeStr = TextFormat("LAST TIME: %d:%04.1f", lastTimeMin, lastTime - lastTimeMin * 60.0f);
	const char* lapTimeStr = TextFormat("LAP TIME:   %d:%04.1f", lapTimeMin, lapTime - lapTimeMin * 60.0f);
	const char* bestTimeStr = TextFormat("BEST TIME: %d:%04.1f", bestTimeMin, bestTime - bestTimeMin * 60.0f);

	DrawText(lapTimeStr, 11, 11, font, fontSize, 4, BLACK);
	DrawText(lapTimeStr, 10, 10, font, fontSize, 4, WHITE);

	DrawText(bestTimeStr, 11, 33, font, fontSize, 4, BLACK);
	DrawText(bestTimeStr, 10, 32, font, fontSize, 4, GOLD);

	DrawText(lastTimeStr, 11, 56, font, smallFontSize, 2, BLACK);
	DrawText(lastTimeStr, 10, 55, font, smallFontSize, 2, RAYWHITE);

	// Turbo HUD
	DrawText("NITRO", 11, 480 - 29, font, fontSize, 4, BLACK);
	DrawText("NITRO", 10, 480 - 30, font, fontSize, 4, RED);
	DrawRectangle(95, 480 - 27, 150, 15, BLACK);
	DrawRectangle(94, 480 - 28, 150, 15, DARKGRAY);
	DrawRectangle(94, 480 - 28, 150 * turbo, 15, RED);

	// Countdown
	if (startCountdown > 0.0f)
	{
		DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Color{ 0, 0, 0, (unsigned char)(128.0f * std::min(startCountdown, 1.0f))});
		if (startCountdown < 1.0f)
		{
			DrawText("¡YA!", 284, 120, font, smallFontSize * 4, 4, GREEN);
		}
		else if (startCountdown < 4.0f)
		{
			DrawText(TextFormat("%d", (int)ceil(startCountdown) - 1), 310, 120, font, smallFontSize * 4, 4, WHITE);
		}
	}

	// draw FPS counter on top of everything
	if (App->physics->debug) DrawFPS(10, 70);

	// game has rendered -- end texture mode
	EndTextureMode();

	// scale viewport
	int targetW = App->window->GetWidth();
	int targetH = App->window->GetHeight();
	short scnW = GetScreenWidth();
	short scnH = GetScreenHeight();
	scale = (scnW < scnH) ? scnW / targetW : scnH / targetH;
	targetDest.width = targetW * scale;
	targetDest.height = targetH * scale;
	targetDest.x = scnW / 2 - targetDest.width / 2;
	targetDest.y = scnH / 2 - targetDest.height / 2;

	// render viewport
	BeginDrawing();
	ClearBackground(BLACK);
	DrawTexturePro(target.texture, targetSrc, targetDest, targetPos, 0.0f, WHITE);
	EndDrawing();

	return UPDATE_CONTINUE;
}

// Called before quitting
bool ModuleRender::CleanUp()
{
	UnloadRenderTexture(target); // cleanup render target
	return true;
}

void ModuleRender::SetBackgroundColor(Color color)
{
	background = color;
}

// Draw to screen
bool ModuleRender::Draw(Texture2D texture, int x, int y, const Rectangle* section, double angle, int pivot_x, int pivot_y) const
{
	bool ret = true;

	float scale = 1.0f;
    Vector2 position = { (float)x, (float)y };
    Rectangle rect = { 0.f, 0.f, (float)texture.width, (float)texture.height };

    if (section != NULL) rect = *section;

    position.x = (float)(x-pivot_x) * scale;
    position.y = (float)(y-pivot_y) * scale;

	rect.width *= scale;
	rect.height *= scale;

    DrawTextureRec(texture, rect, position, WHITE);

	return ret;
}

bool ModuleRender::DrawText(const char * text, int x, int y, Font font, int fontSize, int spacing, Color tint) const
{
    bool ret = true;

    Vector2 position = { (float)x, (float)y };

    DrawTextEx(font, text, position, (float)fontSize, (float)spacing, tint);

    return ret;
}

Vector2 ModuleRender::GetMousePosition() {
	short scale = App->renderer->scale;
	Rectangle& targetDest = App->renderer->targetDest;
	return Vector2{ std::min(std::max((GetMouseX() - targetDest.x) / scale, 0.0f), (float)GetScreenWidth()), std::min(std::max((GetMouseY() - targetDest.y) / scale, 0.0f), (float)GetScreenHeight()) };

}