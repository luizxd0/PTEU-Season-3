#include "stdafx.h"
#include "../../shared/MorionPromotion.h"
#include "CAgingWindow.h"


CAgingWindow::CAgingWindow()
{
}


CAgingWindow::~CAgingWindow()
{
}


// The stock failure reply clears both the live and backup aging grids.
// A rejected quest recipe leaves the live grid intact for another attempt.
void CAgingWindow::RetryBottle()
{
	WRITEDWORD(0x036EFD1C, 0);
	WRITEDWORD(0x036EFD20, 0);
	WRITEDWORD(0x036EFC38, 0); // item move lock
	WRITEDWORD(0x036EFD80, 0); // cancel delay
	WRITEDWORD(0x037B7F0C, 0);
	WRITEDWORD(0x037B7EF8, 0);
	WRITEDWORD(0x037B7EF4, 0);
	ZeroMemory(reinterpret_cast<void*>(0x03689A70), sizeof(PacketAgingItem));
}

//Note - this occured AFTER the packet is processed in EXE
void CAgingWindow::HandlePostPacket ( PacketAgingItem * psPacket )
{
	// The original quest inventory rejects products without its legacy quest flag.
	// Use the new quest inventory if the native success handler did not insert it.
	if (psPacket->Result == 3 && psPacket->iLength >= offsetof(PacketAgingItem, SheltomCode))
	{
		auto& item = psPacket->sItem.sItem;
		for (const auto& recipe : MorionPromotion::Recipes)
			if (item.sItemID.ToItemID() == recipe.product &&
				CQUESTGAME->GetQuestInstance()->IsActiveQuest(recipe.delivery) &&
				!ITEMHANDLER->GetItemAmountByCode(recipe.product))
				ITEMHANDLER->HandleQuestItem(&item);
	}

	switch ( psPacket->Result )
	{
		case 1: //-1
		case 2: //-2
			break;
		case 3: //+1
		case 4: //+2
		{
			SKILLMANAGERHANDLER->StartSkillEffectOld ( UNITDATA->sPosition.iX, UNITDATA->sPosition.iY, UNITDATA->sPosition.iZ, 5001 ); //5001 = EFFECTID_AGING
			PLAYMINISOUND ( 25 ); //SIN_SOUND_EAT_POTION2
		}
		break;
		default: break;
	}

	CHARACTERGAME->UpdateWeight ();
	ITEMHANDLER->ValidateInventoryItems ();
	SAVE; //save
}


void CAgingWindow::Open(PacketAgingEvent* psPacket)
{
	bFreeAging = psPacket->bFreeAging;
	bHalfPrice = psPacket->bHalfPrice;
	bNoBreak = psPacket->bNoBreak;

	WINDOW_ISOPEN_AGING = TRUE;
	(*(DWORD*)(0x00CDC4E4)) = bFreeAging || bHalfPrice;

	auto pTextAnnounce = pWindow->GetElement<UI::Text>(TextID_Annouce);
	auto pTextPrice = pWindow->GetElement<UI::Text>(TextID_Price);
	auto pMoneyBox = pWindow->GetElement<UI::ImageBox>(ImageID_MoneyBox);

	if (bFreeAging)
	{
		if (bNoBreak)
		{
			pTextAnnounce->SetText("No aging cost and no item breakage event on!");
		}
		else
		{
			pTextAnnounce->SetText("No aging cost event on!");
		}
	}
	else if (bHalfPrice)
	{
		if (bNoBreak)
		{
			pTextAnnounce->SetText("Half aging cost and no item breakage event on!");
		}
		else
		{
			pTextAnnounce->SetText("Half aging cost event on!");
		}
	}
	else if (bNoBreak)
	{
		pTextAnnounce->SetText("No item breakage event on!");
	}



	if (bHalfPrice)
	{
		pTextPrice->Show();
		pMoneyBox->Show();

		UpdateItemPrice(0);
	}
	else
	{
		pTextPrice->Hide();
		pMoneyBox->Hide();
	}
}

