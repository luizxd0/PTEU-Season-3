#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <queue>
#include <unordered_map>
#include <vector>

// Finds a way around walls, water and cliffs. Nothing here depends on the engine: the caller says
// whether a single step is possible, with the same test that moves the character.
// Positions are in 1/256 of a map unit, like the engine's.
namespace AutoWalkRules
{
// The character moves 2 to 3 units per tick, which is the short step.
constexpr int Fraction = 256, Cell = 16 * Fraction, StepLength = 8 * Fraction, ShortStep = 5 * Fraction / 2;

struct Spot
{
    int x = 0, y = 0, z = 0;
};

struct Point
{
    Spot spot;          // Where the character ends up
    Spot aim;           // Where it was heading, which matters in tight places
    bool tight = false; // Only possible in short steps, or along a wall
};

inline float Length(const Spot& a, const Spot& b)
{
    return std::hypot(float(a.x - b.x), float(a.z - b.z)) / Fraction;
}

// 4096 steps in a full turn. 0 is +z and 1024 is +x.
inline int Direction(const Spot& from, const Spot& to)
{
    return int(std::lround(std::atan2(double(to.x - from.x), double(to.z - from.z)) * 2048 / 3.14159265358979)) & 4095;
}

// Moves one step like the engine: 0 = blocked, 1 = moved, more = slid along a wall.
using Step = std::function<int(const Spot& from, int direction, int distance, Spot& to)>;

// Walks in a straight line and leaves "at" where it ended.
inline bool Straight(const Step& step, Spot& at, const Spot& to, int length = StepLength)
{
    for (int count = 0; count < 400; ++count)
    {
        const int left = int(Length(at, to) * Fraction);
        if (left < Fraction) return true;
        Spot next;
        if (step(at, Direction(at, to), left > length && left < length * 3 / 2 ? left / 2 : (std::min)(left, length), next) != 1)
            return false;
        at = next;
    }
    return false;
}

// Walks like the character: short steps climb stairs, and walls are slid along. Slower to test.
inline bool Careful(const Step& step, Spot& at, const Spot& to, float close = 3)
{
    int tries = int(Length(at, to) * Fraction / ShortStep * 1.6f) + 3;
    float best = Length(at, to);
    for (int idle = 0; tries > 0 && idle < 4; --tries)
    {
        if (best <= close) return true;
        Spot next;
        if (!step(at, Direction(at, to), (std::min)(int(Length(at, to) * Fraction), ShortStep), next)) return false;
        at = next;
        const float left = Length(at, to);
        idle = left > best - 0.5f ? idle + 1 : 0;
        best = (std::min)(best, left);
    }
    return best <= close;
}

struct Goal
{
    Spot spot;
    float radius = 32;    // Close enough, in map units
    bool level = false;   // The height is known, so a floor above or below does not count
    int height = 48;

    bool Reached(const Spot& at) const
    {
        return Length(at, spot) <= radius && (!level || std::abs(at.y - spot.y) < height * Fraction);
    }
};

// A* over a grid that is explored while searching. Each cell can have several floors.
class Search
{
    struct Node
    {
        Point point;
        float cost;
        int parent;
    };
    struct Edge
    {
        float score, cost;
        int parent, x, z;
        bool operator<(const Edge& other) const { return score > other.score; }
    };

    Step step;
    Goal goal;
    std::vector<Spot> avoid;
    size_t limit;
    std::vector<Node> nodes;
    std::unordered_map<unsigned long long, int> floors; // Cell and floor, node
    std::priority_queue<Edge> open;
    int nearest = 0, found = -1;

    static unsigned long long Key(int x, int z, int floor)
    {
        return (unsigned long long)(unsigned(x) & 0xFFFFFF) << 40 | (unsigned long long)(unsigned(z) & 0xFFFFFF) << 16 | (unsigned(floor) & 0xFFFF);
    }
    static int Floor(int y) { return y >> 13; } // 32 units
    static int Grid(int value) { return value >= 0 ? value / Cell : -((-value + Cell - 1) / Cell); }
    static Spot Center(int x, int z) { return {x * Cell + Cell / 2, 0, z * Cell + Cell / 2}; }
    float Left(const Spot& at) const { return Length(at, goal.spot); }

    bool Known(int x, int z, int y) const
    {
        // Slopes can put the same floor on either side of a boundary.
        for (int floor = Floor(y) - 1; floor <= Floor(y) + 1; ++floor)
        {
            const auto at = floors.find(Key(x, z, floor));
            if (at != floors.end() && std::abs(nodes[at->second].point.spot.y - y) < 24 * Fraction) return true;
        }
        return false;
    }

