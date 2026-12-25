#pragma once
#include "../../shared/Dex.h"

class CMouse;
class CKeyboard;

namespace Dex
{
    bool IsOpen();
    void Toggle();
    void Close();
    void LeaveWorld();
    void Render();
    void Receive(const Reply& reply);
    bool OnMouseClick(CMouse* mouse);
    bool OnMouseScroll(CMouse* mouse);
    void OnMouseMove(CMouse* mouse);
    bool OnKeyPress(CKeyboard* keyboard);
}
