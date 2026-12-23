#include "Painting.h"

#include <cmath>
#include <algorithm>

namespace
{
    struct Col { float r, g, b; };

    inline Col mixc (Col a, Col b, float t) { return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t }; }
    inline Col mulc (Col a, float k) { return { a.r * k, a.g * k, a.b * k }; }
    inline float clamp01 (float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
    inline float smooth (float e0, float e1, float x) { const float t = clamp01 ((x - e0) / (e1 - e0)); return t * t * (3.0f - 2.0f * t); }

    // Palette
    const Col paper     { 250, 246, 234 };
    const Col deepTeal  { 14,  84,  98 };
    const Col turquoise { 40, 182, 176 };
    const Col seafoam   { 168, 232, 204 };
    const Col coral     { 242, 120, 88 };
    const Col gold      { 248, 200, 72 };
    const Col cream     { 253, 246, 226 };

    inline uint32_t hash (int x, int y, uint32_t seed)
    {
        uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u + seed * 2246822519u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return h ^ (h >> 16);
    }
    inline float rnd (int x, int y, uint32_t seed) { return (float) (hash (x, y, seed) & 0xffffff) / 16777215.0f; }

    float valueNoise (float x, float y, uint32_t seed)
    {
        const int xi = (int) std::floor (x), yi = (int) std::floor (y);
        const float xf = x - (float) xi, yf = y - (float) yi;
        const float u = xf * xf * (3.0f - 2.0f * xf), v = yf * yf * (3.0f - 2.0f * yf);
        const float a = rnd (xi, yi, seed), b = rnd (xi + 1, yi, seed), c = rnd (xi, yi + 1, seed), d = rnd (xi + 1, yi + 1, seed);
        return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
    }

    float fbm (float x, float y, uint32_t seed, int octaves = 5)
    {
        float sum = 0.0f, amp = 0.5f, norm = 0.0f;
        for (int o = 0; o < octaves; ++o)
        {
            sum += amp * valueNoise (x, y, seed + (uint32_t) o * 101u);
            norm += amp;
            const float nx = 1.6f * x + 1.2f * y, ny = -1.2f * x + 1.6f * y;   // rotate each octave
            x = nx; y = ny;
            amp *= 0.5f;
        }
        return sum / norm;
    }

    /** A transparent watercolor glaze: multiplies the colour underneath (like pigment over paper),
        with a darker rim where the pigment pooled as it dried. */
    inline Col glaze (Col under, Col pigment, float amount, float rim)
    {
        const Col tint = mixc ({ 255, 255, 255 }, pigment, clamp01 (amount));
        Col c { under.r * tint.r / 255.0f, under.g * tint.g / 255.0f, under.b * tint.b / 255.0f };
        return mulc (c, 1.0f - 0.2f * rim);
    }

    inline float rimOf (float field, float thr, float width) { const float d = (field - thr) / width; return std::exp (-d * d); }
}

