// Shares the HUD's drawing and hit-test helpers in AutoPlay.cpp.
Rectangle2D FinderBadge() { return {Badge().iX - 50, Badge().iY, 42, 42}; }
Rectangle2D FinderBox() { return {(RESOLUTION_WIDTH - Width) / 2, (RESOLUTION_HEIGHT - 456) / 2, Width, 456}; }

void QueryFinder(int action, int page)
{
    if (!SOCKETG || !SOCKETG->bConnected) return;
    PartyFinder::Request request;
    request.action = action;
    request.page = page;
    finder.lastQuery = TICKCOUNT;
    SENDPACKETG(reinterpret_cast<Packet*>(&request), TRUE);
}

void DrawFinderBadge()
{
    auto b = FinderBadge();
    const DWORD tint = finder.open ? mint : gold;
    Fill(b, 0xFF281B12);
    Fill({b.iX+1,b.iY+1,40,40}, tint);
    Fill({b.iX+2,b.iY+2,38,38}, Hover(b) ? 0xFF40382D : 0xFF18171B);
    if (groupIcon && groupIcon->GetTexture() && groupIcon->GetWidth())
        UI::ImageRender::Render(groupIcon->GetTexture(), b.iX+5, b.iY+5, groupIcon->GetWidth(),
            groupIcon->GetHeight(), 0, 0, tint, 32.0f / groupIcon->GetWidth());
    else Label(b, "PF", tint, true, true);
    if (Hover(b) && !finder.open && !panel)
    {
        Rectangle2D info(b.iX-35,b.iY+46,112,26);
        Fill(info, 0xF0101E2B);
        Label(info, "Party Finder", gold, true);
    }
}

void FinderPanel(bool click)
{
    using namespace PartyFinder;
    const auto box = FinderBox();
    const int x = box.iX, y = box.iY;
    const auto& data = finder.data;
    const int pages = max(1, (data.total + Rows - 1) / Rows);
    const bool listed = data.status == Listed;
    const bool ready = finder.received && TICKCOUNT - finder.lastQuery >= 350;
    auto button = [&](Rectangle2D r, const char* title, bool enabled, bool primary = false)
    {
        if (!click)
        {
            if (enabled) Button(r, title, primary, primary ? mint : pale);
            else { Fill(r, 0xFF192D3A); Label(r, title, 0xFF889BA7, true); }
        }
        return click && enabled && Hover(r);
    };
    if (!click)
    {
        Fill({x+4,y+5,Width,456}, 0x80000000);
        Fill(box, 0xFFAD8A52);
        Fill({x+1,y+1,Width-2,454}, 0xFC101E2B);
        Fill({x+2,y+2,Width-4,40}, 0xFF162C3A);
        Label({x+18,y+5,180,32}, "PARTY FINDER", gold, false, true);
        Label({x+200,y+5,350,32}, "Party requests require a level gap of 10 or less.", muted);
        Label({x+22,y+47,172,26}, "PLAYER", gold);
        Label({x+195,y+47,48,26}, "LV.", gold, true);
        Label({x+252,y+47,96,26}, "CLASS", gold);
        Label({x+360,y+47,165,26}, "MAP", gold);
        Label({x+537,y+47,76,26}, "PARTY", gold, true);
        if (!finder.received || !data.total)
            Label({x+10,y+180,Width-20,44}, !finder.received ?
                (TICKCOUNT - finder.opened > 5500 ? "Waiting for the game server..." : "Looking for parties...") :
                "No open parties yet. Start recruiting to list yourself here.", muted, true);
    }
    if (button(CloseButton(box), "X", true)) { finder.open = false; return; }
    if (button({x+565,y+8,94,28}, "Refresh", TICKCOUNT - finder.lastQuery >= 350))
        QueryFinder(Browse, data.page);
    const auto& party = PARTYHANDLER->GetPartyData();
    for (int i = 0; i < Rows && i + data.page * Rows < data.total; ++i)
    {
        const auto& row = data.rows[i];
        const int top = y + 76 + i * 44;
        const bool self = row.id == profileID;
        const bool level = abs(row.level - UNITDATA->sCharacterData.iLevel) <= 10;
        const bool eligible = !party.iMembersCount || (party.saMembers[0].sData.iID == profileID &&
            party.iMembersCount < MAX_PARTY_MEMBERS && row.members == 1);
        const bool sent = finder.target == row.id && TICKCOUNT - finder.sent < 5000;
        if (!click)
        {
            Fill({x+14,top,Width-28,42}, self ? 0xFF204144 : i % 2 ? 0xFF192F40 : 0xFF152838);
            const char* job = GetCharacterClassStringByFlag(CharacterClassToClassFlag((ECharacterClass)row.job));
            auto& icon = portraits[row.job];
            if (!icon) icon = UI::ImageLoader::LoadImage("game\\images\\UI\\hud\\party\\%s.png", job);
            if (icon && icon->GetTexture() && icon->GetWidth())
                UI::ImageRender::Render(icon->GetTexture(), x+20, top+4, icon->GetWidth(), icon->GetHeight(),
                    0, 0, 0xFFFFFFFF, 34.0f / icon->GetWidth());
            Label({x+62,top,132,42}, row.name, self ? mint : pale);
            Label({x+195,top,48,42}, FormatString("%d", row.level), level ? pale : 0xFFFFAC86, true);
            Label({x+252,top,105,42}, job, pale);
            const char* map = row.map >= 0 && row.map < NUM_MAPS ? pszaMapsName[row.map] : nullptr;
            Label({x+360,top,182,42}, map ? map : "Unknown", muted);
            Label({x+537,top,76,42}, FormatString("%d/%d", row.members, MAX_PARTY_MEMBERS), mint, true);
        }
        const char* action = self ? "You" : sent ? "Sent" : !level ? "Level" : !eligible ? "-" :
            row.members == 1 ? "Invite" : "Request";
        if (button({x+618,top+6,80,30}, action, !self && !sent && level && eligible, true))
        {
            PacketRequestParty request{};
            request.iTargetID = row.id;
            request.eState = PARTYSTATE_None;
            PARTYHANDLER->ProcessPacket(&request);
            finder.target = row.id;
            finder.sent = TICKCOUNT;
        }
    }
    if (button({x+16,y+401,144,36}, listed ? "Stop recruiting" : "Start recruiting",
        ready && (listed || data.status == Available), true))
        QueryFinder(listed ? Remove : List, 0);
    const char* note = listed ? "Your listing stays open when you close this panel." :
        data.status == NotLeader ? "Only the party leader can recruit." :
        data.status == RequestsOff ? "Enable party requests in Game Settings." :
        data.status == Full ? "Your party is full." :
        data.status == Hidden ? "Hidden characters cannot recruit." :
        "Recruiting shares your name, level, class and map.";
    if (!click)
    {
        Label({x+172,y+399,355,40}, note, muted);
        Label({x+575,y+401,85,36}, FormatString("%d / %d", data.page+1, pages), pale, true);
    }
    if (button({x+537,y+401,36,36}, "<", ready && data.page > 0)) QueryFinder(Browse, data.page-1);
    if (button({x+666,y+401,36,36}, ">", ready && data.page+1 < pages)) QueryFinder(Browse, data.page+1);
}
