#pragma once

class Point3D;

// Walks the character to a place around walls and cliffs. The caller decides where to go.
namespace AutoWalk
{
    struct Destination
    {
        int map = -1;
        float x = 0, z = 0, radius = 40;
        int y = 0, height = 0;  // Only used when the height is known
        bool portal = false;    // Walk into it and wait until the map changes
        bool nearest = false;   // Go as close as possible when it cannot be reached

        // On a border: the map behind it and where to go there.
        int next = -1;
        float nextX = 0, nextZ = 0;
    };

    enum class State { Planning, Walking, Arrived, Blocked };

    // Call every frame before the world step.
    State Go(const Destination& to);
    void Stop(bool halt = true);

    // A straight line leads there without walls or cliffs.
    bool Direct(const Point3D& to);

    // The player clicked on the world since the last call.
    bool ManualMove();
}