    void Close(const Point& point, float cost, int parent, int x, int z)
    {
        const Spot& spot = point.spot;
        const int id = int(nodes.size());
        nodes.push_back({point, cost, parent});
        floors[Key(x, z, Floor(spot.y))] = id;
        if (goal.Reached(spot)) { found = id; return; }
        if (Left(spot) < Left(nodes[nearest].point.spot)) nearest = id;
        for (int dx = -1; dx <= 1; ++dx)
            for (int dz = -1; dz <= 1; ++dz)
            {
                if ((!dx && !dz) || Known(x + dx, z + dz, spot.y)) continue;
                const Spot next = Center(x + dx, z + dz);
                const float reach = cost + Length(spot, next);
                open.push({reach + Left(next) * 1.4f, reach, id, x + dx, z + dz});
            }
    }

public:
    Search(Step step, const Spot& start, const Goal& goal, std::vector<Spot> avoid = {}, size_t limit = 200000) :
        step(std::move(step)), goal(goal), avoid(std::move(avoid)), limit(limit)
    {
        Close({start, start}, 0, -1, Grid(start.x), Grid(start.z));
    }

    // Steps are only tested when their turn comes. Returns true when the search is over.
    bool Run(int steps)
    {
        while (steps > 0)
        {
            if (found >= 0 || open.empty() || nodes.size() >= limit) return true;
            const Edge edge = open.top();
            open.pop();
            Spot at = nodes[edge.parent].point.spot;
            if (Known(edge.x, edge.z, at.y)) continue;
            Spot to = Center(edge.x, edge.z);
            const Spot from = at;
            if (std::any_of(avoid.begin(), avoid.end(), [&](const Spot& spot)
                { return Length(spot, to) < 14 && std::abs(spot.y - from.y) < 48 * Fraction; })) continue;
            steps -= 2;
            const bool tight = !Straight(step, at, to);
            if (tight)
            {
                steps -= 6;
                at = from;
                if (!Careful(step, at, to, 5)) continue;
            }
            if (Known(edge.x, edge.z, at.y)) continue;
            // Long falls cannot be walked back, so they are the last choice.
            const float fall = float(from.y - at.y) / Fraction - 16;
            const float cost = edge.cost + (fall > 0 ? fall * 3 : 0) + (tight ? 24 : 0);
            to.y = at.y;
            Close({at, to, tight}, cost, edge.parent, edge.x, edge.z);
        }
        return found >= 0;
    }

    bool Found() const { return found >= 0; }
    size_t Size() const { return nodes.size(); }

    // The way to the goal, or to the closest place when there is none.
    std::vector<Point> Path() const
    {
        std::vector<Point> path;
        for (int id = found >= 0 ? found : nearest; id >= 0; id = nodes[id].parent) path.push_back(nodes[id].point);
        std::reverse(path.begin(), path.end());
        return path;
    }
};

// Follows a path. Looks ahead, so the character walks straight lines and not from cell to cell.
class Follower
{
    std::vector<Point> path;
    std::vector<Spot> avoid;
    size_t target = 0; // Always a point that can be reached from here
    bool tight = false;

    bool Clear(const Step& step, const Spot& at, const Spot& to) const
    {
        const float length = Length(at, to);
        for (const Spot& spot : avoid)
        {
            // Distance from the blocked place to the line.
            if (length < 1 || std::abs(spot.y - at.y) > 48 * Fraction) continue;
            const float x = float(to.x - at.x) / Fraction, z = float(to.z - at.z) / Fraction;
            const float sx = float(spot.x - at.x) / Fraction, sz = float(spot.z - at.z) / Fraction;
            const float part = (std::min)(1.0f, (std::max)(0.0f, (sx * x + sz * z) / (length * length)));
            if (std::hypot(sx - x * part, sz - z * part) < 8) return false;
        }
        // The speed changes the length of a step. The first one has to work with any.
        Spot end;
        for (int first : {2, 3})
            if (length > first && step(at, Direction(at, to), first * Fraction, end) != 1) return false;
        end = at;
        return Straight(step, end, to, ShortStep) && std::abs(end.y - to.y) <= 16 * Fraction;
    }

public:
    void Set(std::vector<Point> points, std::vector<Spot> blocked = {})
    {
        path = std::move(points);
        avoid = std::move(blocked);
        target = 0;
        tight = false;
    }
    bool Empty() const { return path.empty(); }
    float Left(const Spot& at) const
    {
        if (path.empty()) return 0;
        float left = Length(at, path[target].spot);
        for (size_t i = target + 1; i < path.size(); ++i) left += Length(path[i - 1].spot, path[i].spot);
        return left;
    }
    bool Finished(const Spot& at) const { return path.empty() || (target + 1 == path.size() && Length(at, path.back().spot) < 6); }

