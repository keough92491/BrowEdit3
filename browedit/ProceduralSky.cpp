#include <glad/gl.h>
#include "ProceduralSky.h"
#include <browedit/gl/FBO.h>
#include <browedit/util/Clock.h>
#include <imgui.h>
#include <json.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <fstream>
#include <iostream>
#include <memory>

namespace sky
{
	Settings& settings() { static Settings s; return s; }

	namespace
	{
		struct Preset
		{
			const char* name;
			glm::vec3 zenith, horizon, ground;
			float sunElev, sunAz; glm::vec3 sunColor; float sunSize, sunGlow;		// sunGlow 0 = no sun
			float moonElev, moonAz; glm::vec3 moonColor; float moonSize;		// moonSize 0 = no moon
			float stars;
			float cover, speed, opacity; glm::vec3 cloudLight, cloudDark;
			float haze; glm::vec3 hazeColor;
		};

		const Preset presets[] = {
			{ "Day", { 0.18f, 0.42f, 0.82f }, { 0.62f, 0.78f, 0.95f }, { 0.45f, 0.55f, 0.50f }, 50, 140, { 1.0f, 0.95f, 0.8f }, 0.030f, 1.0f, 0, 0, { 1, 1, 1 }, 0, 0.0f,
			  0.45f, 1.0f, 0.95f, { 1.0f, 1.0f, 1.0f }, { 0.62f, 0.68f, 0.78f }, 0.15f, { 0.75f, 0.85f, 0.95f } },
			{ "Summer", { 0.08f, 0.35f, 0.90f }, { 0.45f, 0.72f, 1.0f }, { 0.40f, 0.55f, 0.45f }, 65, 150, { 1.0f, 0.96f, 0.82f }, 0.035f, 1.2f, 0, 0, { 1, 1, 1 }, 0, 0.0f,
			  0.35f, 1.0f, 0.95f, { 1.0f, 1.0f, 1.0f }, { 0.70f, 0.78f, 0.90f }, 0.08f, { 0.70f, 0.85f, 1.0f } },
			{ "Winter", { 0.45f, 0.58f, 0.72f }, { 0.82f, 0.88f, 0.93f }, { 0.70f, 0.75f, 0.80f }, 18, 160, { 1.0f, 0.92f, 0.85f }, 0.025f, 0.6f, 0, 0, { 1, 1, 1 }, 0, 0.0f,
			  0.75f, 0.8f, 0.9f, { 0.95f, 0.97f, 1.0f }, { 0.62f, 0.68f, 0.75f }, 0.35f, { 0.85f, 0.90f, 0.95f } },
			{ "Sunrise", { 0.25f, 0.35f, 0.60f }, { 1.0f, 0.60f, 0.40f }, { 0.40f, 0.30f, 0.30f }, 6, 90, { 1.0f, 0.70f, 0.40f }, 0.045f, 1.6f, 0, 0, { 1, 1, 1 }, 0, 0.0f,
			  0.40f, 0.9f, 0.95f, { 1.0f, 0.80f, 0.65f }, { 0.45f, 0.40f, 0.55f }, 0.25f, { 1.0f, 0.75f, 0.55f } },
			{ "Sunset", { 0.18f, 0.15f, 0.40f }, { 1.0f, 0.45f, 0.20f }, { 0.30f, 0.20f, 0.25f }, 4, 270, { 1.0f, 0.50f, 0.25f }, 0.050f, 1.8f, 0, 0, { 1, 1, 1 }, 0, 0.0f,
			  0.50f, 0.9f, 0.95f, { 1.0f, 0.65f, 0.50f }, { 0.35f, 0.25f, 0.40f }, 0.30f, { 1.0f, 0.55f, 0.30f } },
			{ "Hazy", { 0.55f, 0.65f, 0.75f }, { 0.85f, 0.85f, 0.82f }, { 0.60f, 0.60f, 0.58f }, 40, 140, { 1.0f, 0.95f, 0.85f }, 0.030f, 0.5f, 0, 0, { 1, 1, 1 }, 0, 0.0f,
			  0.30f, 0.6f, 0.7f, { 1.0f, 1.0f, 0.97f }, { 0.75f, 0.77f, 0.80f }, 0.75f, { 0.88f, 0.88f, 0.85f } },
			{ "Desert", { 0.25f, 0.50f, 0.85f }, { 0.98f, 0.85f, 0.62f }, { 0.75f, 0.60f, 0.40f }, 62, 130, { 1.0f, 0.93f, 0.75f }, 0.035f, 1.3f, 0, 0, { 1, 1, 1 }, 0, 0.0f,
			  0.12f, 1.3f, 0.8f, { 1.0f, 0.97f, 0.90f }, { 0.85f, 0.80f, 0.75f }, 0.45f, { 0.95f, 0.80f, 0.55f } },
			{ "Night", { 0.01f, 0.02f, 0.08f }, { 0.06f, 0.10f, 0.22f }, { 0.02f, 0.03f, 0.06f }, 0, 0, { 1, 1, 1 }, 0.0f, 0.0f, 40, 200, { 0.85f, 0.90f, 1.0f }, 0.035f, 1.0f,
			  0.30f, 0.8f, 0.8f, { 0.25f, 0.30f, 0.45f }, { 0.05f, 0.07f, 0.14f }, 0.20f, { 0.08f, 0.12f, 0.25f } },
			{ "Star night", { 0.0f, 0.005f, 0.04f }, { 0.03f, 0.06f, 0.15f }, { 0.01f, 0.02f, 0.05f }, 0, 0, { 1, 1, 1 }, 0.0f, 0.0f, 25, 160, { 0.80f, 0.85f, 1.0f }, 0.020f, 2.2f,
			  0.0f, 0.8f, 0.8f, { 0.25f, 0.30f, 0.45f }, { 0.05f, 0.07f, 0.14f }, 0.10f, { 0.04f, 0.08f, 0.2f } },
			{ "Red night", { 0.10f, 0.0f, 0.02f }, { 0.45f, 0.05f, 0.08f }, { 0.08f, 0.0f, 0.02f }, 0, 0, { 1, 1, 1 }, 0.0f, 0.0f, 30, 120, { 1.0f, 0.30f, 0.25f }, 0.050f, 0.8f,
			  0.45f, 1.0f, 0.9f, { 0.55f, 0.12f, 0.14f }, { 0.12f, 0.02f, 0.05f }, 0.35f, { 0.50f, 0.06f, 0.10f } },
			{ "Rainy", { 0.28f, 0.31f, 0.36f }, { 0.50f, 0.54f, 0.58f }, { 0.30f, 0.32f, 0.35f }, 30, 140, { 0.8f, 0.82f, 0.85f }, 0.020f, 0.15f, 0, 0, { 1, 1, 1 }, 0, 0.0f,
			  0.92f, 1.6f, 1.0f, { 0.62f, 0.65f, 0.70f }, { 0.22f, 0.24f, 0.28f }, 0.50f, { 0.55f, 0.58f, 0.62f } },
		};
		const int presetCount = (int)(sizeof(presets) / sizeof(presets[0]));

