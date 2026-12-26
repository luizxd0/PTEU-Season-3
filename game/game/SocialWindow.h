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
    void WhisperTo(const char* name);   // Opens the chat with a whisper to this player
    void Receive(const OnlinePlayers::Result& result);
    void Render();
    bool OnKeyPress(CKeyboard* keyboard);
    bool OnMouseClick(CMouse* mouse);
    bool OnMouseScroll(CMouse* mouse);
}
