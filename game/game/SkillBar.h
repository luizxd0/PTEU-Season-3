#pragma once

class CMouse;
class CKeyboard;

// Two rows of slots above the HUD for skills, forces, cores, potions and crystals. Turned on and off in the settings.
namespace SkillBar
{
    void Render();
    void LeaveWorld();
    bool Hovered();
    bool Wants(CKeyboard* keyboard);        // This key press belongs to a slot
    bool OnKeyPress(CKeyboard* keyboard);
    bool OnMouseClick(CMouse* mouse);       // Behind every window
}
