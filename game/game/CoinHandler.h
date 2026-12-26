#pragma once
#include "CoinShopWindow.h"
#include <deque>

class CCoinHandler
{
protected:
	CCoinShopWindow										* pcCoinShopWindow = NULL;

	class CCoinShop										* pcCoinShop = NULL;

	//Bought items on their way from the item box to the inventory, one at a time
	struct Delivery
	{
		int												iID;
		int												iTabID;
		class ItemData									* psTable;	//entry of the item in items.dat
		int												iLeft;		//entries in the item box
		int												iWeight;	//of one entry
		int												iReceived = 0;
	};
	std::deque<Delivery>								vDeliveries;
	std::vector<struct Item>							vArrived;			//without a place yet
	DWORD												dwDeliveryAsked = 0;	//waiting for the login server

	const char											* DeliveryProblem( const Delivery & sDelivery );
	BOOL												PlaceItem( struct Item & sItem );
	void												EndDelivery( const char * pszProblem );

public:
	CCoinHandler();
	virtual ~CCoinHandler();

	CCoinShopWindow										* GetWindow() { return pcCoinShopWindow; };
	class CCoinShop										* GetCoinShop() { return pcCoinShop; }

	void												Init();

	void												Render();

	void												OpenCoinShopNPC();

	//An item the server has put into the bag
	void												ReceiveItem( struct Item & sItem );
	void												UpdateDeliveries();
	void												ClearDeliveries();

	void												OnBuyCredits();

	void												ProcessPacket( struct PacketCoinShopNPC * psPacket );
	void												ProcessPacket( struct PacketCoinAmount * psPacket );
	void												ProcessPacket( struct PacketCoinOpenTab * psPacket );
	void												ProcessPacket( struct PacketCoinOpenItemData * psPacket );
	void												ProcessPacket( struct PacketCoinBuy * psPacket );
	void												ProcessPacket( struct PacketCoinServiceBuy * psPacket );

	void												HandlePacket( struct PacketCoinShopNPC * psPacket );
	void												HandlePacket( struct PacketCoinAmount * psPacket );
	void												HandlePacket( struct PacketCoinTab * psPacket );
	void												HandlePacket( struct PacketCoinItemData * psPacket );
	void												HandlePacket( struct PacketCoinBuy * psPacket );
	void												HandlePacket( struct PacketCoinDeliver * psPacket );
	void												HandlePacket( struct PacketCoinOpenService * psPacket );
	void												HandlePacket( struct PacketCoinServiceBuy * psPacket );
	void												HandlePacket( struct PacketOpenAgingRecoveryService * psPacket );


};

