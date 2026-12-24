#include "stdafx.h"
#include "ClanClient.h"
#include "CCharacterScreen.h"


namespace
{
    struct ClassProfile
    {
        const char * name;
        const char * style;
        const char * description;
    };

    // Face selection slots follow the native creation tables, not ECharacterClass.
    const ClassProfile profiles[2][5] =
    {
        {
            { "Mechanician", "Armor and machines", "Reinforce your armor and charge your weapons with electricity. Later, summon a Metal Golem to fight at your side." },
            { "Fighter", "Axe combat", "Close the distance and drive your axe into a single foe. Chain heavy blows together to bring down tough monsters." },
            { "Pikeman", "Scythe combat", "Sweep your scythe through a crowd or vanish from sight to set up a devastating critical strike." },
            { "Archer", "Bow and falcon", "Scout with your falcon and pick off enemies from afar. Rain arrows on groups before they can reach you." },
            { "Assassin", "Dual daggers", "Slip past your enemies, then strike with both daggers. Use evasion and quick combinations to survive at close range." }
        },
        {
            { "Knight", "Sword and shield", "Stand between your allies and danger. Block attacks with your shield and channel holy power through your sword to fight the undead." },
            { "Atalanta", "Javelin and shield", "Throw javelins from behind your shield. Slow enemies with ice and call down lightning when they gather." },
            { "Priestess", "Healing and lightning", "Restore your companions' health and bring fallen allies back to life. When the party is safe, unleash lightning on nearby enemies." },
            { "Magician", "Elemental magic", "Raise a magical shield and draw enemies close. Eruptions of fire and falling meteors can engulf a whole group at once." },
            { "Shaman", "Spirit magic", "Call on spirits to weaken your enemies and strengthen your party. Summon a guardian to help hold the front line." }
        }
    };

    // face_bigbox2.tga is 256 x 128. The input spans rows 55 through 76.
    struct FacePanel
    {
        int x, y, width, height;
        int X( int u ) const { return x + MulDiv( u, width, 256 ); }
        int Y( int v ) const { return y + MulDiv( v, height, 128 ); }
    } panel = {};

    void __cdecl DrawLowerPanel( int texture, int x, int y, int w, int h, DWORD alpha, int specular )
    {
        panel = { x, y, w, h };
        reinterpret_cast<decltype(&DrawLowerPanel)>( 0x0040A3A0 )( texture, x, y, w, h, alpha, specular );
    }

    BOOL __cdecl DrawNickname( HDC dc, int x, int y, LPCSTR name, int length )
    {
        if ( panel.height > 0 )
        {
            x = panel.X( 76 );
            // Native TextOut subtracts three pixels before drawing the 14px font.
            y = panel.Y( 66 ) - 4;
        }
        return reinterpret_cast<decltype(&DrawNickname)>( 0x00409C30 )( dc, x, y, name, length );
    }

    // Game.exe's character panel (005877E0) draws its own clan row, including
    // the label, icon and text, when the selected slot's flag is 1.
    struct CharacterSlot
    {
        char character[32];
        BYTE appearance[0x264 - 32];
        char clan[256];
        BYTE showClan;
        BYTE padding[3];
        EXESurfaceOld* emblem;
        BYTE stats[0x20];
    };
    static_assert(sizeof(CharacterSlot) == 0x38C && offsetof(CharacterSlot, emblem) == 0x368,
                  "Character panel layout");
    static_assert(offsetof(EXESurfaceOld, sTexture) + offsetof(EXETextureHandle, iWidth) == 0x88,
                  "Native surface layout");

    BOOL __fastcall DrawSelectionPanel( DWORD screen, void* )
    {
        auto draw = reinterpret_cast<BOOL(__thiscall*)(DWORD)>( 0x005877E0 );
        const unsigned index = *reinterpret_cast<const unsigned*>(screen + 0x35940);
        if ( index >= 6 ) return draw(screen);

        auto& slot = reinterpret_cast<CharacterSlot*>(0x038FF358)[index];
        const char* clan = nullptr;
        auto icon = memchr(slot.character, 0, sizeof(slot.character)) ? ClanClient::SelectionBadge(slot.character, &clan) : nullptr;

        // Only lend the texture during this draw. The native cleanup code must
        // never release a surface owned by the login cache.
        char previous[sizeof(slot.clan)];
        memcpy(previous, slot.clan, sizeof(previous));
        const BYTE flag = slot.showClan;
        auto surface = slot.emblem;
        slot.showClan = icon ? 1 : 0;
        slot.emblem = icon;
        if (icon) STRINGCOPY(slot.clan, clan);
        const BOOL result = draw(screen);
        slot.emblem = surface;
        slot.showClan = flag;
        memcpy(slot.clan, previous, sizeof(previous));
        return result;
    }

