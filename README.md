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
- The level 60 Tier 4 trial includes two hunts, a Royal Amulet and a private duel. Accepting the duel starts the fight. Verkan and Raymon show the conclusion in the arena. Confirming it completes the promotion and returns the character to town.
- The Tier 3 trial tracks weapon progress and class-specific monster objectives.
- The reward extension handles the five-day weapon and ring trial and the health reward.
- Tier 3 reward messages use the correct chat function during hand-in and reconnect.
- Guarded item timer saves accept zero affected rows while preserving SQL error reporting.

## Account Creator

Open `Server-Files\AccountCreator.exe` to create a game account on `.\PTPRISTON`. The tool uses your Windows permissions for UserDB. Run `Server\BuildAccountCreator.cmd` to rebuild it. VIP grants use the Auto Play account table in UserDB.

The default is a regular player. GM 1 moderators use `/activategm` in game. GM 2, GM 3 and administrator (GM 4) permissions activate at login. Staff accounts require confirmation. Grant VIP optionally sets an expiry in server time. Existing accounts cannot be overwritten.

## Auto Play

Build `game/game.sln` in Release for Win32. With the game closed, copy `bin/Game/game.dll` next to the matching executable in `Client`. Open `Client/Game.exe` directly.

Deploy the matching game server and client together. Copy the contents of `game/assets/autoplay` to `Client/game/images/autoplay`. The [crossed swords](https://game-icons.net/1x1/lorc/crossed-swords.html) and [Run](https://game-icons.net/1x1/lorc/run.html) icons by Lorc are licensed under [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/) and tinted by the HUD.

Free accounts share 60 minutes per server calendar day across all characters. The grey button shows the midnight reset when time runs out. Manual walking pauses both the daily allowance and session clock. Stopping or dying ends time use. The client requests permission before hunting and renews every five seconds. A lost connection can consume up to ten seconds after the last renewal. Level 4 administrator accounts and accounts with a future `UserDB.dbo.AutoPlayAccount.VipUntil` (server local time) have unlimited access. A null expiry means no VIP. There is no subscription checkout.

Click **AUTO PLAY** in the upper right to configure a character. Press **F8** to start or stop a hunt using the saved settings. Starting anchors the hunt to your current position in a PvE area. Settings are saved per character in `game.ini`.

- **Combat** shows attack settings beside supported buffs learned by your character. Turn each buff on or off and use the priority arrows to set its order. Auto Play skips active or unavailable buffs, then returns to attacking. Single-target and area skills are chosen from supported learned skills. Basic Attack is the fallback.
- Auto Play always prioritizes monsters still needed for active quests. Once a monster's quota is met, it loses priority for that objective. If no eligible quest targets are in range, normal hunting continues. The hunting radius, boss setting and quest area still apply.
- **Hunt range** in **Combat** sets one radius for attacks and loot pickup. The gold circle appears on the ground and minimap while Combat is open. It stays centered where the hunt started or where you last released manual walking.
- **Potions** uses belt slots 1 to 3 first, then both inventory pages. Each potion triggers below its threshold, with health first, then mana and stamina. Running out never pauses the hunt.
- **Loot** has independent controls for gold, other items and potions. Choose **All**, **None**, or click individual bottles to select potion sizes. **Held** includes the belt and both inventory pages. The three pickup limits apply separately to HP, MP and SP across all sizes. Use **+** and **-** for steps of 10 or hold **Shift** for steps of 1. Zero means no cap. A final stack can exceed the limit because its quantity is unknown before pickup. Collection resumes below the limit. Auto Play puts items straight into the selected inventory page. If an item does not fit, it tries the other page without changing your view. You can still press **E** to switch pages. Your loot filter and weight limit still apply.
- **Party** has separate **Auto accept** and **Auto invite** switches. Both start off and apply only during a hunt. Auto accept handles direct party requests when game settings allow them. Raid requests and recommendations stay manual. Solo players and leaders with room invite nearby players within the hunt radius and 10 levels, at most once per player per hunt and at least 12 seconds apart.
- **Session** shows elapsed time and changes in EXP and gold.

The connected client can be minimized. Mouse clicks, keyboard shortcuts and inventory windows keep the hunt running. Hold the left mouse button on the ground to walk manually. The crossed swords switch to a running figure and **WALK** while hunting is paused. Release to resume hunting around your new position. Use **F8** or **Stop Hunting** to stop manually. Entering town or another restricted area, dying or disconnecting ends the hunt. Changing maps outside manual walking also ends it.

## Dependencies

The Visual Studio projects target MSVC v145 and Windows SDK 10.0.22621.0. Use Win32 for Server/server.sln and game/game.sln. Lua and Discord RPC link libraries are in game/game. The playable game client and prebuilt server runtime are excluded.

## Database

Use a fresh, dedicated SQL Server 2025 instance. From the repository root run the following with an account allowed to create databases. Replace PTPRISTON with your instance name.

~~~powershell
sqlcmd -S ".\PTPRISTON" -E -b -f 65001 -i db\CreateDatabases.sql
~~~

The script uses SQLCMD includes and stops if any target database already exists. It creates ClanDB, EventDB, GameDB, ItemDB, LogDB, ServerDB, SkillDBNew and UserDB. The expected table counts are in db/manifest.json. Create your own SQL login and configure access separately. Live credentials, accounts, characters, logs and backups are excluded.

The fresh install includes the Tier 4 trial, classic skill order and daily Auto Play allowance. Deploy the matching client, login server and game server builds together.
