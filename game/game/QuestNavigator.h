#pragma once
#include "../../shared/QuestNavigation.h"

// The arrow that leads to the goal of the quest selected in the quest tracker.
namespace QuestNavigator
{
    void Render(int quest);

    // Auto walk: the character goes to the goal by itself. Walk runs every frame before the world step.
    void Walk();
    void StopWalk(const char* reason = "");
    bool OnMouseClick();

    void SetCamera(int x, int z);
    void Receive(const QuestNavigation::Result& result);

    // The monster the equipped Tier 3 trial weapon needs, or 0.
    int TrialMonster();
}
