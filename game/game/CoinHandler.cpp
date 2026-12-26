#include "stdafx.h"
#include "CoinHandler.h"
#include "AutoPlay.h"


CCoinHandler::CCoinHandler()
{
	pcCoinShopWindow = new CCoinShopWindow();
}


CCoinHandler::~CCoinHandler()
{
	SAFE_DELETE( pcCoinShopWindow );
}

void CCoinHandler::Init()
{
	pcCoinShopWindow->Init();
}

void CCoinHandler::Render()
{
	pcCoinShopWindow->Render();
}

void CCoinHandler::OpenCoinShopNPC()
{
	if ( !pcCoinShopWindow->IsOpen() )
	{
		// Get Coin Amount
		PacketCoinAmount sPacketCoinAmount;
		ZeroMemory( &sPacketCoinAmount, sizeof( PacketCoinAmount ) );
		ProcessPacket( &sPacketCoinAmount );

		// Open Coin Shop
		PacketCoinShopNPC sPacketNPC;
		ZeroMemory( &sPacketNPC, sizeof( PacketCoinShopNPC ) );
		ProcessPacket( &sPacketNPC );
	}
}

void CCoinHandler::ProcessPacket( struct PacketCoinShopNPC * psPacket )
{
	psPacket->iLength = sizeof( PacketCoinShopNPC );
	psPacket->iHeader = PKTHDR_CoinShopNPC;
	SENDPACKETL( psPacket );
}

void CCoinHandler::ProcessPacket( struct PacketCoinAmount * psPacket )
{
	psPacket->iLength = sizeof( PacketCoinAmount );
	psPacket->iHeader = PKTHDR_CoinShopAmount;
	SENDPACKETL( psPacket );
}

void CCoinHandler::ProcessPacket( struct PacketCoinOpenTab * psPacket )
{
	psPacket->iLength = sizeof( PacketCoinOpenTab );
	psPacket->iHeader = PKTHDR_CoinShopOpenTab;
	SENDPACKETL( psPacket );
}

void CCoinHandler::ProcessPacket( struct PacketCoinOpenItemData * psPacket )
{
	psPacket->iLength = sizeof( PacketCoinOpenItemData );
	psPacket->iHeader = PKTHDR_CoinShopOpenItemData;
	SENDPACKETL( psPacket );
}

void CCoinHandler::ProcessPacket( struct PacketCoinBuy * psPacket )
{
	psPacket->iLength = sizeof( PacketCoinBuy );
	psPacket->iHeader = PKTHDR_CoinShopBuy;
	SENDPACKETL( psPacket );
}

void CCoinHandler::ProcessPacket( PacketCoinServiceBuy * psPacket )
{
	psPacket->iLength = sizeof( PacketCoinServiceBuy );
	psPacket->iHeader = PKTHDR_CoinServiceBuy;
	SENDPACKETL( psPacket, TRUE );
}

void CCoinHandler::HandlePacket( struct PacketCoinShopNPC * psPacket )
{
	// First Packet?
	if ( psPacket->IsFirst() )
	{
		// Recreate coin shop
		SAFE_DELETE( pcCoinShop );
		pcCoinShop = new CCoinShop( psPacket->iID );
		pcCoinShop->SetName( psPacket->szName );
		pcCoinShop->SetMessage( psPacket->szMessage );
		pcCoinShop->SetDiscount( psPacket->iDiscount );
	}

	// Add Tabs
	for ( int i = 0; i < psPacket->iTabs; i++ )
	{
		PacketCoinShopNPC::Tab * psTab	= psPacket->aTabs + i;
		CCoinShopTab * pcTab			= new CCoinShopTab( psTab->iID, psTab->szName, psTab->iParentTabID, psTab->iBulk, psTab->iMaxBulk );
		pcTab->SetDiscount( psTab->iDiscount );

		// Child Tab?
		if ( pcTab->GetParentTabID() != 0 )
		{
			// Add to parent
			CCoinShopTab * pcParentTab = pcCoinShop->GetTabByID( pcTab->GetParentTabID() );

			if ( pcParentTab )
				pcParentTab->AddChildTab( pcTab );
		}
		else
		{
			// Add Tab to CoinShop
			pcCoinShop->AddTab( pcTab );
		}
	}

	if ( psPacket->IsOnly() )
	{
		// Build Window
		pcCoinShopWindow->Load( pcCoinShop );

		// Open Window
		pcCoinShopWindow->Open();
	}
}

