# PTEU Season 3

Windows client and server source code, shared C++ definitions and project fixes.

| Directory | Contents |
| --- | --- |
| Server | Visual Studio server solution and login and game server code |
| game | Visual Studio client solution and UI, quest and gameplay code |
| shared | Common types, packets, items and quests |
| deps | Boost headers and DirectX SDK headers and libraries |
| db | Clean SQL Server schemas, game definitions and expected row counts |

## Recent fixes

- Monster drops keep the equipment requirements rolled from the item definitions.
- The level 60 Tier 4 trial includes two hunts, a Royal Amulet and a private duel. Return to Verkan or Raymon to claim the promotion after a kill or concession.
- The Tier 3 trial tracks weapon progress and class-specific monster objectives.
- The reward extension handles the five-day weapon and ring trial and the health reward.
- Tier 3 reward messages use the correct chat function during hand-in and reconnect.
- Guarded item timer saves accept zero affected rows while preserving SQL error reporting.

## Dependencies

The Visual Studio projects target MSVC v145 and Windows SDK 10.0.22621.0. Use Win32 for Server/server.sln and game/game.sln. Lua and Discord RPC link libraries are in game/game. The playable game client and prebuilt server runtime are excluded.

## Database

Use a fresh, dedicated SQL Server 2025 instance. From the repository root run the following with an account allowed to create databases. Replace PTPRISTON with your instance name.

~~~powershell
sqlcmd -S ".\PTPRISTON" -E -b -f 65001 -i db\CreateDatabases.sql
~~~

The script uses SQLCMD includes and stops if any target database already exists. It creates ClanDB, EventDB, GameDB, ItemDB, LogDB, ServerDB, SkillDBNew and UserDB. The expected table counts are in db/manifest.json. Create your own SQL login and configure access separately. Live credentials, accounts, characters, logs and backups are excluded.

### Level 60 quest migration

After creating the databases, run the following command once from the repository root. Use the same SQL Server instance as above. For existing servers, stop both servers and back up GameDB and UserDB first. The migration replaces the old level 60 hunt and restarts unfinished versions at the first hunt. It preserves completed promotions.

~~~powershell
sqlcmd -S ".\PTPRISTON" -E -b -f 65001 -i db\migrations\ApplyTier4.sql
~~~

Skip this step if the Tier 4 trial has already been installed. The two migration scripts run together in one transaction. Deploy the matching client, login server and game server builds together.
