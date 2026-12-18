# PTEU Season 3

Windows client and server source code, shared C++ definitions and project fixes.

| Directory | Contents |
| --- | --- |
| Server | Visual Studio server solution and login and game server code |
| game | Visual Studio client solution and UI, quest and gameplay code |
| shared | Common types, packets, items and quests |
| .local | Source for extensions, version-specific patches, regression tests and SQL changes |

## Recent fixes

- The Tier 3 trial tracks weapon progress and class-specific monster objectives.
- The reward extension handles the five-day weapon and ring trial and the health reward.
- Tier 3 reward messages use the correct chat function during hand-in and reconnect.
- Guarded item timer saves accept zero affected rows while preserving SQL error reporting.

## Build notes

Open Server/server.sln and game/game.sln with the Visual Studio Win32 C++ toolchain. Supply the external SDK and library dependencies separately, including DirectX headers and x86 libraries, Boost headers where required, Lua and Discord RPC. The client project expects the DirectX SDK under deps/dks.

The scripts in .local target specific builds. Some require matching original binaries or earlier build outputs, and the SQL changes assume an existing game database schema. Check paths and versions before use. The runtime, game assets, compiled libraries, live settings, database backups and player records are excluded.
