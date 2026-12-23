#include "stdafx.h"
#include "FriendClient.h"
#include "ManageWindow.h"

int iImageFriendOff		= -1;
int iImageClanFriendOff = -1;

int * CManageWindow::piHorScroll = (int*)0x03911EAC;
char * CManageWindow::pszaClanMembers = (char *)0x03AFACA0, * CManageWindow::pszaFriends = (char *)0x0390ED70;
bool CManageWindow::baClanMemberStatus[MAX_CLANMEMBERS], CManageWindow::baFriendStatus[MAX_FRIENDS];
DWORD CManageWindow::dwMemberStatusTimer = 0;

namespace
{
	// Visible rows and the periodic roster scan share one request per slot.
	constexpr DWORD FriendStatusIntervalMs = 2000;
	DWORD lastFriendCheck[MAX_FRIENDS] = {};
}

void CManageWindow::Init()
{
	iImageClanFriendOff = (int)LOADBMPPT( "game\\images\\UI\\hud\\offline.bmp" );
	iImageFriendOff		= (int)LOADBMPPT( "game\\images\\UI\\hud\\offchatf.bmp" );

}

// The executable owns the rosters. Keep the mapped object's layout unchanged.
const char * CManageWindow::FriendName(int i) const
{
	return pszaFriends + i * 32;
}

const char * CManageWindow::ClanName(int i) const
{
	return pszaClanMembers + i * 30;
}

const char * CManageWindow::RecentName(int i) const
{
	return reinterpret_cast<const char *>(this) + 0xA2BC + i * 128;
}

int CManageWindow::FindFriend(const char * name) const
{
	for (int i = 0; i < MAX_FRIENDS; ++i)
		if (_strnicmp(FriendName(i), name, 32) == 0)
			return i;
	return -1;
}

void CManageWindow::RefreshFriendStatus(int index)
{
	if (index < 0 || index >= MAX_FRIENDS)
		return;

	const DWORD now = TICKCOUNT;
	if (lastFriendCheck[index] && now - lastFriendCheck[index] < FriendStatusIntervalMs)
		return;

	const char * name = FriendName(index);
	if (!*name || strnlen(name, 32) == 32 || !SOCKETL || !SOCKETL->bConnected)
		return;

	PacketUserOnline packet{};
	packet.iLength = sizeof(packet);
	packet.iHeader = PKTHDR_UserOnline;
	packet.iType = 1;
	packet.iID = index;
	STRINGCOPY(packet.szName, name);
	lastFriendCheck[index] = now;
	SENDPACKETL(&packet, TRUE);
}

int CManageWindow::SaveAcceptedFriend(const char * name)
{
	if (!name || !*name || strnlen(name, 32) == 32 || !_stricmp(name, UNITDATA->GetName()))
		return -1;
	int index = FindFriend(name);
	if (index >= 0)
		return index;

	// The server confirmed consent. Persist through the client's original friend store.
	CALLT_WITH_ARG1(0x005A57E0, 0x039114D0, (DWORD)name);
	index = FindFriend(name);
	if (index >= 0)
	{
		baFriendStatus[index] = false;
		lastFriendCheck[index] = 0;
		RefreshFriendStatus(index);
	}
	return index;
}

void CManageWindow::RemoveFriend(const char * name)
{
	const int index = FindFriend(name);
	if (index < 0)
		return;

	// Delete and save the friends subpage. Its native slots shift left on removal.
	CALLT_WITH_ARG2(0x005A32F0, (DWORD)this, MANAGEWINDOWSUBPAGE_Friends, index);
	CALLT_WITH_ARG1(0x005A3010, (DWORD)this, MANAGEWINDOWSUBPAGE_Friends);
	for (int i = index; i + 1 < MAX_FRIENDS; ++i)
	{
		baFriendStatus[i] = baFriendStatus[i + 1];
		lastFriendCheck[i] = lastFriendCheck[i + 1];
	}
	baFriendStatus[MAX_FRIENDS - 1] = false;
	lastFriendCheck[MAX_FRIENDS - 1] = 0;
}

void CManageWindow::RenderClanMemberStatus()
{

	int l_iPosListX = DXGraphicEngine::GetWidthBackBuffer();
	int l_iPosListY = DXGraphicEngine::GetHeightBackBuffer();

	for( int j = 0, i = (*ClanManageWindow::piScroll); i < ((*ClanManageWindow::piScroll) + 8); i++, j++ )
	{
		if( i >= MAX_CLANMEMBERS )
			break;

		char * pszClanMember = pszaClanMembers + (i * 30);

		if( pszClanMember[0] == 0 )
			continue;

		if ( !baClanMemberStatus[i] )
		{
			DRAWBMP( l_iPosListX - 181, l_iPosListY - 395 + (j * 20), (EXESurfaceOld*)iImageClanFriendOff, 0, 0, 16, 16, TRUE );
		}
	}
}
void CManageWindow::RenderFriendStatus()
{
	int l_iPosListX = DXGraphicEngine::GetWidthBackBuffer();
	int l_iPosListY = DXGraphicEngine::GetHeightBackBuffer();

	int k = 0;
	for( int j = 0, i = iFriendListStartIndex; i < iFriendListEndIndex; i++, j++ )
	{
		if( (i >= MAX_FRIENDS) || (i >= iFriendListNumFriends) )
			break;

		if ( !baFriendStatus[i] )
		{
			if ( (*(BOOL*)0x0039109F4) && ((*(DWORD*)0x0039109F0)-3) == i )
			{
				k++;
				continue;
			}

			DRAWBMP( l_iPosListX - 184, l_iPosListY - 392 + (k * 20), (EXESurfaceOld*)iImageFriendOff, 0, 0, 16, 16, TRUE );
			k++;
		}
	}
}

