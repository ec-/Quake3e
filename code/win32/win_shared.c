/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Quake III Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/

#include "../qcommon/q_shared.h"
#include "../qcommon/qcommon.h"
#include "win_local.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <direct.h>
#include <io.h>
#include <conio.h>
#include <intrin.h>

/*
================
Sys_Milliseconds
================
*/
int Sys_Milliseconds( void )
{
	static qboolean	initialized = qfalse;
	static DWORD sys_timeBase;
	int	sys_curtime;

	if ( !initialized ) {
		sys_timeBase = timeGetTime();
		initialized = qtrue;
	}

	sys_curtime = timeGetTime() - sys_timeBase;

	return sys_curtime;
}


/*
================
Sys_RandomBytes
================
*/
qboolean Sys_RandomBytes( byte *string, int len )
{
	HCRYPTPROV  prov;

	if( !CryptAcquireContext( &prov, NULL, NULL,
		PROV_RSA_FULL, CRYPT_VERIFYCONTEXT ) )  {

		return qfalse;
	}

	if( !CryptGenRandom( prov, len, (BYTE *)string ) )  {
		CryptReleaseContext( prov, 0 );
		return qfalse;
	}
	CryptReleaseContext( prov, 0 );
	return qtrue;
}


#ifdef UNICODE
LPWSTR AtoW( const char *s ) 
{
	static WCHAR buffer[MAXPRINTMSG*2];
	MultiByteToWideChar( CP_ACP, 0, s, strlen( s ) + 1, (LPWSTR) buffer, ARRAYSIZE( buffer ) );
	return buffer;
}

const char *WtoA( const LPWSTR s ) 
{
	static char buffer[MAXPRINTMSG*2];
	WideCharToMultiByte( CP_ACP, 0, s, -1, buffer, ARRAYSIZE( buffer ), NULL, NULL );
	return buffer;
}
#endif


/*
================
Sys_DefaultHomePath
================
*/
const char *Sys_DefaultHomePath( void ) 
{
#ifdef USE_PROFILES
	TCHAR szPath[MAX_PATH];
	static char path[MAX_OSPATH];
	FARPROC qSHGetFolderPath;
	HMODULE shfolder = LoadLibrary("shfolder.dll");
	
	if(shfolder == NULL) {
		Com_Printf("Unable to load SHFolder.dll\n");
		return NULL;
	}

	qSHGetFolderPath = GetProcAddress(shfolder, "SHGetFolderPathA");
	if(qSHGetFolderPath == NULL)
	{
		Com_Printf("Unable to find SHGetFolderPath in SHFolder.dll\n");
		FreeLibrary(shfolder);
		return NULL;
	}

	if( !SUCCEEDED( qSHGetFolderPath( NULL, CSIDL_APPDATA,
		NULL, 0, szPath ) ) )
	{
		Com_Printf("Unable to detect CSIDL_APPDATA\n");
		FreeLibrary(shfolder);
		return NULL;
	}
	Q_strncpyz( path, szPath, sizeof(path) );
	Q_strcat( path, sizeof(path), "\\Quake3" );
	FreeLibrary(shfolder);
	if( !CreateDirectory( path, NULL ) )
	{
		if( GetLastError() != ERROR_ALREADY_EXISTS )
		{
			Com_Printf("Unable to create directory \"%s\"\n", path);
			return NULL;
		}
	}
	return path;
#else
    return NULL;
#endif
}


/*
================
Sys_SteamPath
================
*/
const char *Sys_SteamPath( void )
{
	static char steamPath[ MAX_OSPATH ];
	static qboolean checked = qfalse;

	if ( checked )
		return steamPath;

	checked = qtrue;

#if defined(STEAMPATH_NAME) || defined(STEAMPATH_APPID)
	{
		TCHAR regPath[ MAX_OSPATH ];
		HKEY steamRegKey;
		DWORD pathLen = 0, regType;
		qboolean finishPath = qfalse;

		regPath[0] = 0;

#ifdef STEAMPATH_APPID
		// Assuming Steam is a 32-bit app
		if ( !regPath[0] && RegOpenKeyEx( HKEY_LOCAL_MACHINE, AtoW( "SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Steam App " STEAMPATH_APPID ), 0, KEY_QUERY_VALUE | KEY_WOW64_32KEY, &steamRegKey ) == ERROR_SUCCESS )
		{
			pathLen = sizeof( regPath );
			if ( RegQueryValueEx( steamRegKey, AtoW( "InstallLocation" ), NULL, &regType, (LPBYTE)regPath, &pathLen ) != ERROR_SUCCESS ||
				( regType != REG_SZ && regType != REG_EXPAND_SZ ) )
				regPath[0] = 0;

			RegCloseKey( steamRegKey );
		}

#ifdef STEAMPATH_NAME
		if ( !regPath[0] && RegOpenKeyEx( HKEY_CURRENT_USER, AtoW( "Software\\Valve\\Steam" ), 0, KEY_QUERY_VALUE, &steamRegKey ) == ERROR_SUCCESS )
		{
			pathLen = sizeof( regPath );
			if ( RegQueryValueEx( steamRegKey, AtoW( "SteamPath" ), NULL, &regType, (LPBYTE)regPath, &pathLen ) != ERROR_SUCCESS ||
				( regType != REG_SZ && regType != REG_EXPAND_SZ ) ) {
				pathLen = sizeof( regPath );
				if ( RegQueryValueEx( steamRegKey, AtoW( "InstallPath" ), NULL, &regType, (LPBYTE)regPath, &pathLen ) != ERROR_SUCCESS ||
					( regType != REG_SZ && regType != REG_EXPAND_SZ ) )
					regPath[0] = 0;
			}

			if ( regPath[0] )
				finishPath = qtrue;

			RegCloseKey( steamRegKey );
		}
#endif

		if ( regPath[0] )
		{
			DWORD charLen = pathLen / sizeof( TCHAR );
			if ( charLen >= ARRAY_LEN( regPath ) )
				charLen = ARRAY_LEN( regPath ) - 1;
			regPath[ charLen ] = 0;

#ifdef UNICODE
			Q_strncpyz( steamPath, WtoA( regPath ), sizeof( steamPath ) );
#else
			Q_strncpyz( steamPath, regPath, sizeof( steamPath ) );
#endif
			if ( finishPath )
				Q_strcat( steamPath, sizeof( steamPath ), "\\SteamApps\\common\\" STEAMPATH_NAME );
		}
#endif
	}
#endif

	return steamPath;
}


