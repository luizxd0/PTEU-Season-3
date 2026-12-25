#pragma once

class CMouse;

// The list of active quests on the left side of the screen.
namespace QuestTracker
{
    void Render();
    bool OnMouseClick(CMouse* mouse);
    bool OnMouseScroll(CMouse* mouse);
}