void CManageWindow::PHUserStatus( struct PacketUserOnline * psPacket )
{
	if ( psPacket->iType == 0 )
	{
		if ( psPacket->iID >= 0 && psPacket->iID < MAX_CLANMEMBERS &&
			 _strnicmp(ClanName(psPacket->iID), psPacket->szName, 30) == 0 )
			baClanMemberStatus[psPacket->iID] = psPacket->bOnline ? true : false;
	}
	else
	{
		if ( psPacket->iID >= 0 && psPacket->iID < MAX_FRIENDS &&
			 _strnicmp(FriendName(psPacket->iID), psPacket->szName, 32) == 0 )
			baFriendStatus[psPacket->iID] = psPacket->bOnline ? true : false;
	}
}


void CManageWindow::UpdateClanIcons()
{
	if ( Game::GetGameMode() != GAMEMODE_InGame )
		return;

	char szServerName[64] = { 0 };
	STRINGFORMAT ( szServerName, "%s", (char *)( 0x038FEF40 + ( ( *(int *)0x4B06960 - 1 ) * 0x68 ) ) );


	char szPath[MAX_PATH];
	char szClanID[32];

	ClanInfo * psClanInfo = (ClanInfo*)0x03AA4608;

	for ( int i = 0; i < 500; i++ )
	{
		ClanInfo * ps = &psClanInfo[i];

		if ( ps->iStatus == 2 )
		{
			if ( ps->psTexture16 == NULL )
			{
				STRINGFORMAT( szClanID, "10_%06d", ps->sHeader.dwClanTextureNum - 1000000000 );
				STRINGFORMAT( szPath, "save\\clanDATA\\%s\\%s_16.bmp", szServerName, szClanID );
				ps->psTexture16 = LOADBMPPT( szPath );
				if ( ps->psTexture16 == NULL )
					ps->iStatus = 0;
			}
			if ( ps->psTexture32 == NULL )
			{
				STRINGFORMAT( szClanID, "10_%06d", ps->sHeader.dwClanTextureNum - 1000000000 );
				STRINGFORMAT( szPath, "save\\clanDATA\\%s\\%s.bmp", szServerName, szClanID );
				ps->psTexture32 = LOADBMPPT( szPath );
				if ( ps->psTexture32 == NULL )
					ps->iStatus = 0;
			}
		}
	}

	if ( UNITDATA && READDWORD( 0x03B18BC4 ) == 0 && READDWORD( 0x03B18BC0 ) != 0 && UNITDATA->sCharacterData.iClanID != 0 )
	{
		STRINGFORMAT( szClanID, "10_%06d", UNITDATA->sCharacterData.iClanID - 1000000000 );
		STRINGFORMAT( szPath, "save\\clanDATA\\%s\\%s.bmp", szServerName, szClanID );
		WRITEDWORD( 0x03B18BC4, (DWORD)LOADBMPPT( szPath ) );
	}
}

void CManageWindow::Tick()
{
	FriendClient::Sync();
	if ( Game::GetGameMode() == GAMEMODE_InGame && TICKCOUNT > CManageWindow::dwMemberStatusTimer )
	{
		for ( int i = 0; i < MAX_CLANMEMBERS; i++ )
		{
			char * pszClanMember = pszaClanMembers + (i * 30);

			if( pszClanMember[0] == 0 )
				continue;

			PacketUserOnline sPacket;
			sPacket.iLength = sizeof( PacketUserOnline );
			sPacket.iHeader = PKTHDR_UserOnline;
			sPacket.iType = 0;
			sPacket.iID = i;
			STRINGCOPY( sPacket.szName, pszClanMember );
			SENDPACKETL( &sPacket, TRUE );
		}
		for ( int i = 0; i < MAX_FRIENDS; i++ )
			RefreshFriendStatus(i);
		CManageWindow::dwMemberStatusTimer = TICKCOUNT + TIMER_STATUSWAIT;
	}
}

BOOL * ClanManageWindow::pbOpen = (BOOL *)0x03B1D478;
int * ClanManageWindow::piScroll = (int *)0x03ACA968;
int * ClanManageWindow::piPosition = (int *)0x03911EAC;
