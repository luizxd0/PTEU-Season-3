#pragma once

#include <cstdio>
#include <cstring>

namespace RoyalAmulet
{
    struct Target
    {
        int level;
        int monster;
        const char* name;
    };

    static constexpr Target targets[] = {
        {60, 17, "Solid Snail"}, {65, 28, "Illusion Knight"},
        {70, 38, "Avelisk Lord"}, {75, 39, "Dusk"},
        {80, 35, "Chain Golem"}, {85, 40, "Sadness"}
    };

    static inline const Target& forLevel(int level)
    {
        const Target* selected = targets;
        for (const Target& target : targets)
        {
            if (level < target.level)
                break;
            selected = &target;
        }
        return *selected;
    }

    inline bool isQuest(int id)
    {
        return id == 5063 || id == 5073;
    }

    inline void describe(char* text, size_t capacity, int level)
    {
        sprintf_s(text, capacity, "Hunt %s for a Royal Amulet. Bring it to your Skill Master for one arena attempt.",
                  forLevel(level).name);
    }

    inline void itemLabel(char* text, int level)
    {
        sprintf_s(text, 32, "Royal Amulet (%s)", forLevel(level).name);
    }

    template<class QuestBookData>
    inline void bookObjective(QuestBookData& book, int level)
    {
        // A zero-count monster is a hint in the quest book. Only the amulet counts.
        book.bNumOfReqMonsters = 1;
        book.saReqMonstersCounts[0] = 0;
        strcpy_s(book.szaReqMonsterNames[0], forLevel(level).name);
        book.szStartText[0] = 0;
        strcpy_s(book.szTipText, "Bring one Royal Amulet to your Skill Master.");
    }
}