void CCoinHandler::HandlePacket( struct PacketCoinAmount * psPacket )
{
	ACCOUNTHANDLER->SetCoinAmount( psPacket->iCoinAmount );
	COINHANDLER->GetWindow()->SetCoinAmount( ACCOUNTHANDLER->GetCoinAmount() );
}

void CCoinHandler::HandlePacket( struct PacketCoinTab * psPacket )
{
	//Only show Right Window if there are Items
	if( psPacket->iItems > 0 )
	{

		//Get the Coin Shop Tab
		CCoinShopTab * pcTab = pcCoinShop->GetTabByID( psPacket->iID );

		if( !pcTab )
		{
			ChatGame::AddChatBoxText( "Tab error!" );
			return;
		}

		//Is this the first of multiple PacketCoinTabs?
		if( psPacket->IsFirst() )
		{
			//Clear Items from Tab
			pcTab->ClearItems();
		}

		//Add Items to the Coin Shop Tab
		for( int i = 0; i < psPacket->iItems; i++ )
		{
			PacketCoinTab::Item * pItem = psPacket->aItems + i;

			CCoinShopItem * pcItem = new CCoinShopItem( pItem->iID, pcTab->GetID(), pItem->szName, pItem->szDescription, pItem->szCode, pItem->szImage, pItem->iValue, pItem->iDiscount, pItem->iBulk, pItem->iMaxBulk );
			pcItem->SetHours( pItem->iHours );

			pcTab->AddItem( pcItem );
		}

		//Build the Coin Right Window
		pcCoinShopWindow->Load( pcTab );

	}
	else
	{
		//Only show Right NPC Box if this is the only PacketCoinTab
		if( psPacket->IsOnly() )
		{

		}
	}
}

void CCoinHandler::HandlePacket( struct PacketCoinItemData * psPacket )
{
	pcCoinShopWindow->bItemData = FALSE;
	if ( psPacket->iType == ITEMCOIN_Data )
	{
		pcCoinShopWindow->ClearItemsList();
		CCoinShopTab * pcTab = pcCoinShop->GetTabByID( psPacket->iTabID );
		if ( pcTab )
		{
			CCoinShopItem * pcItem = pcTab->GetItemByID( psPacket->iID );
			if ( pcItem )
			{
				pcCoinShopWindow->bItemData = TRUE;
				CopyMemory( pcCoinShopWindow->GetItemDefinition(), &psPacket->sItemDefinition, sizeof( DefinitionItem ) );

				pcCoinShopWindow->SetItemStatus( pcCoinShopWindow->GetItemDefinition(), pcItem->GetName(), pcItem->GetDescription() );
				pcCoinShopWindow->BuildItemNormal( pcItem, psPacket->bSpec, psPacket->bQuantity );
			}
		}
	}
}

