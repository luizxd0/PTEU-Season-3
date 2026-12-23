#pragma once

// Positions are 24.8 fixed point. Compare in world units, without squaring
// unbounded differences between maps.
namespace AutoPlayRules
{
    template<class Point>
    int DistanceSquared(const Point& a, const Point& b)
    {
        const int x = (a.iX >> 8) - (b.iX >> 8);
        const int y = (a.iY >> 8) - (b.iY >> 8);
        const int z = (a.iZ >> 8) - (b.iZ >> 8);
        if (y < -65 || y > 65 || x < -4096 || x > 4096 || z < -4096 || z > 4096)
            return 0x7fffffff;
        return x*x + z*z;
    }

    inline bool NeedsPotion(int current, int maximum, int percent)
    {
        return percent > 0 && maximum > 0 && current * 100 < maximum * percent;
    }

    enum class Attack { Basic, Single, Area };
    inline Attack ChooseAttack(int count, int threshold, bool areaReady, bool singleReady)
    {
        if (areaReady && count >= threshold)
            return Attack::Area;
        return singleReady ? Attack::Single : Attack::Basic;
    }

    // Only successful progress extends a chase. A monster moving in circles
    // or a rejected drop must not keep the player occupied indefinitely.
    struct Progress
    {
        unsigned since = 0;
        int distance = 0, health = 0;
        void Reset(unsigned now, int d, int hp)
        {
            since = now;
            distance = d;
            health = hp;
        }
        bool Stalled(unsigned now, int d, int hp, unsigned timeout)
        {
            if (hp < health || d < distance - 256)
                Reset(now, d, hp);
            return now - since >= timeout;
        }
    };
}
