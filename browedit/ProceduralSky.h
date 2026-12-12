#pragma once
#include <glm/glm.hpp>

// Procedural skies for cinematic mode and videos: gradient, sun / moon, stars, haze and moving clouds, drawn behind the map.
// The clouds move with the animation clock, so they also move in recorded videos.
namespace sky
{
	struct Settings
	{
		bool enabled = false;
		int preset = 0;
		float cloudAmount = 1.0f;		// multiplies the preset's cloud cover
		float cloudSpeed = 1.0f;
		float brightness = 1.0f;
		float haze = 1.0f;				// multiplies the preset's haze
		float rotation = 0.0f;			// turns the sun / moon around the horizon (degrees)
	};
	Settings& settings();
	void load();
	void save();
	// drawn first, before the map: viewProj has the camera rotation only (no translation)
	void draw(const glm::mat4& viewProj, float time);
	// the settings window with a live preview (the sky is also shown in the main view while it is enabled)
	void showWindow(bool* open);
}
