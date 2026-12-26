# Priston Tale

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
- Sea of Abyss 2 can be reached from level 115. Its gate is at the giant clam in the lower right of Abyss of the Sea. The client now loads the same map model as the server.
- At level 20, learn all four Tier 1 skills and speak to Raymon in Pillai. He assigns one of two solo trials. Regular quests may stay active.
  - Molly gives you an Empty Bottle for Royal Jelly. Collect **9 Honey** from BeeDogs in Forest of Spirits.
  - Blacksmith Defrain gives you an Empty Bottle for Hair Growth Spray. Collect **7 Oil** from Devilish Trees in Forest of Spirits.
  - Count ingredients in the quest inventory. There is no kill quota. At Arcane Moriph, place the bottle in the equipment slot and exactly the requested ingredients in the sheltom slots. Use Item Aging. An incorrect recipe leaves the items in place for another attempt.
  - Give the result to Molly or Defrain and press **OK**. The Quest Book automatically points you back to Raymon. Speak to him to rank up. If the bottle is missing or you cancelled the recipe, speak to that NPC again. Characters who completed the former BeeDog hunt resume at Molly.
  - The [GameDB seed](db/GameDB.sql) includes both routes and the shared promotion in quest IDs 5021 through 5025. Existing characters keep their progress.
- The level 60 Tier 4 trial includes two hunts, a Royal Amulet and a private duel. Accepting the duel starts the fight. Verkan and Raymon show the conclusion in the arena. Confirming it completes the promotion and returns the character to town.
- The Tier 3 trial tracks weapon progress and class-specific monster objectives.
- The reward extension handles the five-day weapon and ring trial and the health reward.
- Tier 3 reward messages use the correct chat function during hand-in and reconnect.
- Guarded item timer saves accept zero affected rows while preserving SQL error reporting.

## Server address

Players connect to the host name in `game/game/ServerAddress.h`, now `pristontale.servegame.com`. The client uses that address for the login and game servers and ignores the local addresses in the servers' `server.ini`. Changing the host name needs a new `game.dll` for every player.

Forward TCP ports 10009 (login) and 10007 (game) to the server PC. Never forward the SQL Server port.

To play on the server PC, put `Server=127.0.0.1` under `[Login]` in `game.ini`, because many routers cannot reach their own public address. Leave that line out of the client you give to players.

## Client for players

`python game/BuildPlayerClient.py` builds `bin/PlayerClient/PristonTale-Setup.exe`, the whole game with the launcher. Upload it where players download it. After that it is not needed on the PC. It needs Inno Setup 6 (`winget install JRSoftware.InnoSetup`) and a built launcher in `PristonTale-Launcher` beside this repository. The script is `game/PlayerClient.iss`.

Players install it once. After changing `Client`, open `Publish Update.cmd` in the launcher folder: launchers then download only the changed files. An older installer still works, because its launcher fetches the rest. Build a new one now and then, so new players download less.

`Client` itself is only read. Accounts, characters, logs, backups, modelling tools and the local `Server` line are left out.

The installer is in English and Portuguese and needs no administrator rights. It installs DirectX only when `d3dx9_43.dll` is missing, and Windows then asks for permission. Its shortcuts open the launcher, and `Game.exe` opened directly does the same. Running a newer installer updates the game and keeps the player's `game.ini`. Uninstalling removes the game and the launcher but keeps screenshots.

## Account Creator

Open `Server-Files\AccountCreator.exe` to create a game account on `.\PTPRISTON`. The tool uses your Windows permissions for UserDB. Run `Server\BuildAccountCreator.cmd` to rebuild it.

The default is a regular player. GM 1 moderators use `/activategm` in game. GM 2, GM 3 and administrator (GM 4) permissions activate at login. Staff accounts require confirmation. Existing accounts cannot be overwritten.

## Inventory rarity colors

Each item in the bags and equipment slots has a background in its rarity color: green for uncommon, blue for rare, purple for epic and orange for legendary. Common items stay plain. The red "cannot use" and the hover highlights are drawn over it. The colors come from `rarityColors` in `shared/item.h`.

## Quest Book and Friends & Party

