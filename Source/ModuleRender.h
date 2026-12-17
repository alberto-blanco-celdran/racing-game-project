#pragma once
#include "Module.h"
#include "Globals.h"

#include <limits.h>

class ModuleRender : public Module
{
private:
	Color background;

protected:
	RenderTexture2D target;
	Rectangle targetSrc;
	Vector2 targetPos = Vector2{ 0 };

public:
	void FastestTime(float dt);
	ModuleRender(Application* app, bool start_enabled = true);
	~ModuleRender();

	bool Init();
	update_status PreUpdate();
	update_status Update();
	update_status PostUpdate();
	bool CleanUp();

    void SetBackgroundColor(Color color);
	bool Draw(Texture2D texture, int x, int y, const Rectangle* section = NULL, double angle = 0, int pivot_x = 0, int pivot_y = 0) const;
    bool DrawText(const char* text, int x, int y, Font font, int fontSize, int spacing, Color tint) const;
	Vector2 GetMousePosition();

    Rectangle camera;
	float zoom = 1.0f;
	short scale;
	Rectangle targetDest = Rectangle{ 0 };

	// HUD
	float lapTime = 0;
	float bestTime = 0;
	float lastTime = 0;
	float turbo = 1;
	float startCountdown = 0;
};