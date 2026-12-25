#pragma once

#include <map>
#include <vector>
#include "BuffPacks.h"

static char * pszaNotAllowedNamesChangeNick[]
{
	"[gm]",
	"[adm]",
	"sandurr",
	"realmpt",
	"gm-",
	"adm-",
	"gamemaster"
};

struct WorldBuffEffect
{
	int													iExpPercent = 0;
	int													iPremiumItemID = 0;
	int													iPremiumTimerType = 0;
};

struct WorldBuffDef
{
	int													iBuffID = 0;
	char												szName[64] = { 0 };
	int													iDurationMinutes = 0;
	std::vector<WorldBuffEffect>						vEffects;
};

struct WorldBuffPurchase
{
	int													iBuffID = 0;
	BOOL												bGlobal = FALSE;
};

class CCoinShopHandler
{
protected:
	class CCoinShop										* pcCoinShop = NULL;

	int													iChangeNickPrice = 0;
	int													iAgingRecoveryPrice = 0;

	std::map<int, WorldBuffDef>							mWorldBuffDefs;
	std::map<int, WorldBuffPurchase>					mWorldBuffShop;
	int													iWorldBuffExpPercent = 0;
	BOOL												bWorldBuffExpCacheValid = FALSE;
	DWORD												dwWorldBuffExpCacheTick = 0;

	BuffPacks::Purchases								cBuffPackPurchases;

	struct ActiveWorldBuff
	{
		int												iItemID;
		int												iTimerType;
		int												iSeconds;
	};

	int													GetWorldBuffTimeLeft( int iBuffID );
	BOOL												SaveWorldBuffActive( const WorldBuffDef & sBuff, int iSeconds, const char * pszAccount );
	void												LogWorldBuff( const WorldBuffDef & sBuff, BOOL bGlobal, const char * pszAccount, const char * pszCharacter, int iQuantity, int iPrice );
	int													BuyBuffPack( User * pcUser, const WorldBuffDef & sBuff, BOOL bGlobal, int iQuantity, int iPrice, int iItemID, int iTabID );
	BuffPacks::EStatus									GrantBuffPack( int iObjectID, int iCharacterID, int iBuffID, int iQuantity );
	std::vector<ActiveWorldBuff>						GetActiveWorldBuffs();
	void												ApplyWorldBuffs( User * pcUser, const std::vector<ActiveWorldBuff> & vActive );
	void												ApplyWorldBuffsOnline();

public:
	CCoinShopHandler();
	virtual ~CCoinShopHandler();

	void												SQLCoinLog( char * pszAccountName, char * pszDescription );

	void												LoadCoinShop( int iCoinShopID = -1 );

	void												LoadWorldBuffShop();

	int													GetWorldBuffExpPercent();

	const WorldBuffDef *								GetWorldBuffDef( int iBuffID );

	void												HandleBuffPack( class SocketData * pcSender, BuffPacks::GrantPacket * psPacket );

	void												ApplyWorldBuffsOnLogin( User * pcUser );

	void												Init();

	int													GetCoinAmount( char * pszAccountName );

	int													GetCoinTradeAmount( char * pszAccountName );

	int													GetBulkValue( CCoinShopItem * pcItem, int iQuantity );

	int													UseCoin( char * pszAccountName, int iCoinAmount );
	
	void												AddTradeCoin( char * pszAccountName, int iCoinAmount );
	int													AddCoin( char * pszAccountName, int iCoinAmount );
	int													HasCoinAmount( char * pszAccountName, int iCoinAmount );

	BOOL												PerfectizeItem( User * pcUser, struct PacketCoinServiceBuy * psPacket );
	BOOL												ItemSwapper( User * pcUser, struct PacketCoinServiceBuy * psPacket );
	BOOL												ChangeNick( User * pcUser, struct PacketCoinServiceBuy * psPacket );
	BOOL												AgingRecovery( User * pcUser, struct PacketCoinServiceBuy * psPacket );
	BOOL												ChangeClass( User * pcUser, struct PacketCoinServiceBuy * psPacket );

	void												ProcessPacket( User * pcUser, PacketCoinServiceBuy * psPacket );
	void												ProcessPacket( User * pcUser, struct PacketCoinShopNPC * psPacket );
	void												ProcessPacket( User * pcUser, struct PacketCoinAmount * psPacket );
	void												ProcessPacket( User * pcUser, struct PacketCoinOpenTab * psPacket );
	void												ProcessPacket( User * pcUser, struct PacketCoinTab * psPacket );
	void												ProcessPacket( User * pcUser, struct PacketCoinItemData * psPacket );

	void												HandlePacket( User * pcUser, struct PacketCoinShopNPC * psPacket );
	void												HandlePacket( User * pcUser, struct PacketCoinOpenTab * psPacket );
	void												HandlePacket( User * pcUser, struct PacketCoinAmount * psPacket );
	void												HandlePacket( User * pcUser, struct PacketCoinOpenItemData * psPacket );
	void												HandlePacket( User * pcUser, struct PacketCoinBuy * psPacket );
	void												HandlePacket( User * pcUser, struct PacketCoinServiceBuy * psPacket );

	void												HandlePacket( User * pcUser, struct PacketTradeCoinSet * psPacket );

};

