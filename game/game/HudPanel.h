#pragma once

// Common controls for the in-game panels drawn above the HUD.
namespace HudPanel
{
const DWORD gold = 0xFFFFD997, pale = 0xFFF0F4F5, muted = 0xFFC1D4DF, mint = 0xFF81E7BC;
const DWORD cardColor = 0xFF152736, rowColor = 0xFF1E3547, rowHover = 0xFF284A5E, trackColor = 0xFF0B1722;
inline bool Hover(Rectangle2D box) { return MOUSEHANDLER->GetPosition()->Inside(box); }

inline bool MouseDown()
{
    return (GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON) & 0x8000) != 0;
}

inline void Fill(Rectangle2D r, DWORD color)
{
    GRAPHICENGINE->DrawRectangle2D(r, color);
}

inline void Label(Rectangle2D r, const char* text, DWORD color, bool center = false, bool heading = false)
{
    RECT rect = { r.iX, r.iY, r.iX + r.iWidth, r.iY + r.iHeight };
    // Keep the legacy D3DXFont flags. DT_NOPREFIX and DT_END_ELLIPSIS suppress text here.
    static const int font = FONTHANDLER->CreateFont("Arial", 16, 0, FALSE, FALSE, -1);
    static const int title = FONTHANDLER->CreateFont("Arial", 19, 0, FALSE, TRUE, -1);
    FONTHANDLER->Draw(heading ? title : font, rect, text, -1, DT_SINGLELINE | DT_VCENTER |
        (center ? DT_CENTER : DT_LEFT), color);
}

inline void Rounded(Rectangle2D r, DWORD color)
{
    Fill({r.iX + 2, r.iY, r.iWidth - 4, 1}, color);
    Fill({r.iX + 1, r.iY + 1, r.iWidth - 2, 1}, color);
    Fill({r.iX, r.iY + 2, r.iWidth, r.iHeight - 4}, color);
    Fill({r.iX + 1, r.iY + r.iHeight - 2, r.iWidth - 2, 1}, color);
    Fill({r.iX + 2, r.iY + r.iHeight - 1, r.iWidth - 4, 1}, color);
}

inline void Caption(Rectangle2D r, const char* text, DWORD color = muted, int align = DT_LEFT)
{
    static const int font = FONTHANDLER->CreateFont("Arial", 14, 0, FALSE, FALSE, -1);
    RECT rect = { r.iX, r.iY, r.iX + r.iWidth, r.iY + r.iHeight };
    FONTHANDLER->Draw(font, rect, text, -1, DT_SINGLELINE | DT_VCENTER | align, color);
}

inline void Card(Rectangle2D r, const char* title, const char* note = nullptr)
{
    Rounded(r, cardColor);
    Label({r.iX + 12, r.iY + 6, r.iWidth - 24, 22}, title, gold);
    if (note) Caption({r.iX + 12, r.iY + 6, r.iWidth - 24, 22}, note, muted, DT_RIGHT);
}

inline void Chip(Rectangle2D r, const char* text, bool active, bool enabled = true)
{
    Rounded(r, enabled && Hover(r) ? 0xFF406075 : active ? 0xFF1F6A5C : 0xFF2B4659);
    Caption(r, text, !enabled && !active ? 0xFF6F8794 : active ? mint : pale, DT_CENTER);
}

// Drop shadow, gold border, body and the header band behind the title and tabs.
inline void Frame(Rectangle2D r, int header)
{
    Fill({r.iX + 5, r.iY + 6, r.iWidth, r.iHeight}, 0x80000000);
    Fill(r, 0xFFAD8A52);
    Fill({r.iX + 1, r.iY + 1, r.iWidth - 2, r.iHeight - 2}, 0xFC0E1B27);
    Fill({r.iX + 2, r.iY + 2, r.iWidth - 4, header}, 0xFF172E3E);
}

inline Rectangle2D CloseButton(Rectangle2D r) { return {r.iX + r.iWidth - 38, r.iY + 9, 26, 26}; }

inline void TabButton(Rectangle2D box, const char* text, bool selected)
{
    if (selected || Hover(box)) Fill(box, selected ? 0xFF21465A : 0xFF1D3A4C);
    Label(box, text, selected ? mint : pale, true);
    if (selected) Fill({box.iX, box.iY + box.iHeight - 3, box.iWidth, 3}, mint);
}

// Party Finder and the party roster share one reference per class.
inline UI::Image* portraits[11] = {};

inline void Portrait(int job, int x, int y)
{
    if (job < 1 || job >= _countof(portraits)) return;
    auto& icon = portraits[job];
    if (!icon)
    {
        const char* name = GetCharacterClassStringByFlag(CharacterClassToClassFlag((ECharacterClass)job));
        icon = UI::ImageLoader::LoadImage("game\\images\\UI\\hud\\party\\%s.png", name);
    }
    if (icon && icon->GetTexture() && icon->GetWidth())
        UI::ImageRender::Render(icon->GetTexture(), x, y, icon->GetWidth(), icon->GetHeight(),
            0, 0, 0xFFFFFFFF, 34.0f / icon->GetWidth());
}

inline void Button(Rectangle2D box, const char* text, bool active = false, DWORD color = pale)
{
    Rounded(box, Hover(box) ? 0xFF406075 : active ? 0xFF245653 : 0xFF243D50);
    Label(box, text, color, true);
}

}
