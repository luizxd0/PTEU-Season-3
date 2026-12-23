#pragma once

// Common controls for the in-game panels drawn above the HUD.
namespace HudPanel
{
const DWORD gold = 0xFFFFD997, pale = 0xFFF0F4F5, muted = 0xFFC1D4DF, mint = 0xFF81E7BC;
inline bool Hover(Rectangle2D box) { return MOUSEHANDLER->GetPosition()->Inside(box); }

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
    Fill(box, Hover(box) ? 0xFF406075 : active ? 0xFF245653 : 0xFF243D50);
    Label(box, text, color, true);
}

}