    template<typename T>
    void RedirectCall( DWORD address, DWORD original, T replacement )
    {
        BYTE * call = reinterpret_cast<BYTE *>( address );
        DWORD offset = 0;
        memcpy( &offset, call + 1, sizeof(offset) );
        if ( *call != 0xE8 || address + 5 + offset != original )
            return;

        DWORD protection;
        if ( VirtualProtect( call, 5, PAGE_EXECUTE_READWRITE, &protection ) )
        {
            offset = reinterpret_cast<DWORD>( replacement ) - address - 5;
            memcpy( call + 1, &offset, sizeof(offset) );
            VirtualProtect( call, 5, protection, &protection );
            FlushInstructionCache( GetCurrentProcess(), call, 5 );
        }
    }

    void DrawProfile( DWORD screen )
    {
        if ( panel.width <= 0 || panel.height <= 0 )
            return;

        const unsigned tribe = *reinterpret_cast<const unsigned *>( screen );
        const unsigned slot = *reinterpret_cast<const unsigned *>( screen + 0x35944 );
        if ( tribe >= 2 || slot >= 5 )
            return;

        const auto & profile = profiles[tribe][slot];
        static const int title = FONTHANDLER->CreateFont( "Georgia", 20, 0, FALSE, TRUE, -1 );
        static const int body = FONTHANDLER->CreateFont( "Arial", 15, 0, FALSE, FALSE, -1 );
        // The upper texture is square, with an ornament across its first 24 rows.
        const int top = panel.y - panel.width + MulDiv( 34, panel.width, 256 );
        RECT heading = { panel.X(30), top, panel.X(225), top + 26 };
        RECT style = { heading.left, top + 27, heading.right, top + 48 };
        RECT text = { panel.X(38), top + 59, panel.X(217), panel.Y(43) };
        FONTHANDLER->Draw( title, heading, profile.name, -1, DT_CENTER | DT_SINGLELINE, 0xFFFFD590 );
        FONTHANDLER->Draw( body, style, profile.style, -1, DT_CENTER | DT_SINGLELINE, 0xFFE6CA9D );
        FONTHANDLER->Draw( body, text, profile.description, -1, DT_WORDBREAK, 0xFFFFF5E5 );
    }
}

CCharacterScreen::CCharacterScreen()
{
	CALLT_WITH_ARG1( 0x005881A0, GetThis(), TRUE );
}


CCharacterScreen::~CCharacterScreen()
{
	CALLT( 0x00589530, GetThis() );
}

BOOL CCharacterScreen::Init()
{
	RedirectCall( 0x0058A8AF, 0x005877E0, &DrawSelectionPanel );
	RedirectCall( 0x0058ABF8, 0x0040A3A0, &DrawLowerPanel );
	RedirectCall( 0x0058B264, 0x00409C30, &DrawNickname );
	CALLT( 0x005882F0, GetThis() );

	Sky::GetInstance()->SetSky( 128 );

	//Store account name
	INI::CReader cReader ( "game.ini" );
	if ( (char *)0x39033E8 )
	{
		cReader.WriteString ( "Game", "LastAccount", (char *)0x39033E8 );
	}

	return TRUE;
}

void CCharacterScreen::Shutdown()
{
	ClanClient::ClearSelection();
}

void CCharacterScreen::Render3D()
{
	Sky::Draw( 0, 0, 0, 0, 0, 0 );

	panel = {};
	CALLT( 0x00589620, GetThis() );
	DrawProfile( GetThis() );
}

void CCharacterScreen::Render2D()
{
}

EScreen CCharacterScreen::Frame()
{
	DWORD dwRet = CALLT( 0x00588710, GetThis() );
	CALLT( 0x00589500, GetThis() );

	SOCKETGAME->PingConnections();

	if ( dwRet == 1 )
	{
		if ( bLoadingTime )
		{
			return SCREEN_World;
		}
	}

	if ( dwRet == 2 )
		return SCREEN_Login;

	if ( dwRet == 3 )
	{
		bLoadingTime = TRUE;
	}

	return SCREEN_Character;
}

void CCharacterScreen::OnMouseMove( CMouse * pcMouse )
{
}

BOOL CCharacterScreen::OnMouseClick( CMouse * pcMouse )
{
	return 0;
}