Click the bottom Quest icon or press **Q** to toggle the Quest Book. The bottom Friends & Party icon and **D** open the same panel. It starts on Friends when solo and Party when grouped. Tabs show how many friends and clan members are online and the party size. Drag the header to move the panel.

- **Online** lists visible players on the same game server, highest level first, with your own place in the list. Click a class portrait to show one class and click it again to show all. **Near my level** keeps players within ten levels of you. Hidden game masters are not listed. The list refreshes every five seconds.
- **Friends** shows class portraits, online status, whispers and invitations for nearby players. Select a player in the world to send a friend request. Invite is dimmed while the player is not on your map. Removing a friend asks for confirmation.
- **Party** shows members, classes, levels, HP and MP. Open Party Finder or leave the party here. Leaders can also change mode, transfer leadership, remove a member or disband.
- **Recent** shows recent whispers with class portraits. **Clan** shows clan members and online status. Both tabs let you send friend requests.

**Add Friend** sends a request to a player on the same game server. The other player has 15 seconds to answer. Choosing **Yes** saves each name on the other player's local friends list. Declines and timeouts leave both lists unchanged. Existing friends are preserved. Each player can have one outstanding request at a time.

**Remove** asks for confirmation and removes the friendship from both lists. An offline player receives the change when they reconnect. A new mutual acceptance clears any pending removal for the pair.

Deploy the updated client and game server together. If an existing UserDB lacks the table, run only the `CREATE TABLE dbo.[FriendRemoval]` block in `db/UserDB.sql`. Fresh installs include it. The server looks up offline portraits from the existing character records. An initial appears while the class is unknown.

Use the mouse wheel or page arrows for longer lists. Press **D**, **Esc** or the close button to dismiss the panel.

## Clans

Press **D → Clan** to manage membership. Only the Clan Master NPC offers **Create clan** and **Disband**. Creation costs **500,000 gold** from your inventory. Failed creations and disbanding cost nothing. There is no level requirement. Choose a unique name of 3 to 16 ASCII letters or digits. The creator becomes the leader. The existing ClanList account field limits leader account names to 20 characters.

- **Invite player** takes a character name. You can also select **Clan** on a player's target menu. Both players must be online on the same game server. The recipient has 15 seconds to answer. Leaving the server cancels the invitation.
- **Upload emblem** lets the leader choose a PNG, JPEG or BMP up to 4 MiB and 2048 × 2048 pixels. Use a square picture. The client scales it to 32 × 32 and sends 4,096 bytes of pixels. The server stores them in ClanDB. The original file, metadata and path stay on the player's computer. Clans without an upload use the bundled `default.bmp`. Character selection uses the original clan row above the character name. In game, **Show Name Above Head** displays a 16-pixel emblem beside the clan tag and centers your name underneath. **Show Frame Above Head** toggles the border and background.
- The roster supports 100 members. Online status reflects the current game server. Use **Whisper**, **Add friend** or the Clan chat tab to stay in touch. **Promote** transfers leadership. **Kick** removes a member. Both actions require confirmation and work with offline members.
- Members can **Leave clan**. A leader must transfer leadership to leave, or collect outstanding rewards and **Disband** as the last member. Leave the clan before deleting a character.

### Installation

Clans use the existing game connection and SQL Server. No clan web service, port 80, IIS, ASP or PHP is needed. Build Win32 **Release** in `game/game.sln` and **GameServer** and **Login** in `Server/server.sln`. Back up the existing DLLs and databases and stop both servers and the client before deployment.

| Build output | Local destination |
| --- | --- |
| `bin/Game/game.dll` | `Client/game.dll` |
| `game/assets/hud/*.png` | `Client/game/images/hud` |
| `game/assets/clan/default.bmp` | `Client/game/images/clan/default.bmp` |
| `bin/Server/server.dll` | `Server-Files/game-server/server.dll` |
| `Server/data/server.dll` | `Server-Files/login-server/server.dll` |

