#pragma once
#include <map>
#include <string>
#include <vector>
// Include after packets.h, which has no include guard.

// Buff packs of the Premium Store. The login server owns the credits and the game server owns the
// timers, so the login server charges first, asks the game servers to grant the pack, and pays the
// credits back when none of them could.
namespace BuffPacks
{
	enum { MaxSeconds = 60 * 60 * 24 * 30 };

	enum EStatus : int
	{
		STATUS_Request,
		STATUS_Granted,
		STATUS_TooLong,		//a buff would go over MaxSeconds
		STATUS_NotHere,		//the character is not on this game server
	};

	//PacketCoinBuy::iReturnCode, see CCoinHandler::HandlePacket
	enum EReturnCode : int
	{
		RETURNCODE_Activated	= 2,
		RETURNCODE_TooLong		= 3,
		RETURNCODE_Unavailable	= 4,
	};

	//One buff of a pack: the timer it adds to and the item that timer belongs to
	struct Effect
	{
		int						iItemID;
		int						iTimerType;
	};

	struct Pack
	{
		int						iID = 0;
		int						iMinutes = 0;
		std::string				strName;
		std::vector<Effect>		vEffects;
	};

	struct GrantPacket : Packet
	{
		int		iToken;
		int		iObjectID;
		int		iCharacterID;
		int		iPackID;
		int		iQuantity;		//packs bought at once, their time adds up
		EStatus	eStatus;
	};

	struct Purchase
	{
		std::string	strAccount;
		std::string	strCharacter;
		int			iObjectID;
		int			iCharacterID;
		int			iPackID;
		int			iQuantity;
		int			iItemID;
		int			iTabID;
		int			iPrice;
		int			iServers;	//game servers that have not answered yet
	};

	inline bool Fits( DWORD dwLeft, DWORD dwAdded )
	{
		return dwLeft <= MaxSeconds && dwAdded <= MaxSeconds - dwLeft;
	}

	//Paid purchases waiting for a game server
	class Purchases
	{
	public:
		int Open( const Purchase & sPurchase )
		{
			mPending[++iLastToken] = sPurchase;
			return iLastToken;
		}

		//True once, when the answer settles the purchase. Any other answer than granted means a refund.
		bool Settle( int iToken, EStatus eStatus, Purchase & sPurchase )
		{
			auto it = mPending.find( iToken );
			if ( it == mPending.end() || eStatus == STATUS_Request )
				return false;

			if ( eStatus == STATUS_NotHere && --it->second.iServers > 0 )
				return false;

			sPurchase = it->second;
			mPending.erase( it );
			return true;
		}

	private:
		std::map<int, Purchase>	mPending;
		int						iLastToken = 0;
	};
}