void CAgingWindow::UpdateItemPrice(int iAgingCost)
{
	if (iAgingCost != iCurrentAgingPrice)
	{
		auto pTextPrice = pWindow->GetElement<UI::Text>(TextID_Price);
		if (pTextPrice)
		{
			pTextPrice->SetText(FormatNumber(iAgingCost));
		}

		iCurrentAgingPrice = iAgingCost;
	}
}

void CAgingWindow::Render()
{
	pWindow->SetPosition( 18 - ( 256 + 128 - READDWORD( 0x367E84C ) ), 88 );

	if ( WINDOW_ISOPEN_AGING )
	{
		auto pTextFailChance = pWindow->GetElement<UI::Text>(TextID_Fail);

		// Set Chance
		if ( (*(BOOL*)(0x03686CD4)) )  //sAgingItem_AgingItem_0__Flag
		{
			DWORD dwCode = 0;
			if ( (*(BOOL*)(0x036897EC)) )
				dwCode = (*(DWORD*)(0x003689838));

			iAging = (int)(*(short*)(0x03686EE4));
			char szChanceFail[32] = { 0 };
			auto* slots = reinterpret_cast<ItemData*>(0x03686C08);
			if (slots[0].sBaseItemID.ToItemID() == ITEMID_QuestEmptyBottle)
			{
				for (const auto& recipe : MorionPromotion::Recipes)
				{
					if (!CQUESTGAME->GetQuestInstance()->IsActiveQuest(recipe.delivery)) continue;
					int count = 0;
					for (int i = 1; i <= 12; ++i)
						if (slots[i].bValid && slots[i].sBaseItemID.ToItemID() == recipe.ingredient) ++count;
					STRINGFORMAT(szChanceFail, "%s: %d/%d", recipe.ingredientName, count, recipe.amount);
				}
			}
			if (!szChanceFail[0])
				STRINGFORMAT( szChanceFail, "Fail Chance: %d%%", dwCode == 0x080B0A00 ? iaAgingChanceFailStone[iAging] : iaAgingChanceFail[iAging] );
			pTextFailChance->SetText( szChanceFail );
		}
		else
		{
			pTextFailChance->SetText( "Fail Chance: 0%" );
			iAging = -1;
		}
	}

	pWindow->Render( 0, 0, GRAPHICENGINE->GetWidthBackBuffer(), GRAPHICENGINE->GetHeightBackBuffer(), 0, 0 );
}

void CAgingWindow::Init()
{
	pWindow = std::make_shared<UI::Window>( Rectangle2D( 18, 88, 320, 208 ) );
	UI::Text_ptr pTextChanceFail = std::make_shared<UI::Text>( Rectangle2D( 20, 176, 156, 24 ) );
	pTextChanceFail->SetID( TextID_Fail );
	pTextChanceFail->SetFont( "Arial", 14, 0, FALSE, FALSE, -1 );
	pTextChanceFail->SetText( "" );
	pWindow->AddElement( pTextChanceFail );

	UI::Text_ptr pTextAnnounce = std::make_shared<UI::Text>(Rectangle2D(18, 2, 200, 24));
	pTextAnnounce->SetID(TextID_Annouce);
	pTextAnnounce->SetFont("Arial", 14, 0, FALSE, FALSE, -1);
	pTextAnnounce->SetText("");
	pWindow->AddElement(pTextAnnounce);

	UI::ImageBox_ptr moneyBoxImg = std::make_shared<UI::ImageBox>(Rectangle2D(181, 176, 100, 23));
	moneyBoxImg->SetID(ImageID_MoneyBox);
	moneyBoxImg->SetImage(UI::ImageLoader::LoadImage("image\\Sinimage\\shopall\\my_money.bmp"));
	moneyBoxImg->Hide();
	pWindow->AddElement(moneyBoxImg);

	UI::Text_ptr pTextPrice = std::make_shared<UI::Text>(Rectangle2D(204, 180, 80, 20));
	pTextPrice->SetID(TextID_Price);
	pTextPrice->SetFont("Arial", 16, 0, FALSE, FALSE, -1);
	pTextPrice->SetText("");
	pTextPrice->Hide();
	pWindow->AddElement(pTextPrice);
}