		const char* vsSrc = R"(#version 130
out vec2 ndc;
void main() { ndc = gl_Vertex.xy; gl_Position = vec4(gl_Vertex.xy, 1.0, 1.0); }
)";
		const char* fsSrc = R"(#version 130
in vec2 ndc;
out vec4 fragColor;
uniform mat4 invVP;
uniform float uTime;
uniform vec3 uZenith, uHorizon, uGround;
uniform vec3 uSunDir, uSunColor; uniform float uSunSize, uSunGlow;
uniform vec3 uMoonDir, uMoonColor; uniform float uMoonSize;
uniform float uStars;
uniform float uCover, uSpeed, uCloudOpacity; uniform vec3 uCloudLight, uCloudDark;
uniform float uHaze; uniform vec3 uHazeColor;
uniform float uBright;

float hash(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
float noise(vec2 p)
{
	vec2 i = floor(p), f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}
float fbm(vec2 p)
{
	float v = 0.0, a = 0.5;
	for (int i = 0; i < 5; i++) { v += a * noise(p); p = p * 2.03 + vec2(17.1, 9.7); a *= 0.5; }
	return v;
}
float hash3(vec3 p) { p = fract(p * 0.3183099 + vec3(0.1, 0.2, 0.3)); p *= 17.0; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }

void main()
{
	vec4 w = invVP * vec4(ndc, 1.0, 1.0);
	vec3 d = normalize(w.xyz / w.w);
	float h = d.y;
	vec3 col = mix(uHorizon, uZenith, pow(clamp(h, 0.0, 1.0), 0.55));
	if (h < 0.0) col = mix(uHorizon, uGround, smoothstep(0.0, -0.35, h));

	float sd = max(dot(d, uSunDir), 0.0);
	col += uSunColor * (pow(sd, 6.0) * 0.25 + pow(sd, 64.0) * 0.45) * uSunGlow;
	if (uSunGlow > 0.0)
		col = mix(col, uSunColor * 1.8, smoothstep(cos(uSunSize), cos(uSunSize * 0.8), dot(d, uSunDir)));

	if (uStars > 0.0 && h > -0.02)
	{
		vec3 p = d * 170.0;
		vec3 ip = floor(p);
		float r = hash3(ip);
		float thr = 1.0 - uStars * 0.018;
		if (r > thr)
		{
			float s = smoothstep(0.38, 0.0, length(fract(p) - 0.5));
			float tw = 0.65 + 0.35 * sin(uTime * 2.5 + r * 200.0);
			col += vec3(1.0, 0.96, 0.9) * s * tw * (0.5 + 0.5 * (r - thr) / (1.0 - thr)) * smoothstep(0.0, 0.2, h);
		}
	}
	if (uMoonSize > 0.0)
	{
		float md = dot(d, uMoonDir);
		col += uMoonColor * pow(max(md, 0.0), 40.0) * 0.25;
		col = mix(col, uMoonColor, smoothstep(cos(uMoonSize), cos(uMoonSize * 0.85), md));
	}

	if (h > 0.0 && uCover > 0.001)
	{
		float k = 1.0 / (h * 0.85 + 0.1);
		vec2 uv = d.xz * k * 0.9 + vec2(uTime * uSpeed * 0.012, uTime * uSpeed * 0.004);
		float n = fbm(uv);
		float c = smoothstep(1.0 - uCover, 1.0 - uCover + 0.28, n);
		float n2 = fbm(uv + uSunDir.xz * 0.12);
		float lit = clamp(0.55 + (n - n2) * 3.0, 0.0, 1.0);
		vec3 cc = mix(uCloudDark, uCloudLight, lit);
		col = mix(col, cc, c * uCloudOpacity * smoothstep(0.0, 0.22, h));
	}

	col = mix(col, uHazeColor, clamp(uHaze, 0.0, 1.0) * exp(-abs(h) * 5.0));
	fragColor = vec4(col * uBright, 1.0);
}
)";

