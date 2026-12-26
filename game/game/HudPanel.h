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

inline void Outlined(int font, Rectangle2D r, const char* text, DWORD color, int align)
{
    const UINT format = DT_SINGLELINE | align;
    RECT rect = { r.iX + 1, r.iY + 1, r.iX + r.iWidth + 1, r.iY + r.iHeight + 1 };
    FONTHANDLER->Draw(font, rect, text, -1, format, 0xFF000000);
    rect = { r.iX, r.iY, r.iX + r.iWidth, r.iY + r.iHeight };
    FONTHANDLER->Draw(font, rect, text, -1, format, color);
}

inline int TextFont()
{
    static const int font = FONTHANDLER->CreateFont("Arial", 16, 0, FALSE, FALSE, -1);
    return font;
}

inline void Label(Rectangle2D r, const char* text, DWORD color, bool center = false, bool heading = false)
{
    RECT rect = { r.iX, r.iY, r.iX + r.iWidth, r.iY + r.iHeight };
    // Keep the legacy D3DXFont flags. DT_NOPREFIX and DT_END_ELLIPSIS suppress text here.
    const int font = TextFont();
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

// Rows never overlap, so this also works with a translucent color.
inline void RoundedPanel(Rectangle2D r, DWORD color)
{
    static const int inset[] = {5, 3, 2, 1, 1};
    const int radius = _countof(inset);
    for (int i = 0; i < radius; ++i)
    {
        Fill({r.iX + inset[i], r.iY + i, r.iWidth - 2 * inset[i], 1}, color);
        Fill({r.iX + inset[i], r.iY + r.iHeight - 1 - i, r.iWidth - 2 * inset[i], 1}, color);
    }
    Fill({r.iX, r.iY + radius, r.iWidth, r.iHeight - 2 * radius}, color);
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

// Serif titles, matching the ornate frame.
inline int SerifFont(int size)
{
    static const int big = FONTHANDLER->CreateFont("Georgia", 24, 0, FALSE, TRUE, -1);
    static const int normal = FONTHANDLER->CreateFont("Georgia", 17, 0, FALSE, TRUE, -1);
    return size > 20 ? big : normal;
}

inline void Serif(Rectangle2D r, const char* text, DWORD color, int size = 17, int align = DT_LEFT)
{
    RECT rect = { r.iX + 1, r.iY + 1, r.iX + r.iWidth + 1, r.iY + r.iHeight + 1 };
    const UINT format = DT_SINGLELINE | DT_VCENTER | align;
    FONTHANDLER->Draw(SerifFont(size), rect, text, -1, format, (color & 0xFF000000) | 0x000A0604);
    rect = { r.iX, r.iY, r.iX + r.iWidth, r.iY + r.iHeight };
    FONTHANDLER->Draw(SerifFont(size), rect, text, -1, format, color);
}

// Shared artwork, made by game/assets/hud/make_art.py.
enum ArtId { PanelArt, FinderArt, CloseArt, SlateButton, BrownButton, GreenButton, HuntIcon, WalkIcon, PartyIcon, ShopIcon, DexIcon,
    MarketIcon, MarketArt, RedButton, SlotArt, GoldIcon, CreditIcon, PinArt, ArtCount };
inline UI::Image* art[ArtCount] = {};
inline bool artTried[ArtCount] = {};

inline UI::Image* Art(ArtId id)
{
    static const char* files[] = { "panel_720", "panel_820", "close", "button", "button_brown", "button_green",
        "hunt", "walk", "party", "shop", "dex", "market", "panel_market", "button_red", "slot", "gold", "credit", "pin" };
    static_assert(_countof(files) == ArtCount, "One file per ArtId");
    if (!artTried[id])
    {
        artTried[id] = true;
        art[id] = UI::ImageLoader::LoadImage("game\\images\\hud\\%s.png", files[id]);
    }
    return art[id] && art[id]->GetTexture() ? art[id] : nullptr;
}

inline bool DrawArt(ArtId id, int x, int y, DWORD tint = 0xFFFFFFFF)
{
    auto* image = Art(id);
    if (image) UI::ImageRender::Render(image->GetTexture(), x, y, image->GetWidth(), image->GetHeight(), 0, 0, tint);
    return image != nullptr;
}

inline void ReleaseArt()
{
    for (auto& image : art)
    {
        if (image) UI::ImageLoader::DeleteImage(image);
        image = nullptr;
    }
    for (auto& tried : artTried) tried = false;
}

// The crest and corner scrolls reach outside the panel by this much.
const int FrameSide = 26, FrameTop = 62, FrameMargin = 18;

// Ornate border, cloth header band and the title on its plaque.
inline void Frame(Rectangle2D r, const char* title, ArtId id = ArtCount)
{
    if (id == ArtCount) id = r.iWidth == 720 ? PanelArt : FinderArt;
    if (!DrawArt(id, r.iX - FrameSide, r.iY - FrameTop))
    {
        Fill(r, 0xFFAD8A52);
        Fill({r.iX + 1, r.iY + 1, r.iWidth - 2, r.iHeight - 2}, 0xFC0E1B27);
        Fill({r.iX + 2, r.iY + 2, r.iWidth - 4, 42}, 0xFF172E3E);
    }
    // Tabs follow the band directly, so their plaque sits higher.
    Serif({r.iX, r.iY + (id == PanelArt ? -12 : -5), r.iWidth, 48}, title, gold, 24, DT_CENTER);
}

// Keeps a dragged panel on screen together with its title plaque.
inline void KeepVisible(int& x, int& y, int width, int height)
{
    const auto fit = [](int value, int size, int screen, int margin)
    {
        const int room = max(0, screen - size);
        margin = min(margin, room / 2);
        return max(margin, min(value, room - margin));
    };
    x = fit(x, width, RESOLUTION_WIDTH, 0);
    y = fit(y, height, RESOLUTION_HEIGHT, FrameMargin);
}

inline Rectangle2D CloseButton(Rectangle2D r) { return {r.iX + r.iWidth - 38, r.iY + 9, 28, 28}; }

inline void DrawClose(Rectangle2D r)
{
    const auto box = CloseButton(r);
    if (!DrawArt(CloseArt, box.iX, box.iY, Hover(box) ? 0xFFFFFFFF : 0xFFD8D0D0)) Rounded(box, 0xFF8C2A26);
}

// A plate with a metal rim. Only its middle column stretches.
inline void PlateButton(Rectangle2D r, const char* text, ArtId id, bool enabled = true)
{
    const DWORD tint = !enabled ? 0xFF707880 : Hover(r) ? 0xFFFFFFFF : 0xFFD2D2D2;
    if (auto* image = Art(id))
    {
        const int cap = 10, width = image->GetWidth(), height = image->GetHeight();
        const float tall = float(r.iHeight) / height;
        const auto part = [&](int x, int source, int size, float wide)
        {
            UI::ImageRender::Render(image->GetTexture(), x, r.iY, size, height, source, 0, tint, wide, tall, 0.0f);
        };
        part(r.iX, 0, cap, 1.0f);
        part(r.iX + cap, cap, width - 2 * cap, float(r.iWidth - 2 * cap) / (width - 2 * cap));
        part(r.iX + r.iWidth - cap, width - cap, cap, 1.0f);
    }
    else Rounded(r, 0xFF243D50);
    Serif(r, text, enabled ? 0xFFFFF0CF : 0xFF8C9298, 17, DT_CENTER);
}

// Shortens text to a width. Each measurement is a font call, so callers that
// draw every frame should keep the result.
inline std::string Shorten(int font, std::string text, int width)
{
    if (FONTHANDLER->GetWidthText(font, text.c_str(), int(text.size())) <= width) return text;
    while (!text.empty() && FONTHANDLER->GetWidthText(font, (text + "...").c_str(), int(text.size()) + 3) > width)
        text.pop_back();
    while (!text.empty() && text.back() == ' ') text.pop_back();
    return text + "...";
}

inline void TabButton(Rectangle2D box, const char* text, bool selected)
{
    if (selected || Hover(box)) Fill(box, selected ? 0xFF21465A : 0xFF1D3A4C);
    Label(box, text, selected ? mint : pale, true);
    if (selected) Fill({box.iX, box.iY + box.iHeight - 3, box.iWidth, 3}, mint);
}

// Party Finder and the party roster share one reference per class.
inline UI::Image* portraits[11] = {};

inline void Portrait(int job, int x, int y, float width = 34.0f)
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
            0, 0, 0xFFFFFFFF, width / icon->GetWidth());
}

inline void Button(Rectangle2D box, const char* text, bool active = false, DWORD color = pale)
{
    Rounded(box, Hover(box) ? 0xFF406075 : active ? 0xFF245653 : 0xFF243D50);
    Label(box, text, color, true);
}

}
