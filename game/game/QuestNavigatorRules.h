#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

// Route finding and the arrow artwork. Nothing here depends on the engine.
namespace QuestNavigatorRules
{
struct Place
{
    int map = -1;
    float x = 0, z = 0;
};

inline float Distance(const Place& a, const Place& b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

// A way from one map to another. A gate is a Warp Gate, where the player picks the destination.
struct Portal
{
    Place from, to;
    bool gate = false;
    float size = 0;        // Of the entrance. 0 is a border, which is crossed on foot
    int y = 0, height = 0; // Of the entrance. Height 0 is any
};

struct Route
{
    float distance = -1; // Below zero: there is no way
    int portal = -1;     // The first portal to take, or -1 to walk straight to the goal
    int gate = -1;       // The first Warp Gate on the way
};

// The shortest ways from one place to every portal.
class Routes
{
    Place start;
    const std::vector<Portal>& portals;
    std::vector<float> reach;
    std::vector<int> first, gate;

public:
    Routes(const Place& start, const std::vector<Portal>& portals) :
        start(start), portals(portals), reach(portals.size(), -1.0f), first(portals.size(), -1), gate(portals.size(), -1)
    {
        for (size_t i = 0; i < portals.size(); ++i)
            if (portals[i].from.map == start.map)
            {
                reach[i] = Distance(start, portals[i].from);
                first[i] = int(i);
                if (portals[i].gate) gate[i] = int(i);
            }
        std::vector<char> done(portals.size());
        for (;;)
        {
            int next = -1;
            for (size_t i = 0; i < portals.size(); ++i)
                if (!done[i] && reach[i] >= 0 && (next < 0 || reach[i] < reach[next])) next = int(i);
            if (next < 0) return;
            done[next] = 1;
            for (size_t i = 0; i < portals.size(); ++i)
            {
                if (done[i] || portals[i].from.map != portals[next].to.map) continue;
                const float distance = reach[next] + Distance(portals[next].to, portals[i].from);
                if (reach[i] >= 0 && reach[i] <= distance) continue;
                reach[i] = distance;
                first[i] = first[next];
                gate[i] = gate[next] >= 0 ? gate[next] : portals[i].gate ? int(i) : -1;
            }
        }
    }

    Route To(const Place& goal) const
    {
        Route best;
        if (goal.map == start.map)
        {
            best.distance = Distance(start, goal);
            return best;
        }
        for (size_t i = 0; i < portals.size(); ++i)
        {
            if (reach[i] < 0 || portals[i].to.map != goal.map) continue;
            const float distance = reach[i] + Distance(portals[i].to, goal);
            if (best.distance < 0 || distance < best.distance)
            {
                best.distance = distance;
                best.portal = first[i];
                best.gate = gate[i];
            }
        }
        return best;
    }
};

// Shades a solid arrow lying on the ground. The angle is clockwise in radians and 0 points up the
// screen, away from the camera. Writes width * height pixels in A8R8G8B8.
inline void DrawArrow(float angle, unsigned* pixels, int width, int height)
{
    struct Vector { float x, y, z; }; // right, away, up
    const auto turn = [&](float x, float y, float z)
    {
        return Vector{x * cosf(angle) + y * sinf(angle), y * cosf(angle) - x * sinf(angle), z};
    };
    const Vector tip = turn(0, 1, 0), left = turn(-0.78f, -0.8f, 0), notch = turn(0, -0.42f, 0),
        right = turn(0.78f, -0.8f, 0), top = turn(0, -0.2f, 0.42f);
    const Vector faces[4][3] = {{tip, right, top}, {right, notch, top}, {notch, left, top}, {left, tip, top}};

    constexpr int Samples = 3;
    constexpr float Tilt = 0.66f, Rise = 0.75f; // The ground seen from the game's usual camera
    const float scale = ((std::min)(float(width), height / Tilt) - 6) / 2.15f;
    const auto screen = [&](const Vector& v)
    {
        return Vector{width / 2.0f + v.x * scale, height / 2.0f + 2 - (v.y * Tilt + v.z * Rise) * scale, 0};
    };

    int order[4] = {0, 1, 2, 3};
    const auto depth = [&](int i) { return faces[i][0].y + faces[i][1].y + faces[i][2].y; };
    std::sort(order, order + 4, [&](int a, int b) { return depth(a) > depth(b); });

    const int columns = width * Samples, rows = height * Samples;
    std::vector<float> light(columns * rows, -1.0f);
    for (int index : order)
    {
        const auto& f = faces[index];
        const Vector u{f[1].x - f[0].x, f[1].y - f[0].y, f[1].z - f[0].z}, v{f[2].x - f[0].x, f[2].y - f[0].y, f[2].z - f[0].z};
        Vector n{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
        const float length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z) * (n.z < 0 ? -1 : 1);
        n = {n.x / length, n.y / length, n.z / length};
        if (n.z * Tilt - n.y * Rise <= 0) continue; // Faces away from the camera
        const float shade = (std::min)(1.0f, (std::max)(0.0f, 0.35f + 0.55f * n.z - 0.55f * n.x + 0.1f * n.y));
        const Vector a = screen(f[0]), b = screen(f[1]), c = screen(f[2]);
        const auto side = [](const Vector& p, const Vector& q, float x, float y)
        {
            return (q.x - p.x) * (y - p.y) - (q.y - p.y) * (x - p.x);
        };
        for (int y = 0; y < rows; ++y)
            for (int x = 0; x < columns; ++x)
            {
                const float px = (x + 0.5f) / Samples, py = (y + 0.5f) / Samples;
                const float s = side(a, b, px, py), t = side(b, c, px, py), r = side(c, a, px, py);
                if ((s >= 0 && t >= 0 && r >= 0) || (s <= 0 && t <= 0 && r <= 0)) light[y * columns + x] = shade;
            }
    }

    std::vector<float> cover(width * height), tone(width * height);
    for (int y = 0; y < rows; ++y)
        for (int x = 0; x < columns; ++x)
            if (light[y * columns + x] >= 0)
            {
                const int pixel = y / Samples * width + x / Samples;
                cover[pixel] += 1;
                tone[pixel] += light[y * columns + x];
            }
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
        {
            const int pixel = y * width + x;
            const float body = cover[pixel] / (Samples * Samples);
            const float shade = cover[pixel] > 0 ? tone[pixel] / cover[pixel] : 0;
            float edge = body; // A dark rim keeps it readable on bright ground
            for (int j = (std::max)(0, y - 1); j <= (std::min)(height - 1, y + 1); ++j)
                for (int i = (std::max)(0, x - 1); i <= (std::min)(width - 1, x + 1); ++i)
                    edge = (std::max)(edge, cover[j * width + i] / (Samples * Samples));
            const float alpha = body + (1 - body) * edge * 0.75f;
            const auto channel = [&](float dark, float bright, float rim)
            {
                const float value = (dark + (bright - dark) * shade) * body + rim * (alpha - body);
                return unsigned((std::min)(255.0f, alpha > 0 ? value / alpha : 0));
            };
            pixels[pixel] = unsigned(alpha * 255) << 24 | channel(120, 255, 40) << 16 | channel(95, 244, 28) << 8 | channel(0, 70, 0);
        }
}
}
