// The one slow wireframe city behind the text (docs/asset-bible.md): a 7x7 grid of building outlines
// in DIM at 45%, projected on the CPU and drawn as citro2d lines on the GPU. It orbits at 1 degree a
// second when the line is quiet, and holds still while text prints (resumes 2 s after the last byte).
#include "city.h"
#include <math.h>
#include "palette.h"

#define N 7
static float hgt[N][N];
static float angle;   // degrees

void city_init(void) {
	unsigned s = 0x6b1b5;   // fixed seed: the same skyline every time
	for (int i = 0; i < N; i++)
		for (int j = 0; j < N; j++) {
			s = s * 1103515245u + 12345u;
			hgt[i][j] = 3 + (s >> 16) % 16;
		}
}

void city_step(float dt) { angle += dt; if (angle >= 360) angle -= 360; }

typedef struct { float x, y, d; bool ok; } P2;

static P2 proj(float x, float y, float z) {
	float a = angle * (float)M_PI / 180.0f;
	float cx = sinf(a) * 30, cz = cosf(a) * 30, cy = 9;   // camera: height 9, 30 units out
	float dx = x - cx, dy = y - cy, dz = z - cz;
	// yaw toward the center, then pitch -12 degrees
	float yaw = atan2f(-cx, -cz);
	float rx = dx * cosf(yaw) - dz * sinf(yaw), rz = dx * sinf(yaw) + dz * cosf(yaw);
	float p = -12 * (float)M_PI / 180.0f;
	float ry = dy * cosf(p) - rz * sinf(p);
	rz = dy * sinf(p) + rz * cosf(p);
	P2 o = { 0, 0, sqrtf(dx * dx + dy * dy + dz * dz), rz > 0.5f };
	if (!o.ok) return o;
	float f = 120.0f / tanf(30 * (float)M_PI / 180.0f);   // FOV 60 over 240 px
	o.x = 200 + rx / rz * f;
	o.y = 120 - ry / rz * f;
	return o;
}

static void line3(float x0, float y0, float z0, float x1, float y1, float z1, float alpha) {
	P2 a = proj(x0, y0, z0), b = proj(x1, y1, z1);
	if (!a.ok || !b.ok) return;
	float d = (a.d + b.d) / 2, fog = 1.0f - d / 70.0f;
	if (fog <= 0) return;
	u8 al = (u8)(255 * alpha * fog);
	u32 c = C2D_Color32(0x2e, 0x5a, 0x36, al);
	C2D_DrawLine(a.x, a.y, c, b.x, b.y, c, 1.0f, 0.1f);
}

void city_draw(void) {
	const float pitch = 6, half = (N * pitch) / 2;
	for (float g = -half; g <= half + 0.01f; g += 6) {   // ground grid at 40% of the city's alpha
		line3(g, 0, -half, g, 0, half, 0.45f * 0.4f);
		line3(-half, 0, g, half, 0, g, 0.45f * 0.4f);
	}
	for (int i = 0; i < N; i++)
		for (int j = 0; j < N; j++) {
			float x0 = -half + i * pitch + 1, z0 = -half + j * pitch + 1, x1 = x0 + 4, z1 = z0 + 4, h = hgt[i][j];
			float xs[4] = { x0, x1, x1, x0 }, zs[4] = { z0, z0, z1, z1 };
			for (int k = 0; k < 4; k++) {
				line3(xs[k], 0, zs[k], xs[k], h, zs[k], 0.45f);
				line3(xs[k], h, zs[k], xs[(k + 1) % 4], h, zs[(k + 1) % 4], 0.45f);
			}
		}
}
