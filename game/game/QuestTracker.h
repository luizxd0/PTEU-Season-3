#pragma once

#include <set>

class CMouse;

// The list of active quests on the left side of the screen.
namespace QuestTracker
{
    void Render();
    bool OnMouseClick(CMouse* mouse);
    bool OnMouseScroll(CMouse* mouse);

    // For auto pathing, in the order of the list. 0 = none
    int NextHunt(const std::set<int>& except);  // Still needs monsters, and kills count for it now
    int ReadyQuest(int first);                  // Waits for an NPC. The given one is preferred
    void Show(int quest);                       // Selects it and lets auto pathing go on
}