    // The point to walk to now.
    Spot Next(const Step& step, const Spot& at)
    {
        // Looking ahead takes many tests, and nothing changes in the middle of a straight line.
        if (!tight && Length(at, path[target].spot) > 40) return path[target].spot;
        for (int ahead : {16, 10, 6, 3, 1})
        {
            const size_t next = (std::min)(target + ahead, path.size() - 1);
            if (next == target) break;
            if (!Clear(step, at, path[next].spot)) continue;
            target = next;
            tight = false;
            return path[target].spot;
        }
        const Spot goal = tight ? path[target].aim : path[target].spot;
        if (target + 1 < path.size() && Length(at, goal) < (tight ? 5 : 2))
        {
            // The next point needs the same short steps the search used.
            ++target;
            tight = true;
            return path[target].aim;
        }
        return goal;
    }
};

// The place right in front, which is what blocks.
inline Spot Ahead(const Spot& at, const Spot& heading)
{
    const float part = (std::min)(1.0f, 12 / (std::max)(1.0f, Length(at, heading)));
    return {at.x + int((heading.x - at.x) * part), at.y, at.z + int((heading.z - at.z) * part)};
}

// Where to back off to when stuck: the direction with the most room, away from what blocks.
inline Spot Retreat(const Step& step, const Spot& at, const Spot& heading)
{
    Spot best = at;
    float score = 0;
    const int forward = Direction(at, heading);
    for (int direction = 0; direction < 4096; direction += 256)
    {
        Spot end = at, next;
        for (int i = 0; i < 12 && step(end, direction, ShortStep, next) && std::abs(next.y - end.y) < 12 * Fraction; ++i) end = next;
        const float value = Length(at, end) * (2 - std::cos((direction - forward) * 3.14159265f / 2048));
        if (value > score) { score = value; best = end; }
    }
    return best;
}

// Searches for a path and walks it in advance with the character's own steps. A place where that
// gets stuck is avoided in the next search.
class Planner
{
    Step step;
    Spot start;
    Goal goal;
    std::vector<Spot> avoid;
    Search search;
    Follower trial;
    Spot at, before, heading;
    bool walking = false, done = false, found = false;
    int retries = 0, ticks = 0;
    std::vector<Point> path;

    void Again()
    {
        walking = false;
        if (++retries > 12) { done = true; return; }
        search = Search(step, start, goal, avoid);
    }

public:
    Planner(Step step, const Spot& start, const Goal& goal, std::vector<Spot> avoid = {}) :
        step(step), start(start), goal(goal), avoid(avoid), search(step, start, goal, avoid) {}

    // Does about this many tests. Returns true when it is over.
    bool Run(int steps)
    {
        while (!done && steps > 0)
        {
            if (!walking)
            {
                const int part = (std::min)(steps, 100);
                steps -= part;
                if (!search.Run(part)) continue;
                // Avoiding a place in a narrow passage can close it. Then the last way is still the best one.
                if (search.Found() || path.empty()) path = search.Path();
                if (!search.Found()) { done = true; break; }
                trial.Set(path, avoid);
                at = before = start;
                walking = true;
                ticks = 0;
            }
            if (goal.Reached(at)) { done = found = true; break; }
            if (ticks % 7 == 0)
            {
                if (trial.Finished(at)) { done = found = true; break; }
                heading = trial.Next(step, at);
                steps -= 10;
            }
            if (++ticks % 42 == 0)
            {
                if (Length(at, before) < 8) { avoid.push_back(Ahead(at, heading)); Again(); continue; }
                before = at;
            }
            const int left = int(Length(at, heading) * Fraction);
            Spot next;
            --steps;
            if (left >= Fraction / 2 && step(at, Direction(at, heading), (std::min)(left, ShortStep), next)) at = next;
        }
        return done;
    }

    bool Found() const { return found; }
    int Retries() const { return retries; }
    const std::vector<Point>& Path() const { return path; }
    // The way to the closest place so far, also before the search is over.
    std::vector<Point> Closest() const { return path.empty() ? search.Path() : path; }
    const std::vector<Spot>& Avoid() const { return avoid; }
};
}
