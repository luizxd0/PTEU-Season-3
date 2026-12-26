#pragma once

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <vector>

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

    // What a skill is, taken from the server's skill type, the engine's skill
    // categories and the stat lines of its own tooltip.
    struct SkillTraits
    {
        bool passive = false;   // Never cast
        bool targeted = false;  // Used on a target, otherwise cast on the spot
        bool timerIcon = false; // Shows a timer while its effect lasts
        bool buff = false, debuff = false, summon = false;
        bool damage = false;
        int radius = 0;                         // Circle
        int width = 0, range = 0, addRange = 0; // Straight line from the caster

        void ReadLine(const char* label, const char* value)
        {
            auto has = [label](const char* text) { return strstr(label, text) != nullptr; };
            const int number = atoi(value);
            if (has("Radius")) { if (!radius) radius = number; }
            else if (has("Width")) width = number;
            else if (has("Add Range")) addRange = number;
            else if (has("Range")) range = number;
            else if (has("Attack Power") || has("Absorb Life") ||
                (has("Damage") && !has("Reduc") && !has("Critical"))) damage = true;
        }
    };

    // Other is anything else that can be cast, such as heals, charms and marks.
    enum class SkillUse { None, Single, Area, Buff, Other };
    inline SkillUse Classify(const SkillTraits& skill)
    {
        if (skill.passive) return SkillUse::None;
        if (skill.summon || (skill.buff && (!skill.targeted || skill.timerIcon)) ||
            (!skill.targeted && skill.timerIcon && !skill.debuff))
            return SkillUse::Buff;
        if (skill.buff || !skill.damage) return SkillUse::Other;
        if (skill.radius > 0 || skill.width > 0) return SkillUse::Area;
        return skill.targeted ? SkillUse::Single : SkillUse::Other;
    }

    // The skills offered for a slot: those made for it first, then the rest,
    // both from the most damage to the least.
    struct SkillChoice
    {
        int id;
        SkillUse use;
        double damage;
    };
    inline void SortChoices(std::vector<SkillChoice>& choices, SkillUse wanted)
    {
        std::stable_sort(choices.begin(), choices.end(), [wanted](const SkillChoice& a, const SkillChoice& b)
        {
            const bool fitsA = a.use == wanted, fitsB = b.use == wanted;
            return fitsA != fitsB ? fitsA : a.damage > b.damage;
        });
    }

    // The damage one cast deals to a monster, following the server's formulas:
    // a skill boosts attack power by a percentage plus a flat amount, then each
    // chained skill boosts that result again. Damage over time is not counted.
    struct SkillDamage
    {
        double percent = 0, flat = 0;
        double base = 1; // Share of attack power kept besides the boost
        double hits = 1;
        bool direct = false;
        std::vector<std::pair<double, double>> chains;

        // Reads "20%", "20% + 5", "5 + 20%" and ranges such as "4 - 6".
        static void Parse(const char* value, double& percent, double& flat)
        {
            int flats = 0;
            double sum = 0;
            percent = 0;
            // Anything in brackets repeats the value in another unit.
            for (const char* p = value; *p && *p != '[';)
            {
                if (*p < '0' || *p > '9') { ++p; continue; }
                char* end = nullptr;
                const double number = strtod(p, &end);
                if (*end == '%') percent += number;
                else { sum += number; ++flats; }
                p = end;
            }
            flat = flats ? sum / flats : 0;
        }

        void ReadLine(const char* label, const char* value, bool chain)
        {
            auto has = [label](const char* text) { return strstr(label, text) != nullptr; };
            double p, f;
            Parse(value, p, f);
            // Bolts and targets are spread over different monsters.
            if (!chain && has("Number of") && (has("ttacks") || has("rrows") || has("parks")))
            {
                if (f >= 1) hits = f;
                return;
            }
            if (!has("Damage") && !has("Attack Power")) return;
            // Status effects, defenses and boosts against certain monsters only.
            for (auto other : { "% of AP", "Stun", "Percent", "Reduc", "Critical", "Demon", "Undead" })
                if (has(other)) return;
            if (chain) { chains.push_back({ p, f }); return; }
            if (has("per hit")) base = 0;
            percent += p;
            flat += f;
            direct = true;
        }

        double PerCast(double attackPower) const
        {
            if (!direct) return 0;
            double damage = attackPower * (base + percent / 100) + flat;
            for (const auto& chain : chains) damage += damage * chain.first / 100 + chain.second;
            return damage * hits;
        }
    };

    // Puts id right before another entry, or last when that one is not listed.
    // Used entries stay together at the front, zero marks a free one.
    template<size_t Size>
    void PlaceBefore(int (&list)[Size], int id, int before)
    {
        if (!id || id == before) return;
        size_t count = 0;
        for (size_t i = 0; i < Size; ++i)
            if (list[i] && list[i] != id) list[count++] = list[i];
        if (count == Size) return;
        size_t at = 0;
        while (at < count && list[at] != before) ++at;
        for (size_t i = count; i > at; --i) list[i] = list[i - 1];
        list[at] = id;
        for (size_t i = count + 1; i < Size; ++i) list[i] = 0;
    }

    // Buffs sharing a row cancel each other. True while one that was also
    // selected is on, so casting this one would end it early.
    template<class Id, size_t Rows, size_t Columns, class IsOn>
    bool RivalOn(const Id (&groups)[Rows][Columns], int id, IsOn selectedAndOn)
    {
        for (const auto& group : groups)
        {
            bool member = false;
            for (auto other : group) if (other && int(other) == id) member = true;
            if (!member) continue;
            for (auto other : group)
                if (other && int(other) != id && selectedAndOn(int(other))) return true;
        }
        return false;
    }

    // Whether a point is inside a strip starting at origin and facing toward.
    template<class Point>
    bool InLine(const Point& origin, const Point& toward, const Point& point, int length, int width)
    {
        if (DistanceSquared(origin, point) == 0x7fffffff || DistanceSquared(origin, toward) == 0x7fffffff) return false;
        const long long dx = (toward.iX >> 8) - (origin.iX >> 8), dz = (toward.iZ >> 8) - (origin.iZ >> 8);
        const long long px = (point.iX >> 8) - (origin.iX >> 8), pz = (point.iZ >> 8) - (origin.iZ >> 8);
        const long long facing = dx*dx + dz*dz;
        if (!facing) return px*px + pz*pz <= (long long)width * width / 4;
        const long long along = px*dx + pz*dz, across = px*dz - pz*dx;
        return along >= 0 && along*along <= facing * length * length &&
            4 * across*across <= facing * width * width;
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