		GLuint program = 0;
		bool programFailed = false;

		GLuint compile(GLenum type, const char* src)
		{
			GLuint s = glCreateShader(type);
			glShaderSource(s, 1, &src, nullptr);
			glCompileShader(s);
			GLint ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
			if (!ok) { char log[2048]; glGetShaderInfoLog(s, sizeof(log), nullptr, log); std::cerr << "Sky shader error: " << log << std::endl; glDeleteShader(s); return 0; }
			return s;
		}

		bool ensureProgram()
		{
			if (program) return true;
			if (programFailed) return false;
			GLuint vs = compile(GL_VERTEX_SHADER, vsSrc), fs = compile(GL_FRAGMENT_SHADER, fsSrc);
			if (!vs || !fs) { programFailed = true; return false; }
			program = glCreateProgram();
			glAttachShader(program, vs); glAttachShader(program, fs);
			glLinkProgram(program);
			GLint ok = 0; glGetProgramiv(program, GL_LINK_STATUS, &ok);
			if (!ok) { char log[2048]; glGetProgramInfoLog(program, sizeof(log), nullptr, log); std::cerr << "Sky program error: " << log << std::endl; glDeleteProgram(program); program = 0; programFailed = true; return false; }
			return true;
		}

		glm::vec3 dirOf(float elevDeg, float azDeg)
		{
			float e = glm::radians(elevDeg), a = glm::radians(azDeg);
			return glm::vec3(std::cos(e) * std::sin(a), std::sin(e), std::cos(e) * std::cos(a));
		}