/*
================
Sys_GogPath
================
*/
const char *Sys_GogPath( void )
{
	static char gogPath[ MAX_OSPATH ];
	static qboolean checked = qfalse;
	static const char *const gogSubKeys[] = {
		"SOFTWARE\\GOG.com\\Games\\1441704920", // Quake III Arena
		"SOFTWARE\\GOG.com\\Games\\1441705056"  // Quake III: Team Arena
	};
	TCHAR regPath[ MAX_OSPATH ];
	HKEY gogRegKey;
	DWORD pathLen = 0, regType;
	int i;

	if ( checked )
		return gogPath;

	checked = qtrue;

	for ( i = 0; i < ARRAY_LEN( gogSubKeys ); i++ )
	{
		regPath[0] = 0;
		if ( RegOpenKeyEx( HKEY_LOCAL_MACHINE, AtoW( gogSubKeys[i] ), 0, KEY_QUERY_VALUE | KEY_WOW64_32KEY, &gogRegKey ) == ERROR_SUCCESS )
		{
			pathLen = sizeof( regPath );
			if ( RegQueryValueEx( gogRegKey, AtoW( "path" ), NULL, &regType, (LPBYTE)regPath, &pathLen ) != ERROR_SUCCESS ||
				( regType != REG_SZ && regType != REG_EXPAND_SZ ) )
			{
				pathLen = sizeof( regPath );
				if ( RegQueryValueEx( gogRegKey, AtoW( "PATH" ), NULL, &regType, (LPBYTE)regPath, &pathLen ) != ERROR_SUCCESS ||
					( regType != REG_SZ && regType != REG_EXPAND_SZ ) )
					regPath[0] = 0;
			}

			RegCloseKey( gogRegKey );

			if ( regPath[0] )
			{
				DWORD charLen = pathLen / sizeof( TCHAR );
				if ( charLen >= ARRAY_LEN( regPath ) )
					charLen = ARRAY_LEN( regPath ) - 1;
				regPath[ charLen ] = 0;

#ifdef UNICODE
				Q_strncpyz( gogPath, WtoA( regPath ), sizeof( gogPath ) );
#else
				Q_strncpyz( gogPath, regPath, sizeof( gogPath ) );
#endif
				break;
			}
		}
	}

	return gogPath;
}


/*
================
Sys_SetAffinityMask
================
*/
#ifdef USE_AFFINITY_MASK
static HANDLE hCurrentProcess = 0;

uint64_t Sys_GetAffinityMask( void )
{
	DWORD_PTR dwProcessAffinityMask;
	DWORD_PTR dwSystemAffinityMask;

	if ( hCurrentProcess == 0 )	{
		hCurrentProcess = GetCurrentProcess();
	}

	if ( GetProcessAffinityMask( hCurrentProcess, &dwProcessAffinityMask, &dwSystemAffinityMask ) )	{
		return (uint64_t)dwProcessAffinityMask;
	}

	return 0;
}


qboolean Sys_SetAffinityMask( const uint64_t mask )
{
	DWORD_PTR dwProcessAffinityMask = (DWORD_PTR)mask;

	if ( hCurrentProcess == 0 ) {
		hCurrentProcess = GetCurrentProcess();
	}

	if ( SetProcessAffinityMask( hCurrentProcess, dwProcessAffinityMask ) )	{
		//Sleep( 0 );
		return qtrue;
	}

	return qfalse;
}
#endif // USE_AFFINITY_MASK