Follow the [database setup](#database) for a fresh installation. When loading individual database scripts, create `UserDB` before `ClanDB` on the same SQL Server instance.

The game SQL login needs access to both databases and permission to execute `ClanDB.dbo.ChangeClan`. Membership uses `UserDB.dbo.CharacterInfo.ClanID` linked to `ClanDB.dbo.ClanList.ID`. The public code used in game is `ClanList.IconID`. Bellatra still reads `CL`, so the procedure maintains compatible rows there. The server no longer imports memberships from `UL` on the basis of a matching name. On older installations, reconcile any memberships recorded only in `UL` against verified accounts before rollout. Historical clan names stay reserved. Leaders can reupload old emblems.

## Party Finder

Open the group icon just left of Auto Play. The list on the left shows each party's name, leader, level, map, mode, minimum level and member count. Filter it by map or search for a party or leader name. Parties you cannot join are dimmed. Select one to see its description, the levels that can join and its members on the right. Use the arrows or the mouse wheel to change pages.

**Create party** lists you or the party you lead. Choose a name, a description, a minimum level and Normal or Hunt mode. The mode is applied to your party. Closing the panel keeps the listing active. **Edit listing** changes it and **Stop recruiting** withdraws it. Full parties, non-leaders, hidden characters and players blocking party requests are excluded. Listings end on disconnect or game server restart.

A solo recruiter who accepts an invitation from another solo player leads the new party. Ordinary invitations still give leadership to the inviter. Joining an existing party preserves its leader.

The panel refreshes every five seconds. Choose **Join** to ask the leader, or **Invite** when you lead a party and the listed player is alone. The usual party rules apply, including six members and a maximum level gap of ten. The server also checks the minimum level. Deploy the client and game server together.

Party Finder, Social and Auto Play can be dragged by their title bar. They share the frame, buttons and icons in `game/assets/hud`. The images are original and drawn at their display size by `make_art.py`, which needs Python with NumPy, SciPy and Pillow.

### Hunt Mode loot

With two or more party members, the killer's Hunt Mode grants one extra drop roll and applies GameDB.dbo.RarityChanceMod type 5 to eligible regular monster equipment. Boss and event Mimic rarity rules stay separate. With base rates of 70/20/7/2.5/0.5 percent, the Hunt distribution is 60/25/10/4/1 percent from Common to Legendary. For a fresh database without type 5, add the modifier below and run `/rarity_update` after deploying the updated game server.

```sql
IF NOT EXISTS (SELECT 1 FROM GameDB.dbo.RarityChanceMod WHERE [Type] = 5)
    INSERT GameDB.dbo.RarityChanceMod ([Type], ModCommon, ModUncommon, ModRare, ModEpic, ModLegendary)
    VALUES (5, 0.857142857143, 1.25, 1.428571428571, 1.6, 2);
```

## Dex

Click the red book beside the Premium Shop icon in the upper right to open the Dex. At 1024x768 the book is below the Party Finder icon. The window can be dragged by its title bar and closes with **Esc**.

- **Maps** lists every map that has monsters or NPCs. A map stays grey until the character visits it. A visited map shows its picture, monsters and NPCs. The first page follows the road from Ricarten on the left and the road from Pillai on the right, up to Ruinen Village. The maps after it are in order of entry level. The order is the `route` list in `game/game/Dex.cpp`.
- **Monsters** lists every monster that lives on those maps. A monster stays grey until the character defeats it. The details show its stats, its drops with the chance per kill, and the maps where it lives. Grey monsters only show where they live.
- **Items** lists the items of the game with its requirements and stat ranges, the monsters that drop it with the chance per kill, and their maps. Items are never grey. They are grouped into Weapons, Armor, Jewelry and Other, with a second row of filters for the type, such as Swords, Scythes, Bracelets or Rings. Equipment is in order of level and is listed only if a monster drops it. Forces, gems and the Other group list everything. The groups are the `itemTypes` list in `game/game/Dex.cpp`.

Click a map, monster or item in the details to jump to it. Each tab has a search field and filters. The mouse wheel turns the pages and scrolls the details.

Discoveries belong to one character and start with this version. Party members near the killer share the kill, as they do for quests. For a boss, everyone who fought it is credited. Drop chances come from `DropItem` and the drop count of the monster. They leave out Third Eye, Hunt Mode and similar bonuses. The game server reads its tables again every ten minutes, except for those it only loads at start-up.

### Dex installation

1. Run only the `CREATE TABLE dbo.[CharacterDex]` block of `db/UserDB.sql` on an existing UserDB. Fresh installs include it. Without the table the Dex works, but discoveries are lost at logout.
2. Copy `game/assets/hud/dex.png` to `Client/game/images/hud`.
3. Run `python game/assets/dex/make_pictures.py <client folder>`. It needs NumPy and Pillow, takes about half a minute and writes about 490 pictures (17 MB) to `game/images/dex` in the client. The monsters and NPCs are drawn from their own models, and the maps are small copies of the mini maps. Include that folder when you distribute the client.
4. Deploy the matching game server and client together.

## Market

Click the market stall beside the Dex icon in the upper right. The Market only opens in **Ricarten** and **Pillai**; the icon is grey everywhere else. It lists what players sell for **Gold** or **Credits**. Credits are the currency of the Premium Shop. The window can be dragged by its title bar and closes with **Esc**.

- **Items** lists everything for sale in both towns, with search, categories, sorting, and filters for class, rarity, level, price, currency and town. Hover an item to see its stats.
- **Players** lists the open shops.
- **Show on map** marks a shop on the map of its town. **Set waypoint** closes the window and shows an arrow that leads there. The Market does not sell by itself: buy at the shop. Click the seller or the sign in the town, or **Visit shop** once it is close.

### Personal shop

Click **My shop** in the Market, or the personal shop button of the original interface, which now opens the same window. Right-click an item in the inventory to add it, or drop it on a free slot, and set its price. A shop has 30 places. Prices may be written as `250k` or `1.5m`.

- **Open shop** puts the shop where the character stands, at least 60 units from the next one. It stays open for 24 hours. The character cannot walk away while the shop is open. The owner can close the game: the character stays there under the sign, dressed as it was when the shop opened, and keeps selling. After the next login in a town the owner stands at the shop again until it closes, sells out or is closed. Click the character or the sign to visit a shop. Items and prices can be changed while it is open. After it closes, the items stay in it until the owner takes them back.
- **On the Market** shows the items in the Market for a fee of 5% per sale. Credits round up, so the fee is at least 1 Credit, and prices in Credits start at 10. Without it there is no fee, but buyers only find the shop in town.
- **Display only** shows an item without selling it.
- **Sales** lists the last 100 sales. **Clear history** empties the list, except for gold that still waits for the seller. The rows stay in the database with State 3. Credits are paid at once. Gold is paid while the seller's character is in the game and can carry it, so a price cannot be higher than what the character may carry.

Life, mana and stamina potions of every size can be sold. A stack takes one slot, has one price and is bought as a whole. Right-click a stack in the bag to choose how many go to the shop. Quest items, event items and items bound to the character cannot be sold. Items leave the inventory when they go to the shop and are kept in UserDB. A character with items in the shop or Gold waiting cannot be deleted. The rules and numbers are in `shared/Market.h`.

### Market installation

1. Run only the Market block at the end of `db/UserDB.sql` on an existing UserDB, from the comment `-- The Market.` on. It creates `MarketStall`, `MarketItem` and the procedure `MarketBuy`. Fresh installs include it. Without them the Market reports that it is not available. If `MarketStall` exists from an earlier version, add the column for the figure with `ALTER TABLE dbo.MarketStall ADD Look varbinary(64) NULL;`.
2. Copy `market.png`, `panel_market.png`, `button_red.png`, `slot.png`, `gold.png`, `credit.png` and `pin.png` from `game/assets/hud` to `Client/game/images/hud`.
3. Deploy the matching client, login server and game server together.

## Auto Play

Build `game/game.sln` in Release for Win32. With the game closed, copy `bin/Game/game.dll` next to the matching executable in `Client`. Open `Client/Game.exe` directly.

Deploy the matching game server and client together. Copy the PNG files in `game/assets/hud` to `Client/game/images/hud`.

Free accounts share 60 minutes per server calendar day across all characters. An icon beside the active items shows the time left. It is dimmed while Auto Play is off and disappears when the hour is used up. The button is grey then, until midnight. Manual walking pauses both the daily allowance and session clock. Stopping or dying ends time use. The client requests permission before hunting and renews every five seconds. A lost connection can consume up to ten seconds after the last renewal. Level 4 administrator accounts have unlimited access.

### Auto Play item

**Auto Play 12H** (`BI130`) gives one character 12 hours of Auto Play without the daily limit. It is sold in the Premium Store under **Power Ups**, also for 24 and 48 hours, and is used like MP Down: right-click it in the bag and confirm. An icon with the time left appears beside the other active items. The time only runs while Auto Play is hunting. It pauses when Auto Play is off, during a manual walk and in towns, and the icon is dimmed. It takes the place of the icon for the free daily hour, which is not used up meanwhile and comes back when the item ends. Using another one while it is active asks whether to add 12 more hours. The prices are `Value` of codes `bi130`, `bi711` and `bi712` in `GameDB.dbo.CoinShopItem`. GMs can create the item with `/getitem BI130`.

All timed premium items work this way, up to 30 days per item. Every buff is personal. Only one hat or big head and one large phoenix can be active, and a Phoenix Egg adds time to the phoenix you already have. The game server grants the time after the login server confirms that the item was in the bag and removes it, so the client, login server and game server must be updated together.

`GameDB.sql` and `UserDB.sql` include the item. Its client files are separate: with the client closed, run `game\assets\autoplay-item\Install.ps1`. It copies the icons to `Client` and adds the item to `Client\game\items\items.dat`, keeping a backup beside it. Every player needs these files.

### Premium Store

Click the treasure chest beside the Party Finder icon in the upper right to open the store from anywhere. Click it again to close it. It cannot be open together with an NPC shop, personal shop, trade or warehouse. The Item Shop NPCs are disabled in `MapNPC`.

Bought items go straight to the bag. If the selected page is full, the other one is used. Whatever has no room or is too heavy waits at the Item Distributor. A purchase is written to `ItemBox` first and leaves it one item at a time, when the client has room, so anything not sent yet can be collected there.

Items bought here cannot be dropped, also not by GMs, and the game server refuses them too. For premium items from other sources, `CannotDrop` in `ItemList` decides.

The tabs are **Power Ups**, **Utility**, **Respec**, **Costumes** (Men, Women, Unisex), **Hair** and **Hats**. They come from `GameDB.dbo.CoinShopTab`, and the items from `CoinShopItem`. A tab without a parent needs `game\images\coinshop\tabs\<name>.png` and `<name>_.png` in the client, and a category needs the same pair in `categories`. After changing the tables, use `/ReloadCoinShop` as a GM. For testing, an admin (GM level 4) can add credits to their own account with `/getcredits 100000`.

Timed buffs are listed once. Their page has a choice of **12H**, **24H** or **48H** beside the quantity, and the price follows both. Each choice is its own row in `CoinShopItem` with its own code and price. Rows of a tab with the same `Name` and a number in `Hours` become one entry, in `ListOrder`, and the first one is listed. Another number of hours needs `hours<number>.png` and `hours<number>_.png` in the client, drawn by `make_art.py`. The 72 hour potions and Gravity Stone are no longer sold, but the ones players own still work.

The **Buff Pack** at the top of Power Ups gives its buyer the EXP Potion, Third Eye, Auto Play, Vampire Teeth, Mana Aura, MP Down, SP Down and Gravity Stone. It starts at once, so buying several adds up their hours. Time is added to what is left, up to 30 days, and a pack that cannot be activated costs nothing. The packs are in `BuffPack`, their buffs in `BuffPackEffect`, the shop entries that sell them in `BuffPackShopItem` and the sales in `BuffPackLog`. An existing `GameDB` needs these tables from `GameDB.sql` before the servers are updated.

`GameDB.sql` includes the store. The client files are separate: with the client closed, run `game\assets\autoplay-item\Install.ps1` and then `game\assets\coinshop\Install.ps1`. The second one copies the images and adds the 15 new timed items (`BI701` to `BI715`) to `items.dat`, keeping a backup beside it. Every player needs these files.

Click **AUTO PLAY** in the upper right to configure a character. Press **F8** to start or stop a hunt using the saved settings. Starting anchors the hunt to your current position in a PvE area. Settings are saved per character in `game.ini`.

- **Combat** shows attack settings beside the buffs of your class. Skills that are not learned yet are gray, with the level they need. Switch each buff on or off and drag it up or down to set its order. Enabled buffs are numbered from the top, starting at 1. Auto Play casts a buff only when it is not active, in that order, then returns to attacking. Some buffs cancel each other, such as Maximize, Automation, Metal Armor and Physical Absorption. If you enable several of those, only one is kept up, and the highest available one is cast when it ends. The others show **On hold**. **AUTO** picks the learned skill that deals the most damage per cast, for single target and area separately. It uses your attack power, the boost and number of hits in the skill tooltip and its chained skills, following the server formulas. Damage over time, critical chance and cooldown are not counted. While the strongest skill cannot be used, for example without enough mana, the next strongest one takes over. To choose a skill yourself, click the **Single** or **Area** slot and then a skill in the list below it. Click the same skill again to empty the slot. Both slots take any learned skill that is not a buff or a passive. The ones made for the slot come first, then the others, each from the most damage to the least. Each skill is marked **Single**, **Area** or **Effect**. The skill in use has a green border for the single slot and a gold one for the area slot. An area skill in the **Single** slot is used on one monster. A single target skill in the **Area** slot is used when enough monsters stand around the target. Skills whose number of hits is not in the tooltip are listed in `ReadStrikes` in `AutoPlay.cpp`. Without an entry a skill counts as one hit. Basic Attack is the fallback. Learned skills are sorted into single target, area and buff from the skill type and timer icon in `SkillInfo`, the skill categories in `SkillManager` and the damage, radius and width lines of the skill tooltip. A new skill appears once it has those, without a list to maintain in Auto Play. Summons count as buffs. Heals, resurrection and marks that deal no damage are never picked by **AUTO**. Chosen by hand they are used at most every five seconds, with attacks in between, and Healing is cast on yourself. Wizard Trance requires a wand and orb. Area skills cast on the spot, such as Ground Pike or War Cry, are used when enough monsters are in reach, and stuns and slows at most every five seconds. **Use area skill at** goes from 1 to 10 monsters. At 1 the area skill is always used when it reaches the target.
- Auto Play always prioritizes monsters still needed for active quests. Once a monster's quota is met, it loses priority for that objective. If no eligible quest targets are in range, normal hunting continues. The hunting radius, boss setting and quest area still apply.
- **Hunt range** in **Combat** sets one radius for attacks and loot pickup, 300 units by default. The gold circle appears on the ground and minimap while Combat is open. It stays centered where the hunt started or where you last released manual walking.
- **Potions** has a slider for each potion type. Slide it to 0 to turn it off. It uses belt slots 1 to 3 first, then both inventory pages. Each potion triggers below its threshold, with health first, then mana and stamina. Running out never pauses the hunt.
- **Loot** has independent controls for gold, other items and potions. Choose **All**, **None**, or click individual bottles to select potion sizes. **Held** includes the belt and both inventory pages. The three pickup limits apply separately to HP, MP and SP across all sizes. Use **+** and **-** for steps of 10 or hold **Shift** for steps of 1. Zero means no cap. A final stack can exceed the limit because its quantity is unknown before pickup. Collection resumes below the limit. Auto Play puts items straight into the selected inventory page. If an item does not fit, it tries the other page without changing your view. You can still press **E** to switch pages. Auto Play skips drops that do not fit, continues hunting and checks again as capacity frees up. When both bags are full or carry weight is at its limit, only enabled gold pickup continues.
- **Party** has separate **Auto accept** and **Auto invite** switches. Both start off and apply only during a hunt. Auto accept handles direct party requests when game settings allow them. Raid requests and recommendations stay manual. Solo players and leaders with room invite nearby players within the hunt radius and 10 levels, at most once per player per hunt and at least 12 seconds apart.
- **Session** shows elapsed time, changes in EXP and gold, and their hourly rate after the first minute.

The connected client can be minimized. Mouse clicks, keyboard shortcuts and inventory windows keep the hunt running. Hold the left mouse button on the ground to walk manually. The crossed swords switch to a winged boot and **WALK** while hunting is paused. Release to resume hunting around your new position. Use **F8** or **Stop Hunting** to stop manually. Entering town or another restricted area, dying or disconnecting ends the hunt. Changing maps outside manual walking also ends it.

## Skill Bar

Two rows of nine slots above the HUD hold skills, forces, cores, potions and crystals: **F1** to **F9**, and **4** to **0**, **-** and **=** below them. Turn the bar on or off with **Show Skill Bar** in the **Interface** tab of the settings. It is on by default. While it is off, only the F1 to F8 skill shortcuts of the game work.

- **Assign** a skill by dragging it from the skill window onto a slot, or point at it there and press the key of the slot. For an item, pick it up in the bag and click a slot, or point at it and press the key. Passive skills do not fit.
- **Use** a slot with its key or a left click. A skill goes to the right mouse button, or to the left one if it only works there or was assigned with the left button held. A click on the slot chooses the side by the button used, where the skill allows both. An item is used at once. Forces, cores and crystals have the same checks as a right click in the bag and have to be in the bag page that is selected. Potions work from both pages, and those in the belt are used last.
- **Rearrange** by dragging from slot to slot. Drag something off the bar to remove it. Drag the grip on the left to move the bar, unless **Lock User Interface** is on. It keeps its place beside the HUD or the closest edges of the screen at every resolution. When something else needs the space, such as the minimap, the chat, the system menu or an open bag, the bar moves to the closest free place and returns afterwards.
- After a skill is used, its slot flashes and turns dark. The shade clears clockwise with the remaining seconds on top, and the slot flashes again when the skill is ready. An active force shows its remaining time the same way. The number in the corner counts the item in both bags. The gold frame marks the skill on the right mouse button and the blue one the left. Skills that do not work with the equipped weapon are dimmed.

Skills on F1 to F8 are the shortcuts the game already had, so the server saves them with the character. The other slots and the position are saved per character in `game.ini`. An assigned **F8** no longer starts Auto Play. Use the **AUTO PLAY** button, or clear the slot. The keys do nothing while you type in the chat. The code is in `game/game/SkillBar.cpp`.

## Crystal Stacks

Monster crystals of the same kind share one place in the bag, with their number in the corner. New crystals go onto a stack by themselves. Put crystals you already have together by dropping one on another.

- **Move** a stack by picking it up and dropping it somewhere else. You hold one crystal and the rest follows. Hold **Shift** while dropping to separate a single one.
- **Use** one with a right click or the skill bar. Selling, trading, throwing away and the warehouse also take one at a time, and crystals do not stack in those windows.
- A stack holds up to 10. A page has 100 records for its items, so it only has room for 10 crystals beyond the fourth of each stack. After that new stacks stop at four. A page of one kind holds 82 crystals instead of 18.

Every crystal stays an item of its own with its own ids, on the server and in the saves. Only its position is shared, so the server needs no update. With an older client the crystals of a stack lie on top of each other and can be picked up one by one. The code is in `game/game/CrystalStack.cpp`.

## Quests

**Active Quests** on the left side of the screen lists every quest in progress with its objectives. Quests for the current map come first and finished ones show **Ready to hand in**. Select **-** or **+** beside the heading to minimize or restore the list, and drag the heading to move it. Both are saved per character in `game.ini`. Use the mouse wheel when the list is longer than the space available. Left-click a quest to highlight it and start the navigator. Click it again to stop. Right-click it to cancel the quest. The Quest Book opens with **Q**. The first 18 quests also keep their **Q** icon beside the active buffs, with the objectives in its tooltip and right-click to cancel.

The **navigator** is an arrow in the upper middle of the screen with the name of the goal and the distance to it, updated as you walk. It leads to the nearest place where the quest continues: a wanted monster in sight, otherwise a spawn area, or the NPC that takes the finished quest. Monsters appear at random around players, so a spawn area can be empty. The line below then says **None in sight** with the distance to the next area. An area counts as empty after three seconds within 40 metres, and is searched again after 90 seconds. A boss has one place per map, also while it is not there, so the arrow leads straight to it. These places are in `MapServer::SetBossPosition` in `Server/server/mapserver.cpp`. The map is searched before the arrow leads to another one. When the goal is on another map, the arrow leads to the next map on the shortest way and the line below names it. The way uses Warp Gates that your wing and level open. The distance is measured in straight lines between those points, at 25 map units per metre (`UnitsPerMetre` in `game/game/QuestNavigator.cpp`). If there is no known way, the map of the goal is shown without an arrow, with the town to teleport to first when that would help. The selected quest is saved per character in `game.ini`.

Select **Auto pathing** below the arrow to let the character walk to the goal. It finds a way around walls, water and cliffs with the engine's own collision test, crosses into neighbouring maps and uses walk-in portals. While it is on, the route avoids Warp Gates if the goal can be reached on foot. Otherwise the character walks to the Warp Gate, the line below the arrow names the town to choose, and the walk continues after the teleport. It stops beside the NPC or monster and does not talk or attack. Without a monster in sight it looks at each spawn area of the map once and then stops. Clicking on the ground or a target, **Stop pathing**, changing the quest or dying ends it. Monsters in the way are walked around. If a place cannot be reached, a message says so.

**Walk with the minimap:** open the large map with **M** or a click on the small one, then right-click a place. The character walks there around walls, water and cliffs, also into a neighbouring map that is on the picture. A gold ring marks the place. A place that cannot be reached, such as a roof or a mountain, leads to the closest spot. Another right-click changes the place. Clicking on the ground or a target, **Stop pathing**, Auto Play or dying ends it. It does not use Warp Gates, and it does not start while Auto Play is running. Drag with the left button to move the map.

**Auto pathing with Auto Play** hunts for the tracked quest. Turn on both, in any order. Auto Play then only attacks the monsters the quest still needs. It walks on when others attack, and only fights back when it cannot move for three seconds or health is below 35%. When none is left, the character goes to the next monster in sight or the next spawn area, and starts over after the last one. The hunting radius moves along. Clicking on the ground only pauses both. When the goal is reached and the loot is picked up, the character goes on with the next quest in the list that still needs monsters. Quests that need a teleport come last. After the last quest Auto Play stops and the character walks to the NPC. The **Quests** tab of Auto Play turns off **Next quest** or **Go to the NPC**. Without the second one the hunt goes on where the last quest ended. Auto Play also pauses while you choose the destination at a Warp Gate. On maps that do not allow Auto Play, such as towns, it pauses and starts again behind them. Stopping Auto Play also stops the walk, and starting it again continues with the same quest until auto pathing is turned off. The time of Auto Play also runs on the way between spawn areas.

The places come from the game server (`QuestList`, `MapNPC`, `MapMonster` and `MapSpawnPoint` in `GameDB`), so the client and game server must be updated together. The server reads quest and NPC changes again after five minutes.

Daily quests from map NPCs can be active at the same time. Talk to the NPC and choose **Accept all available quests**, or pick them one by one. The menu shows which ones are in progress, ready or done. A character can have 75 active quests. This limit is `MAX_QUESTPACKETDATA` in `shared/packets.h` and changes the packet layout, so the client, login server and game server must be updated together.

## Dependencies

The Visual Studio projects target MSVC v145 and Windows SDK 10.0.22621.0. Use Win32 for Server/server.sln and game/game.sln. Lua and Discord RPC link libraries are in game/game. The playable game client and prebuilt server runtime are excluded.

## Database

Use a fresh, dedicated SQL Server 2025 instance. From the repository root run the following with an account allowed to create databases. Replace PTPRISTON with your instance name.

~~~powershell
sqlcmd -S ".\PTPRISTON" -E -b -f 65001 -i db\CreateDatabases.sql
~~~

The script uses SQLCMD includes and stops if any target database already exists. It creates ClanDB, EventDB, GameDB, ItemDB, LogDB, ServerDB, SkillDBNew and UserDB. The expected table counts are in db/manifest.json. Create your own SQL login and configure access separately. Live credentials, accounts, characters, logs and backups are excluded.

The fresh install includes native clans and emblem storage, Raymon's level 20 promotion alongside regular quests, the Tier 4 trial, classic skill order and the daily Auto Play allowance. Deploy the matching client, login server and game server builds together.