void CCoinHandler::HandlePacket( struct PacketCoinBuy * psPacket )
{
	switch ( psPacket->iReturnCode )
	{
		case 0:
			ChatGame::AddChatBoxText( "> Not enough credits!", CHATCOLOR_Global );
			TITLEBOX( "Not enough credits!" );
			break;

		case 1:
		{
			PLAYMINISOUND( 25 );
			pcCoinShopWindow->ClearQuantity();

			CCoinShopTab * pcTab	= pcCoinShop ? pcCoinShop->GetTabByID( psPacket->iTabID ) : NULL;
			CCoinShopItem * pcItem	= pcTab ? pcTab->GetItemByID( psPacket->iID ) : NULL;
			ItemData * psTable		= pcItem ? ITEMHANDLER->FindItemTableByName( pcItem->GetCode() ) : NULL;

			if ( psTable == NULL )
			{
				ChatGame::AddChatBoxText( "> Item bought! It is waiting at the Item Distributor.", CHATCOLOR_Global );
				TITLEBOX( "Item bought! It is waiting at the Item Distributor." );
				break;
			}

			//A stack of potions is one entry of the item box
			const int iCount	= pcItem->GetIsQuantity() ? max( 1, psPacket->iParam2 ) : 1;
			const bool bStack	= psTable->sBaseItemID.ToItemBase() == ITEMBASE_Potion;

			Delivery sDelivery{};
			sDelivery.iID		= psPacket->iID;
			sDelivery.iTabID	= psPacket->iTabID;
			sDelivery.psTable	= psTable;
			sDelivery.iLeft		= bStack ? 1 : iCount;
			sDelivery.iWeight	= bStack ? iCount : psTable->sItem.iWeight;
			vDeliveries.push_back( sDelivery );
			break;
		}

		//Buff packs, see Server/server/BuffPacks.h
		case 2:
			ChatGame::AddChatBoxText( "> Buff pack activated!", CHATCOLOR_Global );
			TITLEBOX( "Buff pack activated!" );
			PLAYMINISOUND( 25 );
			pcCoinShopWindow->ClearQuantity();
			break;

		case 3:
			ChatGame::AddChatBoxText( "> You cannot have more than 30 days of a buff. No credits were used.", CHATCOLOR_Global );
			TITLEBOX( "You cannot have more than 30 days of a buff. No credits were used." );
			break;

		case 4:
			ChatGame::AddChatBoxText( "> The buff pack cannot be activated right now. No credits were used.", CHATCOLOR_Global );
			TITLEBOX( "The buff pack cannot be activated right now. No credits were used." );
			break;

		case -1:
			ChatGame::AddChatBoxText( "> Tab Error" );
			break;

		case -2:
			ChatGame::AddChatBoxText( "> Item Error" );
			break;

		default:
			break;
	}
	if ( pcCoinShopWindow->IsBuying() )
		pcCoinShopWindow->SetBuying( FALSE );
}

//Why the next item cannot go to the inventory, or NULL
const char * CCoinHandler::DeliveryProblem( const Delivery & sDelivery )
{
	const auto & sWeight = UNITDATA->sCharacterData.sWeight;

	if ( sWeight.sCur + sDelivery.iWeight > sWeight.sMax )
		return "You cannot carry more weight.";

	if ( !CHARACTERGAME->CheckInventorySpace( sDelivery.psTable ) && !AutoPlay::FitsOtherPage( sDelivery.psTable ) )
		return "Your inventory is full.";

	return NULL;
}

//Puts an item in the bag, on either page. It is never equipped or dropped.
BOOL CCoinHandler::PlaceItem( Item & sItem )
{
	ItemData sItemData;
	ZeroMemory( &sItemData, sizeof( sItemData ) );
	if ( !ITEMHANDLER->LoadItemImage( &sItem, &sItemData ) )
		return FALSE;

	ITEMHANDLER->CheckRequireItemToSet( &sItemData );

	BOOL bPlaced = FALSE;
	if ( sItemData.sBaseItemID.ToItemBase() == ITEMBASE_Potion )
		bPlaced = ITEMHANDLER->BackItemToInventory( &sItemData );
	else
	{
		CALLT_WITH_ARG1( 0x004B1130, 0x035EBB20, 2 );	//back from the special items, they share the positions
		bPlaced = CALLT_WITH_ARG1( 0x004BB7B0, 0x035EBB20, (DWORD)&sItemData );
	}

	if ( !bPlaced && !AutoPlay::StoreOnOtherPage( &sItemData ) )
		return FALSE;

	PLAYMINISOUND( sItemData.iInvItemSound );
	ITEMHANDLER->ResetInventoryItemChecksum();
	CHARACTERGAME->UpdateWeight();
	ITEMHANDLER->UpdateItemCharacterStatus();
	SAVE;
	return TRUE;
}

void CCoinHandler::EndDelivery( const char * pszProblem )
{
	const Delivery sDelivery = vDeliveries.front();
	vDeliveries.pop_front();
	dwDeliveryAsked = 0;

	std::string strText;
	if ( sDelivery.iReceived > 0 )
		strText = FormatString( "%d x %s added to your inventory. ", sDelivery.iReceived, sDelivery.psTable->szBaseName );
	if ( pszProblem )
		strText += FormatString( "%s %d x %s waiting at the Item Distributor.", pszProblem, sDelivery.iLeft, sDelivery.psTable->szBaseName );
	if ( strText.empty() )
		return;

	ChatGame::AddChatBoxText( (char*)( "> " + strText ).c_str(), CHATCOLOR_Global );
	TITLEBOX( "%s", strText.c_str() );
}

