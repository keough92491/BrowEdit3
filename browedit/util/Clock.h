#pragma once
extern "C" double glfwGetTime(void);	// from GLFW (declared here so this header can go anywhere)

// Animation clock: the real time, or a fixed value while a video is being exported (so effects, water and model animations
// advance with the video time instead of with how fast the frames are rendered)
namespace util
{
	inline double videoClock = -1.0;
	inline double clockOffset = 0.0;		// keeps the clock continuous after a video export
	inline double clockNow() { return videoClock >= 0.0 ? videoClock : glfwGetTime() + clockOffset; }
}