		void drawQuad(const glm::mat4& viewProj, float time)
		{
			auto& s = settings();
			const Preset& p = presets[glm::clamp(s.preset, 0, presetCount - 1)];
			GLint prevProgram = 0; glGetIntegerv(GL_CURRENT_PROGRAM, &prevProgram);
			glUseProgram(program);
			auto U = [&](const char* n) { return glGetUniformLocation(program, n); };
			glUniformMatrix4fv(U("invVP"), 1, GL_FALSE, glm::value_ptr(glm::inverse(viewProj)));
			glUniform1f(U("uTime"), time);
			glUniform3fv(U("uZenith"), 1, glm::value_ptr(p.zenith)); glUniform3fv(U("uHorizon"), 1, glm::value_ptr(p.horizon)); glUniform3fv(U("uGround"), 1, glm::value_ptr(p.ground));
			glm::vec3 sunDir = dirOf(p.sunElev, p.sunAz + s.rotation), moonDir = dirOf(p.moonElev, p.moonAz + s.rotation);
			glUniform3fv(U("uSunDir"), 1, glm::value_ptr(sunDir)); glUniform3fv(U("uSunColor"), 1, glm::value_ptr(p.sunColor));
			glUniform1f(U("uSunSize"), p.sunSize); glUniform1f(U("uSunGlow"), p.sunGlow);
			glUniform3fv(U("uMoonDir"), 1, glm::value_ptr(moonDir)); glUniform3fv(U("uMoonColor"), 1, glm::value_ptr(p.moonColor)); glUniform1f(U("uMoonSize"), p.moonSize);
			glUniform1f(U("uStars"), p.stars);
			glUniform1f(U("uCover"), glm::clamp(p.cover * s.cloudAmount, 0.0f, 1.0f)); glUniform1f(U("uSpeed"), p.speed * s.cloudSpeed); glUniform1f(U("uCloudOpacity"), p.opacity);
			glUniform3fv(U("uCloudLight"), 1, glm::value_ptr(p.cloudLight)); glUniform3fv(U("uCloudDark"), 1, glm::value_ptr(p.cloudDark));
			glUniform1f(U("uHaze"), p.haze * s.haze); glUniform3fv(U("uHazeColor"), 1, glm::value_ptr(p.hazeColor));
			glUniform1f(U("uBright"), s.brightness);

			GLboolean depthTest = glIsEnabled(GL_DEPTH_TEST), blend = glIsEnabled(GL_BLEND), cull = glIsEnabled(GL_CULL_FACE);
			glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glDisable(GL_BLEND); glDisable(GL_CULL_FACE);
			glBindBuffer(GL_ARRAY_BUFFER, 0);
			glBegin(GL_QUADS);
			glVertex2f(-1, -1); glVertex2f(1, -1); glVertex2f(1, 1); glVertex2f(-1, 1);
			glEnd();
			glDepthMask(GL_TRUE);
			if (depthTest) glEnable(GL_DEPTH_TEST);
			if (blend) glEnable(GL_BLEND);
			if (cull) glEnable(GL_CULL_FACE);
			glUseProgram(prevProgram);
		}

