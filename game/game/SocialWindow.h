#pragma once

class CMouse;
class CKeyboard;

namespace SocialWindow
{
    void __cdecl Toggle();
    void Close();
    void OpenClan(int npcId, unsigned token);
    void AddFriend(const char* name);
    void Render();
    bool OnKeyPress(CKeyboard* keyboard);
    bool OnMouseClick(CMouse* mouse);
    bool OnMouseScroll(CMouse* mouse);
}
