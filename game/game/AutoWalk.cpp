#include "stdafx.h"
#include "AutoWalk.h"
#include "AutoWalkRules.h"
#include "Market.h"
#include <chrono>
#include <memory>

namespace AutoWalk
{
namespace
{
using namespace AutoWalkRules;
constexpr int PlanningTime = 6;             // Milliseconds per frame
constexpr double LongestPlanning = 2500;    // Milliseconds in total
// A place that cannot be reached takes a search of the whole map. The closest spot is known long before.
constexpr int NearestTime = 12;
constexpr double LongestNearest = 2000;
constexpr float LoadedNearBorder = 1000;    // The engine loads the next map from 1086 units
constexpr DWORD StallTime = 600;

struct Trip
{
    Destination to;
    Goal goal;
    bool crossing = false;      // Planned across the border to the place behind it
    bool partial = false;       // The path ends before the goal
    bool settled = false;       // The place cannot be reached, so the goal is the closest spot
    bool limited = false;       // The search ended early, so there may be a closer one
    Spot closest;
    float left = 1e9f;          // Distance to the place after the last limited search
    float way = 0, covered = 0; // Length of the first path, and how far the character walked
    float rest = 0;             // What was left of the path at the last stall
    int detours = 0;
    std::unique_ptr<Planner> planner;
    double planned = 0;
    std::vector<Spot> avoid;
    Follower follower;
    Spot heading;
    DWORD steered = 0;

