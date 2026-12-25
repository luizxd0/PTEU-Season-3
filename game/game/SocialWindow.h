#pragma once

class CMouse;
class CKeyboard;
namespace OnlinePlayers { struct Result; }

namespace SocialWindow
{
    void __cdecl Toggle();
    void Close();
    void OpenClan(int npcId, unsigned token);
    void AddFriend(const char* name);
    void Receive(const OnlinePlayers::Result& result);
    void Render();
    bool OnKeyPress(CKeyboard* keyboard);
    bool OnMouseClick(CMouse* mouse);
    bool OnMouseScroll(CMouse* mouse);
}