void Painting::paintWatercolor (uint8_t* rgb, int W, int H)
{
    const float aspect = (float) W / (float) H;
    const Col skyTop { 120, 206, 200 };

    for (int py = 0; py < H; ++py)
    {
        for (int px = 0; px < W; ++px)
        {
            const float u = (float) px / (float) H, v = (float) py / (float) H;   // u runs 0..aspect
            const float un = u / aspect;

            // ---- Swirl: domain-warped coordinates for currents and brush texture
            const float sx = u * 1.8f, sy = v * 1.8f;
            const float qx = fbm (sx, sy, 11, 4), qy = fbm (sx + 5.2f, sy + 1.3f, 12, 4);
            const float wx = sx + 2.4f * qx, wy = sy + 2.4f * qy;
            const float swirl = fbm (wx * 1.3f, wy * 1.3f, 15, 4);
            const float wash = fbm (u * 5.0f + 3.0f * qx, v * 5.0f + 3.0f * qy, 16, 3);   // uneven pigment

            // ---- Horizon, painted with a wobbly brush
            const float horizon = 0.43f + 0.012f * std::sin (un * 9.0f) + 0.02f * (fbm (u * 4.0f, 3.0f, 17, 3) - 0.5f);
            const float sunX = 0.5f, sunY = 0.235f;
            const float dx = (un - sunX) * aspect, dy = (v - sunY);
            const float sunR = std::sqrt (dx * dx + dy * dy * 1.3f);

            Col c;
            if (v < horizon)
            {
                // Sunset sky: gold around the sun, coral toward the horizon, sea-glass turquoise above
                const float glow = std::exp (-sunR * sunR / 0.09f);
                const float low = smooth (0.05f, horizon, v);
                Col sky = mixc (skyTop, mixc (coral, gold, 0.35f), smooth (0.0f, 1.0f, 0.45f * low + 0.75f * glow + 0.15f * (wash - 0.5f)));
                sky = mixc (sky, gold, 0.85f * glow);
                sky = mixc (sky, cream, 0.55f * std::exp (-sunR * sunR / 0.012f));   // the bright sun core

                // Long coral cloud strokes
                const float cloud = fbm (u * 1.8f + 0.6f * qx, v * 11.0f, 18, 4);
                const float cm = smooth (0.64f, 0.67f, cloud) * smooth (0.06f, 0.16f, v) * (1.0f - 0.6f * glow);
                sky = mixc (sky, mixc (coral, Col { 214, 92, 96 }, 0.3f), 0.55f * cm);
                sky = mulc (sky, 1.0f - 0.12f * cm * rimOf (cloud, 0.655f, 0.01f));
                c = sky;
            }
            else
            {
                // Sea: turquoise at the horizon into deep ocean teal, stirred by the swirl
                const float t = clamp01 ((v - horizon) / (1.0f - horizon) * 0.95f + 0.55f * (swirl - 0.5f) + 0.08f * (wash - 0.5f));
                Col sea = t < 0.45f ? mixc (Col { 70, 196, 186 }, turquoise, smooth (0.0f, 0.45f, t))
                                    : mixc (turquoise, deepTeal, smooth (0.45f, 0.95f, t));
                // Pooled pigment rims along the currents
                sea = mulc (sea, 1.0f - 0.16f * rimOf (swirl, 0.56f, 0.012f) - 0.12f * rimOf (swirl, 0.42f, 0.012f));

                // Seafoam wave strokes following the currents
                const float flow = std::sin ((swirl * 6.0f + 0.5f * qx) * 6.2831853f);
                const float stroke = std::pow (std::max (0.0f, flow), 26.0f);
                const float bristle = 0.65f + 0.35f * valueNoise (u * 260.0f, v * 30.0f + 50.0f * qy, 34);
                const float strokeMask = smooth (0.42f, 0.6f, fbm (u * 2.5f, v * 2.5f, 33, 3));
                sea = mixc (sea, mixc (seafoam, cream, 0.35f), 0.8f * stroke * bristle * strokeMask);

                // Golden path of sunlight on the water under the sun
                const float path = std::exp (-(un - sunX) * (un - sunX) / (0.012f + 0.03f * (v - horizon)));
                const float ripple = std::sin ((v * 70.0f + 3.0f * swirl + 0.6f * std::sin (u * 14.0f)) * 3.14159f);
                const float broken = smooth (0.45f, 0.65f, valueNoise (u * 40.0f, v * 70.0f, 36));
                const float glint = std::pow (std::max (0.0f, ripple), 10.0f) * broken;
                sea = mixc (sea, mixc (gold, cream, 0.4f), clamp01 (path * (0.25f + 0.9f * glint) * (1.0f - 0.8f * smooth (0.0f, 0.5f, v - horizon))));

                // Scattered sparkles further out
                const float sparkle = std::pow (std::max (0.0f, ripple), 40.0f) * smooth (0.68f, 0.76f, fbm (u * 7.0f, v * 2.2f, 31, 3));
                sea = mixc (sea, cream, 0.6f * sparkle);

                // Horizon line: a darker wet edge where the sea wash met the sky
                sea = mulc (sea, 1.0f - 0.25f * std::exp (-(v - horizon) * (v - horizon) / (0.004f * 0.004f)));
                c = sea;
            }

            // ---- Paint splatter: a few coral and gold drops with darker rims
            {
                const float cell = 0.075f;
                const int cx = (int) std::floor (u / cell), cy = (int) std::floor (v / cell);
                for (int oy = -1; oy <= 1; ++oy)
                    for (int ox = -1; ox <= 1; ++ox)
                    {
                        const int gx = cx + ox, gy = cy + oy;
                        if (rnd (gx, gy, 90) > 0.07f) continue;
                        const float ccx = ((float) gx + rnd (gx, gy, 91)) * cell, ccy = ((float) gy + rnd (gx, gy, 92)) * cell;
                        const float rad = 0.003f + 0.009f * rnd (gx, gy, 93) * rnd (gx, gy, 94);
                        const float d = std::sqrt ((u - ccx) * (u - ccx) + (v - ccy) * (v - ccy)) * (1.0f + 0.25f * (valueNoise (u * 90.0f, v * 90.0f, 95) - 0.5f));
                        if (d < rad * 1.3f)
                        {
                            const Col drop = rnd (gx, gy, 96) < 0.55f ? coral : gold;
                            const float m = smooth (rad, rad * 0.85f, d);
                            c = mixc (c, drop, 0.85f * m);
                            c = mulc (c, 1.0f - 0.25f * m * std::exp (-(d - rad * 0.9f) * (d - rad * 0.9f) / (rad * rad * 0.01f)));
                        }
                    }
            }

            // ---- Paper grain and pigment granulation
            const float grain = rnd (px, py, 77) - 0.5f;
            const float gran = valueNoise (u * 160.0f, v * 160.0f, 78) - 0.5f;
            c = mulc (c, 1.0f + 0.04f * grain + 0.06f * gran + 0.06f * (wash - 0.5f));

            // ---- Shade toward the enclosure edges
            const float ex = std::min (un, 1.0f - un) * aspect, ey = std::min (v, 1.0f - v);
            c = mulc (c, 0.72f + 0.28f * smooth (0.0f, 0.12f, std::min (ex, ey)));

            uint8_t* p = rgb + ((size_t) py * (size_t) W + (size_t) px) * 3;
            p[0] = (uint8_t) std::clamp (c.r, 0.0f, 255.0f);
            p[1] = (uint8_t) std::clamp (c.g, 0.0f, 255.0f);
            p[2] = (uint8_t) std::clamp (c.b, 0.0f, 255.0f);
        }
    }
}