		std::unique_ptr<gl::FBO> previewFbo;
		const int previewW = 448, previewH = 252;
	}

	void draw(const glm::mat4& viewProj, float time)
	{
		if (!ensureProgram()) return;
		drawQuad(viewProj, time);
	}

	void save()
	{
		auto& s = settings();
		nlohmann::json j;
		j["enabled"] = s.enabled; j["preset"] = s.preset; j["cloudAmount"] = s.cloudAmount; j["cloudSpeed"] = s.cloudSpeed; j["brightness"] = s.brightness; j["haze"] = s.haze; j["rotation"] = s.rotation;
		std::ofstream out("sky_settings.json");
		if (out.is_open()) out << j.dump(1);
	}

	void load()
	{
		static bool loaded = false;
		if (loaded) return;
		loaded = true;
		try
		{
			std::ifstream in("sky_settings.json");
			if (!in.is_open()) return;
			nlohmann::json j; in >> j;
			auto& s = settings();
			s.enabled = j.value("enabled", s.enabled); s.preset = j.value("preset", s.preset); s.cloudAmount = j.value("cloudAmount", s.cloudAmount);
			s.cloudSpeed = j.value("cloudSpeed", s.cloudSpeed); s.brightness = j.value("brightness", s.brightness); s.haze = j.value("haze", s.haze); s.rotation = j.value("rotation", s.rotation);
		}
		catch (...) {}
	}

	void showWindow(bool* open)
	{
		load();
		auto& s = settings();
		ImGui::SetNextWindowSize(ImVec2(500, 560), ImGuiCond_FirstUseEver);
		if (!ImGui::Begin("Sky", open))
		{
			ImGui::End();
			return;
		}
		bool changed = false;
		changed |= ImGui::Checkbox("Use a procedural sky (replaces the skybox image, also in recorded videos)", &s.enabled);
		std::string names;
		for (int i = 0; i < presetCount; i++) { names += presets[i].name; names.push_back('\0'); }
		ImGui::SetNextItemWidth(260);
		changed |= ImGui::Combo("Sky", &s.preset, names.c_str());
		changed |= ImGui::SliderFloat("Cloud amount", &s.cloudAmount, 0.0f, 2.0f, "%.2f");
		changed |= ImGui::SliderFloat("Cloud speed", &s.cloudSpeed, 0.0f, 6.0f, "%.2f");
		changed |= ImGui::SliderFloat("Brightness", &s.brightness, 0.2f, 2.0f, "%.2f");
		changed |= ImGui::SliderFloat("Haze", &s.haze, 0.0f, 2.0f, "%.2f");
		changed |= ImGui::SliderFloat("Sun / moon direction", &s.rotation, -180.0f, 180.0f, "%.0f");
		if (ImGui::Button("Reset sliders")) { s.cloudAmount = s.cloudSpeed = s.brightness = s.haze = 1.0f; s.rotation = 0.0f; changed = true; }
		if (changed) save();

		// live preview: the same shader into a small texture, the view turns slowly so the sky and the clouds can be seen moving
		if (ensureProgram())
		{
			if (!previewFbo) previewFbo = std::make_unique<gl::FBO>(previewW, previewH, false, 1);
			GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
			previewFbo->bind();
			glViewport(0, 0, previewW, previewH);
			float t = (float)util::clockNow();
			glm::mat4 proj = glm::perspective(glm::radians(75.0f), previewW / (float)previewH, 0.1f, 100.0f);
			glm::mat4 view = glm::rotate(glm::mat4(1.0f), glm::radians(14.0f), glm::vec3(1, 0, 0));
			view = glm::rotate(view, glm::radians(std::fmod(t * 6.0f, 360.0f)), glm::vec3(0, 1, 0));
			drawQuad(proj * view, t);
			previewFbo->unbind();
			glViewport(vp[0], vp[1], vp[2], vp[3]);
			float w = ImGui::GetContentRegionAvail().x;
			ImGui::Image((ImTextureID)(intptr_t)previewFbo->texid[0], ImVec2(w, w * previewH / (float)previewW), ImVec2(0, 1), ImVec2(1, 0));
		}
		else
			ImGui::TextColored(ImVec4(1, 0.4f, 0.3f, 1), "The sky shader could not be compiled (see the console).");
		ImGui::TextDisabled("Preview of the sky itself. Turn it on above to see it behind the map and in recordings.");
		ImGui::End();
	}
}