void CCoinHandler::ReceiveItem( Item & sItem )
{
	if ( AutoPlay::BagBusy() || !PlaceItem( sItem ) )
		vArrived.push_back( sItem );
}

void CCoinHandler::ClearDeliveries()
{
	vDeliveries.clear();
	vArrived.clear();
	dwDeliveryAsked = 0;
}

//Every frame. Items leave the item box only when there is room, so whatever is left can be collected
//from the Item Distributor.
void CCoinHandler::UpdateDeliveries()
{
	if ( vDeliveries.empty() && vArrived.empty() )
		return;

	if ( UNITDATA == NULL || UNITDATA->iID == 0 || AutoPlay::BagBusy() )
		return;

	//The bag was filled while the item was on its way
	if ( !vArrived.empty() )
	{
		static DWORD dwTried = 0;
		if ( TICKCOUNT - dwTried < 500 )
			return;
		dwTried = TICKCOUNT;

		if ( PlaceItem( vArrived.back() ) )
			vArrived.pop_back();
		else
			TITLEBOX( "Make room in your inventory for the item you bought" );
		return;
	}

	Delivery & sDelivery = vDeliveries.front();

	if ( dwDeliveryAsked )
	{
		if ( TICKCOUNT - dwDeliveryAsked > 10000 )
			EndDelivery( "The server did not answer." );
		return;
	}

	if ( const char * pszProblem = DeliveryProblem( sDelivery ) )
	{
		EndDelivery( pszProblem );
		return;
	}

	PacketCoinOpenItemData sPacket;
	sPacket.iLength	= sizeof( sPacket );
	sPacket.iHeader	= PKTHDR_CoinShopDeliver;
	sPacket.iID		= sDelivery.iID;
	sPacket.iTabID	= sDelivery.iTabID;
	SENDPACKETL( &sPacket );
	dwDeliveryAsked = max( (DWORD)1, TICKCOUNT );
}

void CCoinHandler::HandlePacket( PacketCoinDeliver * psPacket )
{
	if ( psPacket->bItem )
		ReceiveItem( psPacket->sItem );

	//An answer after the timeout still brings its item
	if ( vDeliveries.empty() || vDeliveries.front().iID != psPacket->iID )
		return;

	Delivery & sDelivery = vDeliveries.front();
	dwDeliveryAsked = 0;

	if ( psPacket->bItem )
	{
		sDelivery.iReceived++;
		sDelivery.iLeft--;
	}

	if ( !psPacket->bItem || sDelivery.iLeft <= 0 )
		EndDelivery( NULL );
}

void CCoinHandler::HandlePacket( PacketCoinOpenService * psPacket )
{
	switch ( psPacket->iID )
	{
		case ITEMCOIN_ItemPerfect:
			pcCoinShopWindow->ClearItemsList();
			pcCoinShopWindow->BuildPerfectize( TRUE );
			break;
		case ITEMCOIN_ItemSwapper:
			pcCoinShopWindow->ClearItemsList();
			pcCoinShopWindow->BuildSwapper( TRUE );
			break;
		case ITEMCOIN_ChangeNick:
			pcCoinShopWindow->ClearItemsList();
			pcCoinShopWindow->BuildChangeNick( psPacket->iPrice );
			break;
		case ITEMCOIN_ChangeClass:
			pcCoinShopWindow->ClearItemsList();
			pcCoinShopWindow->BuildChangeClass( psPacket->iPrice );
			break;
		default:
			break;
	}
}

void CCoinHandler::HandlePacket( PacketCoinServiceBuy * psPacket )
{
	if ( psPacket->iType == ITEMCOIN_ItemPerfect || psPacket->iType == ITEMCOIN_ItemSwapper ||
		psPacket->iType == ITEMCOIN_ChangeNick || psPacket->iType == ITEMCOIN_AgingRecovery || psPacket->iType == ITEMCOIN_ChangeClass )
		pcCoinShopWindow->HandleItemService( psPacket, &psPacket->ItemPerfect.cItemData );
}

void CCoinHandler::HandlePacket( PacketOpenAgingRecoveryService * psPacket )
{
	if ( psPacket->IsFirst() )
		pcCoinShopWindow->ClearItemsList();

	pcCoinShopWindow->BuildAgingRecovery( psPacket->saData, psPacket->iCount, psPacket->iPrice );
}
