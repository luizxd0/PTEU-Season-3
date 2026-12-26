#include "stdafx.h"
#include "LaunchGame.h"
#include <Shellapi.h>
#include "LoginDigest.h"
#include "SocketGame.h"

CLaunchGame::CLaunchGame()
{

}

BOOL CLaunchGame::IsVMWare()
{
	BOOL rc = TRUE;

	__try
	{
		__asm
		{
			push   edx
				push   ecx
				push   ebx

				mov    eax, 'VMXh'
				mov    ebx, 0			// any value but not the MAGIC VALUE
				mov    ecx, 10			// get VMWare version
				mov    edx, 'VX'		// port number

				in     eax, dx			// read port
										// on return EAX returns the VERSION
				cmp    ebx, 'VMXh'		// is it a reply from VMWare?
				setz[ rc ]				// set return value

				pop    ebx
				pop    ecx
				pop    edx
		}
	}
	__except ( EXCEPTION_EXECUTE_HANDLER )
	{
		rc = FALSE;
	}

	return rc;
}

// IsInsideVPC's exception filter
DWORD __forceinline IsInsideVPC_exceptionFilter( LPEXCEPTION_POINTERS ep )
{
	PCONTEXT ctx = ep->ContextRecord;

	ctx->Ebx = -1;								// Not running VPC
	ctx->Eip += 4;								// skip past the "call VPC" opcodes
	return EXCEPTION_CONTINUE_EXECUTION;
};

BOOL CLaunchGame::IsVirtualPC()
{
	BOOL rc = FALSE;

	__try
	{
		_asm push ebx
		_asm mov  ebx, 0 // It will stay ZERO if VPC is running
		_asm mov  eax, 1 // VPC function number

		// call VPC 
		_asm __emit 0Fh
		_asm __emit 3Fh
		_asm __emit 07h
		_asm __emit 0Bh

		_asm test ebx, ebx
		_asm setz[ rc ]
			_asm pop ebx
	}
	// The except block shouldn't get triggered if VPC is running!!
	__except ( IsInsideVPC_exceptionFilter( GetExceptionInformation() ) )
	{
	}

	return rc;
}

// The launcher passes the time and its digest. Must match ticket() in the launcher's main.rs.
// This stops shortcuts and old habits. Clients that are really out of date are refused by the
// server, which compares GAME_VERSION.
static BOOL HasLauncherTicket()
{
	char szTicket[ 128 ] = { 0 };
	const DWORD dwLength = GetEnvironmentVariableA( "PRISTON_TICKET", szTicket, _countof( szTicket ) );
	SetEnvironmentVariableA( "PRISTON_TICKET", NULL );

	char * pszDigest = strchr( szTicket, '-' );
	if ( dwLength == 0 || dwLength >= _countof( szTicket ) || pszDigest == NULL )
		return FALSE;
	*pszDigest++ = 0;

	char szExpected[ 65 ] = { 0 };
	LoginProtocol::WriteDigest( szExpected, "PristonLauncher:", szTicket );
	const long long iAge = _time64( NULL ) - _atoi64( szTicket );
	return _stricmp( szExpected, pszDigest ) == 0 && iAge >= -120 && iAge <= 120;
}

void CLaunchGame::OpenGameHandler( char * Args )
{
#ifndef _DEBUG
	// A client that plays on its own computer is the server owner's and needs no launcher.
	if ( HasLauncherTicket() || SocketGame::GetServerAddress().compare( 0, 4, "127." ) == 0 )
		return;

	char szLauncher[ MAX_PATH ] = { 0 };
	DWORD dwSize = sizeof( szLauncher );
	const BOOL bFound = RegGetValueA( HKEY_CURRENT_USER, "Software\\PristonLauncher", "Path", RRF_RT_REG_SZ, NULL, szLauncher, &dwSize ) == ERROR_SUCCESS;
	if ( !bFound || (INT_PTR)ShellExecuteA( NULL, "open", szLauncher, NULL, NULL, SW_SHOWNORMAL ) <= 32 )
		MessageBoxA( NULL, "Please open the game with the Priston Server launcher.\nAbra o jogo pelo launcher do Priston Server.", GAME_NAME, MB_OK | MB_ICONINFORMATION );
	ExitProcess( 0 );
#endif
}

CLaunchGame::~CLaunchGame()
{
}
