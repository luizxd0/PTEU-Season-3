#pragma once
#include "../../shared/QuestNavigation.h"

class QuestData;

// The arrow that leads to the goal of the quest selected in the quest tracker.
namespace QuestNavigator
{
    void Render(int quest);

    // Auto pathing: the character goes to the goal by itself. Together with Auto Play it goes from one
    // spawn area to the next until the quest is done. Walk runs every frame before the world step.
    void Walk();
    void StopWalk(const char* reason = "");
    bool OnMouseClick();
    bool Ready(QuestData& goal);        // Only an NPC is left to visit
    bool Pathing();                     // On, with monsters as the goal
    bool Hunts(const UnitData& unit);   // The goal needs this monster

    void SetCamera(int x, int z);
    void Receive(const QuestNavigation::Result& result);

    // The monster the equipped Tier 3 trial weapon needs, or 0.
    int TrialMonster();
}