    Spot before;                // Where the character was at the last stall check
    DWORD checked = 0;
    float walked = 0;
    int stalls = 0;
    Spot retreat;
    DWORD retreating = 0;
    DWORD arrived = 0;
    State state = State::Planning;
};
std::unique_ptr<Trip> trip;
DWORD clicks = 0;

Spot Here()
{
    return {UNITDATA->sPosition.iX, UNITDATA->sPosition.iY, UNITDATA->sPosition.iZ};
}

int MapOf(int stage) { return FIELDGAME[stage] ? int(FIELDGAME[stage]->iMapID) : -1; }

bool Loaded(int map)
{
    return (STAGE1 && MapOf(0) == map) || (STAGE2 && MapOf(1) == map);
}

// One step like UnitData::MoveAngle2 (0x00433EA0), without moving the character. Near a border two
// maps are loaded and the engine picks the floor. Monsters and players are not considered.
int EngineStep(const Spot& from, int direction, int distance, Spot& to)
{
    using Check = int(__thiscall*)(Stage*, const Spot*, const Spot*, Spot*, int, int, int, int);
    const auto check = reinterpret_cast<Check>(0x00487C10);
    const auto* body = UNITDATA->pcBodyMeshContainer;
    if (!body) return 0;
    const int width = int(body->uMeshWidth), height = int(body->uMeshHeight), level = UNITDATA->sCharacterData.iLevel;
    const Spot angle{0, direction, 0};
    Spot first, second;
    int moved = 0, floor = 0, result = 0;
    if (STAGE1)
    {
        moved = check(STAGE1, &from, &angle, &first, distance, width, height, 0);
        if (moved > 0 && FIELDGAME[0] && FIELDGAME[0]->iLevel <= level)
        {
            to = first;
            floor = first.y;
            result = moved;
        }
    }
    if (STAGE2 && FIELDGAME[1] && FIELDGAME[1]->iLevel <= level &&
        check(STAGE2, &from, &angle, &second, distance, width, height, 0) > 0 &&
        (moved > 0 && std::abs(floor - second.y) < 8 * Fraction ? moved > 1 : floor < second.y))
    {
        to = second;
        result = 1;
    }
    return result;
}

void Halt()
{
    if (UNITDATA && UNITDATA->bWalking && !READDWORD(0x00CF4894)) UNITDATA->bWalking = FALSE;
}

void Steer(const Spot& to)
{
    const Spot at = Here();
    if (Length(at, to) < 1) return;
    // This starts the walk or run motion. Calling it all the time would restart it.
    if (!UNITDATA->bWalking || UNITDATA->GetAnimation() == ANIMATIONTYPE_Idle)
        UNITDATA->SetTargetPosi(to.x >> 8, to.z >> 8);
    UNITDATA->sAngle.iY = Direction(at, to);
    UNITDATA->iTargetX = to.x;
    UNITDATA->iTargetZ = to.z;
    UNITDATA->iMoveCount = 0;
}

// Attacks, potions, falls, open windows and teleports stop the character for a moment.
bool Interrupted()
{
    const int animation = UNITDATA->GetAnimation();
    const auto field = [](int offset) { return *reinterpret_cast<const int*>(reinterpret_cast<const char*>(UNITDATA) + offset); };
    return animation >= ANIMATIONTYPE_Falling || MOUSEHANDLER->IsNoMove() || Market::Holding() || field(0x4978) || field(0x4AB8) ||
        READDWORD(0x00CD93DC); // Teleporting, or choosing where to
}

void Plan()
{
    auto& t = *trip;
    const auto place = [](float x, float z) { return Spot{int(x * Fraction), 0, int(z * Fraction)}; };
    t.goal = Goal{};
    if (t.settled)
    {
        t.goal.spot = t.closest;
        t.goal.radius = 12;
        t.goal.level = true;
    }
    else if (t.crossing)
    {
        t.goal.spot = place(t.to.nextX, t.to.nextZ);
        t.goal.radius = 60;
    }
    else
    {
        t.goal.spot = place(t.to.x, t.to.z);
        t.goal.radius = t.to.radius;
        t.goal.level = t.to.height > 0;
        t.goal.height = t.to.height;
        t.goal.spot.y = t.to.y * Fraction;
    }
    t.planner = std::make_unique<Planner>(EngineStep, Here(), t.goal, t.avoid);
    t.planned = 0;
    t.arrived = 0;
}

bool ClosedIn(const Spot& end)
{
    // Close enough to be useful, or close enough to load the next map.
    const Spot target{int(trip->to.x * Fraction), 0, int(trip->to.z * Fraction)};
    return Length(end, target) < (trip->to.next >= 0 ? LoadedNearBorder - 100 : trip->to.portal ? 0.0f : 150.0f);
}

// Chooses between the border itself and the place behind it.
State NoWay()
{
    auto& t = *trip;
    t.avoid.clear();
    if (t.crossing)
    {
        t.crossing = false;
        if (Length(Here(), {int(t.to.x * Fraction), 0, int(t.to.z * Fraction)}) <= t.to.radius) return State::Blocked;
        Plan();
        return State::Planning;
    }
    return State::Blocked;
}

State RunPlanner()
{
    auto& t = *trip;
    using Clock = std::chrono::steady_clock;
    const auto begin = Clock::now();
    // On the way to a border the place itself is not the goal yet.
    const bool nearest = t.to.nearest && !t.settled && (t.crossing || t.to.next < 0);
    double spent = 0;
    bool over = false;
    while (!over && spent < (nearest || t.settled ? NearestTime : PlanningTime))
    {
        over = t.planner->Run(60);
        spent = std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
    }
    t.planned += spent;
    // A path that only failed the rehearsal is still worth walking: it is planned again where it stops.
    const bool usable = !t.planner->Path().empty() && t.planner->Retries() > 0;
    const bool late = (nearest || t.settled) && t.planned > LongestNearest;
    if (!over && !late && !(usable && t.planned > LongestPlanning)) return t.state;

    const auto path = t.planner->Closest();
    const bool found = t.planner->Found() || (usable && t.goal.Reached(path.back().spot));
    const auto avoid = t.planner->Avoid();
    t.planner.reset();
    if (!found && nearest && t.avoid.empty())
    {
        if (path.size() < 2) return t.left < 1e9f ? State::Arrived : NoWay();
        t.settled = true;
        t.limited = !over;
        t.closest = path.back().spot;
        t.goal.spot = t.closest;
        t.goal.radius = 12;
        t.goal.level = true;
    }
    else if (!found && (t.crossing || path.size() < 2 || !ClosedIn(path.back().spot))) return NoWay();
    t.partial = !found;
    t.follower.Set(path, avoid);
    if (t.way <= 0) t.way = t.follower.Left(Here());
    if (t.to.nearest && !t.avoid.empty() && t.follower.Left(Here()) > t.rest + 1000)
    {
        // Rather try the narrow place again than walk around half of the map.
        t.avoid.clear();
        if (++t.detours > 3) return State::Blocked;
        Plan();
        return State::Planning;
    }
    t.steered = 0;
    t.before = Here();
    t.checked = TICKCOUNT;
    t.walked = 0;
    return State::Walking;
}

State Arrive()
{
    auto& t = *trip;
    Halt();
    if (t.settled)
    {
        const float x = t.crossing ? t.to.nextX : t.to.x, z = t.crossing ? t.to.nextZ : t.to.z;
        const float left = Length(Here(), {int(x * Fraction), 0, int(z * Fraction)});
        if (!t.limited || left > t.left - 40) return State::Arrived;
        // Look again from here, as long as that leads closer.
        t.left = left;
        t.settled = false;
        t.way = t.covered = 0;
        t.avoid.clear();
        Plan();
        return State::Planning;
    }
    if (t.to.next >= 0)
    {
        // At the border, or as close as possible. Now the next map is loaded.
        if (!t.crossing && Loaded(t.to.next))
        {
            t.crossing = true;
            Plan();
            return State::Planning;
        }
        if (!t.arrived) t.arrived = TICKCOUNT;
        return TICKCOUNT - t.arrived > 5000 ? State::Blocked : State::Walking;
    }
    if (!t.to.portal) return State::Arrived;
    // A portal does not work for three seconds after the last one.
    if (!t.arrived) t.arrived = TICKCOUNT;
    return TICKCOUNT - t.arrived > 8000 ? State::Blocked : State::Walking;
}

State Follow()
{
    auto& t = *trip;
    const Spot at = Here();
    const DWORD now = TICKCOUNT;
    if (t.retreating)
    {
        if (now - t.retreating < 350 && Length(at, t.retreat) > 3) { Steer(t.retreat); return State::Walking; }
        t.retreating = 0;
        Halt();
        Plan();
        return State::Planning;
    }
    if (t.goal.Reached(at)) return Arrive();
    if (t.follower.Finished(at))
    {
        if (t.partial) return Arrive();
        Plan();
        return State::Planning;
    }
    if (now - t.steered >= 100 || Length(at, t.heading) < 3)
    {
        t.steered = now;
        t.heading = t.follower.Next(EngineStep, at);
    }
    Steer(t.heading);

    if (now - t.checked < StallTime) return State::Walking;
    const float moved = Length(at, t.before);
    t.walked += moved;
    t.covered += moved;
    t.checked = now;
    t.before = at;
    if (t.walked > 400) t.stalls = 0;
    // Detours around a narrow place can lead back and forth.
    if (t.to.nearest && t.covered > t.way * 1.5f + 800) { Halt(); return State::Blocked; }
    if (moved >= 8) return State::Walking;
    // Something is in the way, such as a monster. Step back and go around that place.
    if (++t.stalls > 6) { Halt(); return State::Blocked; }
    t.rest = t.follower.Left(at);
    // Avoiding a place can close a narrow passage and lead to a long detour. Another run-up is often enough.
    if (!t.to.nearest || t.stalls > 1) t.avoid.push_back(Ahead(at, t.heading));
    if (t.avoid.size() > 24) t.avoid.erase(t.avoid.begin());
    t.retreat = Retreat(EngineStep, at, t.heading);
    t.retreating = now;
    return State::Walking;
}

// The same trip, although a monster may have moved a little or the border was already crossed.
bool Same(const Destination& to)
{
    const auto& t = *trip;
    if (t.to.portal != to.portal || t.state == State::Blocked) return false;
    return to.map == t.to.map && to.next == t.to.next && std::hypot(to.x - t.to.x, to.z - t.to.z) < 60;
}
}

State Go(const Destination& to)
{
    if (trip && trip->crossing && trip->state == State::Walking && !to.portal && to.map == trip->to.next &&
        std::hypot(to.x - trip->to.nextX, to.z - trip->to.nextZ) < 60)
    {
        // The border was crossed and the path already leads on.
        trip->to = to;
        trip->crossing = false;
        trip->goal.radius = to.radius;
    }
    if (!trip || !Same(to))
    {
        const bool walking = trip && trip->state == State::Walking;
        trip = std::make_unique<Trip>();
        trip->to = to;
        // Near a border the way to the place behind it is known at once.
        trip->crossing = to.next >= 0 && Loaded(to.next);
        if (walking) Halt();
        Plan();
    }
    auto& t = *trip;
    if (t.state == State::Blocked) return t.state;
    if (Interrupted())
    {
        t.checked = TICKCOUNT;
        t.before = Here();
        return t.state;
    }
    if (t.state == State::Arrived) return t.state;
    t.state = t.planner ? RunPlanner() : Follow();
    if (t.state == State::Blocked) t.planner.reset();
    return t.state;
}

void Stop(bool halt)
{
    if (trip && halt) Halt();
    trip.reset();
}

bool Direct(const Point3D& to)
{
    Spot at = Here();
    const Spot end{to.iX, to.iY, to.iZ};
    return Straight(EngineStep, at, end) && std::abs(at.y - end.y) <= 48 * Fraction;
}

bool ManualMove()
{
    // The engine counts the clicks that reach the world, so windows and buttons do not count.
    const DWORD count = READDWORD(0x00CF47DC);
    const bool clicked = count != clicks && READDWORD(0x00A17568);
    clicks = count;
    return clicked || READDWORD(0x00CF4894); // Walking to a target or an item
}
}
