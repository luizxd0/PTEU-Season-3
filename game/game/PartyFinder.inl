// Shares the HUD's drawing and hit-test helpers in AutoPlay.cpp. Like the other
// panels, one function both draws and handles the click on the same rectangles.
const int FinderWidth = 820, FinderHeight = 520, FinderSplit = 516;

Rectangle2D FinderBadge() { return {Badge().iX - 50, Badge().iY, 42, 42}; }
Rectangle2D FinderBox()
{
    if (!finder.placed)
    {
        finder.x = (RESOLUTION_WIDTH - FinderWidth) / 2;
        finder.y = (RESOLUTION_HEIGHT - FinderHeight) / 2;
        finder.placed = true;
    }
    KeepVisible(finder.x, finder.y, FinderWidth, FinderHeight);
    return {finder.x, finder.y, FinderWidth, FinderHeight};
}

// The server ignores requests sent too quickly, so FlushFinder sends the latest one.
void QueryFinder(int action, int page)
{
    auto& request = finder.request;
    request.page = page;
    if (action != PartyFinder::Browse) request.action = action;
    finder.pending = true;
}

void FlushFinder()
{
    const DWORD waited = TICKCOUNT - finder.lastQuery;
    if (!finder.pending && !(finder.open && waited >= 5000)) return;
    if (waited < 350 || !SOCKETG || !SOCKETG->bConnected) return;
    finder.lastQuery = TICKCOUNT;
    finder.pending = false;
    SENDPACKETG(reinterpret_cast<Packet*>(&finder.request), TRUE);
    finder.request.action = PartyFinder::Browse;
}

const PartyFinder::Entry* SelectedParty()
{
    for (const auto& row : finder.data.rows)
        if (row.id && row.id == finder.selected) return &row;
    return nullptr;
}

const char* MapName(int map)
{
    const char* name = map >= 0 && map < NUM_MAPS ? pszaMapsName[map] : nullptr;
    return name ? name : "Unknown";
}

// Metal rim, corner studs and a dark plate, shared by both badges.
void BadgePlate(Rectangle2D b, DWORD accent, DWORD brass)
{
    Fill(b, 0xFF281B12);
    Fill({b.iX+1,b.iY+1,b.iWidth-2,b.iHeight-2}, accent);
    Fill({b.iX+2,b.iY+2,b.iWidth-4,b.iHeight-4}, Hover(b) ? 0xFF2C4354 : 0xFF14212C);
    Fill({b.iX+3,b.iY+2,b.iWidth-6,1}, brass);
    Fill({b.iX+3,b.iY+b.iHeight-3,b.iWidth-6,1}, brass);
    for (int x : {b.iX+2,b.iX+b.iWidth-3})
        for (int y : {b.iY+2,b.iY+b.iHeight-3})
        {
            Fill({x-2,y-1,5,3}, brass);
            Fill({x-1,y-2,3,5}, brass);
            Fill({x-1,y-1,2,2}, accent);
        }
}

void DrawFinderBadge()
{
    const auto b = FinderBadge();
    BadgePlate(b, finder.open ? mint : gold, 0xFF906130);
    if (!DrawArt(PartyIcon, b.iX+3, b.iY+3)) Label(b, "PF", gold, true, true);
    if (Hover(b) && !finder.open && !panel)
    {
        Rectangle2D info(b.iX-35,b.iY+46,112,26);
        Fill(info, 0xF0101E2B);
        Label(info, "Party Finder", gold, true);
    }
}

// Opens the text prompt with the current value and stores the answer.
template<size_t Size>
void AskText(const char* title, const char* hint, char (&field)[Size], bool search)
{
    INPUTBOX->SetTitle(const_cast<char*>(title));
    INPUTBOX->SetDescription(const_cast<char*>(hint));
    INPUTBOX->SetTextMode(Size - 1);
    if (field[0]) INPUTBOX->SetValue(field);
    INPUTBOX->SetEvent([&field, search](const UIEventArgs&) {
        if (!INPUTBOX->GetType()) return;
        strncpy_s(field, INPUTBOX->GetText().c_str(), _TRUNCATE);
        if (search) QueryFinder(PartyFinder::Browse, 0);
    });
    INPUTBOX->Show();
}

// Breaks text into lines. Used for the short description only.
void Paragraph(int x, int y, int width, int rows, const char* text, DWORD color)
{
    static std::string source;
    static std::vector<std::string> lines;
    static int fitted = 0;
    if (source != text || fitted != width)
    {
        source = text;
        fitted = width;
        lines.clear();
        std::string line;
        std::istringstream words(source);
        for (std::string word; words >> word;)
        {
            const std::string longer = line.empty() ? word : line + " " + word;
            if (FONTHANDLER->GetWidthText(TextFont(), longer.c_str(), int(longer.size())) <= width) line = longer;
            else
            {
                if (!line.empty()) lines.push_back(line);
                line = Shorten(TextFont(), word, width);
            }
        }
        if (!line.empty()) lines.push_back(line);
    }
    for (int i = 0; i < rows && i < int(lines.size()); ++i)
        Label({x, y + i * 19, width, 19}, lines[i].c_str(), color);
}

void ValueBox(Rectangle2D r, const char* name, const char* text, DWORD color = pale)
{
    Caption({r.iX, r.iY - 19, r.iWidth, 18}, name, 0xFFE8CFA0);
    Fill(r, 0xFF6B5640);
    Fill({r.iX + 1, r.iY + 1, r.iWidth - 2, r.iHeight - 2}, 0xFF0D151C);
    Label(r, text, color, true);
}

Rectangle2D MapList(Rectangle2D box) { return {box.iX + 18, box.iY + 91, 220, 12 * 24 + 4}; }

// The first entry clears the filter. The rest follow the Quest Book's map order.
std::vector<int>& MapChoices()
{
    static std::vector<int> maps;
    if (maps.empty())
    {
        maps.push_back(PartyFinder::AnyMap);
        for (int map : peOrderedMapIDs)
            if (map >= 0 && map < NUM_MAPS) maps.push_back(map);
    }
    return maps;
}

void MapMenu(Rectangle2D box, bool click)
{
    const auto r = MapList(box);
    const auto& maps = MapChoices();
    const int shown = 12, last = max(0, int(maps.size()) - shown);
    finder.mapScroll = max(0, min(finder.mapScroll, last));
    if (!click)
    {
        Fill({r.iX - 1, r.iY - 1, r.iWidth + 2, r.iHeight + 2}, 0xFFAD8A52);
        Fill(r, 0xFF101E29);
        Fill({r.iX + r.iWidth - 7, r.iY + 2, 5, r.iHeight - 4}, trackColor);
        const int thumb = (r.iHeight - 4) * shown / int(maps.size());
        Fill({r.iX + r.iWidth - 7, r.iY + 2 + (r.iHeight - 4 - thumb) * finder.mapScroll / max(1, last), 5, thumb}, 0xFFAD8A52);
    }
    for (int i = 0; i < shown && finder.mapScroll + i < int(maps.size()); ++i)
    {
        const int map = maps[finder.mapScroll + i];
        const Rectangle2D row(r.iX + 2, r.iY + 2 + i * 24, r.iWidth - 10, 24);
        if (!click)
        {
            if (Hover(row)) Fill(row, rowHover);
            Label({row.iX + 8, row.iY, row.iWidth - 8, 24}, map < 0 ? "All maps" : MapName(map),
                map == finder.request.map ? mint : map == MAP_ID ? gold : pale);
        }
        else if (Hover(row))
        {
            finder.request.map = map;
            finder.mapList = false;
            QueryFinder(PartyFinder::Browse, 0);
        }
    }
}

// Right side while writing a listing.
void FinderForm(Rectangle2D r, bool click)
{
    using namespace PartyFinder;
    auto& form = finder.request;
    const int x = r.iX, y = r.iY, width = r.iWidth;
    const int level = UNITDATA->sCharacterData.iLevel;
    const bool listed = finder.data.status == Listed;
    const bool allowed = finder.received && (listed || finder.data.status == Available);
    const auto field = [&](Rectangle2D box, const char* name, const char* value, const char* empty)
    {
        if (click) return Hover(box);
        Caption({box.iX, box.iY - 19, box.iWidth, 18}, name, 0xFFE8CFA0);
        Fill(box, Hover(box) ? 0xFFD8B070 : 0xFF6B5640);
        Fill({box.iX + 1, box.iY + 1, box.iWidth - 2, box.iHeight - 2}, 0xFF0D151C);
        if (box.iHeight > 40) Paragraph(box.iX + 8, box.iY + 6, box.iWidth - 16, 4, *value ? value : empty, *value ? pale : 0xFF7C8E99);
        else Label({box.iX + 8, box.iY, box.iWidth - 16, box.iHeight}, *value ? value : empty, *value ? pale : 0xFF7C8E99);
        return false;
    };
    if (!click) Serif({x, y + 60, width, 28}, listed ? "Edit listing" : "Create a party", gold, 24);
    if (field({x, y + 116, width, 30}, "Party name (click to write)", form.title,
        FormatString("%s's party", UNITDATA->GetName())))
        AskText("Party name", "Shown in the list. Up to 31 characters.", form.title, false);
    if (field({x, y + 172, width, 88}, "Description", form.note, "Tell others what you are hunting."))
        AskText("Description", "Up to 119 characters.", form.note, false);

    // Nobody more than 10 levels away can join, so higher minimums make no sense.
    const int most = min(int(MaxLevel), level + 10);
    form.minLevel = max(0, min(form.minLevel, most));
    const Rectangle2D less(x, y + 290, 30, 30), more(x + width - 30, y + 290, 30, 30);
    const int step = GetAsyncKeyState(VK_SHIFT) & 0x8000 ? 1 : 5;
    if (!click)
    {
        ValueBox({x + 34, y + 290, width - 68, 30}, "Min. level (hold Shift for 1)",
            form.minLevel ? FormatString("Lv %d+", form.minLevel) : "Any level");
        Chip(less, "-", false, form.minLevel > 0);
        Chip(more, "+", false, form.minLevel < most);
        Caption({x, y + 331, width, 18}, "Mode", 0xFFE8CFA0);
    }
    else if (Hover(less)) form.minLevel -= step;
    else if (Hover(more)) form.minLevel = form.minLevel || step == 1 ? form.minLevel + step : max(5, (level - 10) / 5 * 5);
    for (int mode = PARTYMODE_Normal; mode <= PARTYMODE_Hunt; ++mode)
    {
        const Rectangle2D box(x + mode * (width / 2 + 3), y + 350, width / 2 - 3, 30);
        if (!click) Chip(box, mode == PARTYMODE_Hunt ? "Hunt" : "Normal", form.mode == mode);
        else if (Hover(box)) form.mode = mode;
    }
    const char* note = !finder.received ? "Waiting for the game server..." :
        finder.data.status == NotLeader ? "Only the party leader can recruit." :
        finder.data.status == RequestsOff ? "Enable party requests in Game Settings." :
        finder.data.status == Full ? "Your party is full." :
        finder.data.status == Hidden ? "Hidden characters cannot recruit." :
        "Others see your name, level, class and map.";
    if (!click) Caption({x, y + 390, width, 18}, note, allowed ? muted : 0xFFFFAC86);

    const Rectangle2D stop(x, y + 424, width, 32), cancel(x, y + 468, 128, 32), save(x + width - 128, y + 468, 128, 32);
    if (!click)
    {
        if (listed) PlateButton(stop, "Stop recruiting", BrownButton);
        PlateButton(cancel, "Back", SlateButton);
        PlateButton(save, listed ? "Save" : "Publish", GreenButton, allowed);
        return;
    }
    if (listed && Hover(stop)) { QueryFinder(Remove, 0); finder.editing = false; }
    else if (Hover(cancel)) finder.editing = false;
    else if (allowed && Hover(save))
    {
        QueryFinder(List, 0);
        finder.selected = profileID;
        finder.editing = false;
    }
}

// Right side for the selected party.
void FinderDetails(Rectangle2D r, bool click)
{
    using namespace PartyFinder;
    const int x = r.iX, y = r.iY, width = r.iWidth;
    const bool listed = finder.data.status == Listed;
    const Rectangle2D create(x, y + 468, 140, 32), join(x + width - 124, y + 468, 124, 32);
    if (click && Hover(create)) { finder.editing = true; return; }
    if (!click) PlateButton(create, listed ? "Edit listing" : "Create party", BrownButton);

    const auto* row = SelectedParty();
    if (!row)
    {
        if (!click)
        {
            Serif({x, y + 200, width, 30}, "No party selected", gold, 17, DT_CENTER);
            Caption({x, y + 230, width, 20}, "Pick one from the list or create your own.", muted, DT_CENTER);
        }
        return;
    }
    const auto& leader = row->members[0];
    const int level = UNITDATA->sCharacterData.iLevel;
    const auto& party = PARTYHANDLER->GetPartyData();
    const bool self = row->id == profileID, hosting = party.iMembersCount > 0;
    const bool near10 = abs(leader.level - level) <= 10, high = hosting || level >= row->minLevel;
    const bool eligible = !hosting || (party.saMembers[0].sData.iID == profileID &&
        party.iMembersCount < MAX_PARTY_MEMBERS && row->count == 1);
    const bool sent = finder.target == row->id && TICKCOUNT - finder.sent < 5000;
    const bool ready = !self && !sent && near10 && high && eligible;
    if (click)
    {
        if (ready && Hover(join))
        {
            finder.request.target = finder.target = row->id;
            finder.sent = TICKCOUNT;
            QueryFinder(Join, finder.data.page);
        }
        return;
    }
    Caption({x, y + 58, width, 18}, "Party name", 0xFFE8CFA0);
    Serif({x, y + 74, width, 30}, row->title, gold, FONTHANDLER->GetWidthText(SerifFont(24), row->title,
        int(strlen(row->title))) <= width ? 24 : 17);
    Portrait(leader.job, x, y + 109);
    Caption({x + 42, y + 107, width - 42, 18}, "Hosted by", 0xFFE8CFA0);
    Label({x + 42, y + 123, width - 42, 20}, leader.name, mint);
    Caption({x, y + 150, width, 18}, "Description", 0xFFE8CFA0);
    Paragraph(x, y + 168, width, 4, row->note[0] ? row->note : "No description.", row->note[0] ? pale : 0xFF8FA1AC);

    ValueBox({x, y + 270, 180, 28}, "Map", MapName(row->map));
    ValueBox({x + 188, y + 270, width - 188, 28}, "Min. level", row->minLevel ? FormatString("%d", row->minLevel) : "Any",
        high ? pale : 0xFFFF9C86);
    ValueBox({x, y + 322, 134, 28}, "Mode", row->mode == PARTYMODE_Hunt ? "Hunt" : "Normal");
    // The game only lets characters within 10 levels of the leader join.
    ValueBox({x + 142, y + 322, width - 142, 28}, "Levels that can join", FormatString("%d - %d",
        max(max(1, row->minLevel), leader.level - 10), min(int(MaxLevel), leader.level + 10)), near10 ? pale : 0xFFFF9C86);

    Caption({x, y + 354, width, 18}, FormatString("Party members (%d/%d)", row->count, MAX_PARTY_MEMBERS), 0xFFE8CFA0);
    for (int i = 0; i < row->count; ++i)
    {
        const auto& member = row->members[i];
        const int mx = x + (i % 2) * (width / 2), my = y + 372 + i / 2 * 32;
        Portrait(member.job, mx, my);
        Caption({mx + 40, my, width / 2 - 40, 15}, member.name, mint);
        Caption({mx + 40, my + 14, width / 2 - 40, 15}, FormatString("Lv %d", member.level));
    }
    PlateButton(join, self ? "Your party" : sent ? "Sent" : !near10 || !high ? "Wrong level" : !eligible ? "In a party" :
        hosting ? "Invite" : "Join", GreenButton, ready);
}

void FinderPanel(bool click)
{
    using namespace PartyFinder;
    finder.dragging = finder.dragging && MouseDown();
    if (finder.dragging)
    {
        finder.x = MOUSEHANDLER->GetPosition()->iX - finder.dragX;
        finder.y = MOUSEHANDLER->GetPosition()->iY - finder.dragY;
    }
    const auto box = FinderBox();
    const int x = box.iX, y = box.iY;
    const auto& data = finder.data;
    const int pages = max(1, (data.total + Rows - 1) / Rows);
    if (click && Hover(CloseButton(box))) { finder.open = false; return; }

    const Rectangle2D mapBox(x + 18, y + 60, 178, 30), searchBox(x + 204, y + 60, 260, 30), refresh(x + 472, y + 60, 32, 30);
    const Rectangle2D clear(searchBox.iX + searchBox.iWidth - 26, searchBox.iY + 3, 24, 24);
    // The open map list covers the rows, so it takes the click first.
    if (click && finder.mapList)
    {
        if (Hover(MapList(box))) MapMenu(box, true);
        else finder.mapList = false;
        return;
    }
    if (click)
    {
        if (Hover({x, y, FinderWidth, 50}))
        {
            finder.dragging = true;
            finder.dragX = MOUSEHANDLER->GetPosition()->iX - x;
            finder.dragY = MOUSEHANDLER->GetPosition()->iY - y;
            return;
        }
        if (Hover(mapBox)) { finder.mapList = true; return; }
        if (finder.request.search[0] && Hover(clear))
        {
            finder.request.search[0] = 0;
            QueryFinder(Browse, 0);
            return;
        }
        if (Hover(searchBox)) { AskText("Search", "Party or leader name. Leave empty for all.", finder.request.search, true); return; }
        if (Hover(refresh)) { QueryFinder(Browse, data.page); return; }
    }
    else
    {
        Frame(box, "PARTY FINDER");
        DrawClose(box);
        for (const auto& r : {mapBox, searchBox, refresh})
        {
            Fill(r, Hover(r) ? 0xFFD8B070 : 0xFF6B5640);
            Fill({r.iX + 1, r.iY + 1, r.iWidth - 2, r.iHeight - 2}, 0xFF0F1C26);
        }
        Label({mapBox.iX + 10, mapBox.iY, 150, 30}, finder.request.map < 0 ? "All maps" : MapName(finder.request.map), pale);
        for (int i = 0; i < 4; ++i) Fill({mapBox.iX + 161 + i, mapBox.iY + 13 + i, 8 - 2 * i, 1}, gold);
        const bool searching = finder.request.search[0] != 0;
        Label({searchBox.iX + 10, searchBox.iY, 220, 30}, searching ? finder.request.search : "Search",
            searching ? pale : 0xFF7C8E99);
        if (searching) Label(clear, "x", Hover(clear) ? 0xFFFFFFFF : muted, true);
        else
        {
            // Magnifying glass.
            const D3DXVECTOR2 handle[] = {{clear.iX + 13.0f, clear.iY + 14.0f}, {clear.iX + 18.0f, clear.iY + 19.0f}};
            D3DXVECTOR2 ring[17];
            for (int i = 0; i < 17; ++i)
                ring[i] = {clear.iX + 9 + 5 * cosf(i * D3DX_PI / 8), clear.iY + 10 + 5 * sinf(i * D3DX_PI / 8)};
            GRAPHICENGINE->DrawPolyline(ring, 17, 1.6f, gold);
            GRAPHICENGINE->DrawPolyline(handle, 2, 2.4f, gold);
        }
        // Refresh arrow.
        const float cx = refresh.iX + 16.0f, cy = refresh.iY + 15.0f;
        D3DXVECTOR2 arc[14];
        for (int i = 0; i < 14; ++i)
            arc[i] = {cx + 7 * cosf(-.6f + i * .4f), cy + 7 * sinf(-.6f + i * .4f)};
        GRAPHICENGINE->DrawPolyline(arc, 14, 1.8f, gold);
        const D3DXVECTOR2 tip[] = {{cx + 1.5f, cy - 4.5f}, {cx + 6.5f, cy - 4.0f}, {cx + 7.5f, cy - 9.0f}};
        GRAPHICENGINE->DrawPolyline(tip, 3, 1.8f, gold);

        if (!finder.received || !data.total)
            Label({x + 10, y + 230, FinderSplit - 20, 30}, !finder.received ?
                (TICKCOUNT - finder.opened > 5500 ? "Waiting for the game server..." : "Looking for parties...") :
                searching || finder.request.map >= 0 ? "No party matches these filters." :
                "No open parties yet. Create one to be listed here.", muted, true);
    }

    const int level = UNITDATA->sCharacterData.iLevel;
    for (int i = 0; i < Rows && data.rows[i].id; ++i)
    {
        const auto& row = data.rows[i];
        const auto& leader = row.members[0];
        const Rectangle2D line(x + 14, y + 100 + i * 58, FinderSplit - 26, 57);
        if (click)
        {
            if (!Hover(line)) continue;
            finder.selected = row.id;
            finder.editing = false;
            return;
        }
        const bool selected = row.id == finder.selected && !finder.editing;
        const bool near10 = abs(leader.level - level) <= 10, high = level >= row.minLevel;
        const bool dim = row.id != profileID && (!near10 || !high);
        if (selected)
        {
            Fill(line, 0xFF9C7440);
            Fill({line.iX + 1, line.iY + 1, line.iWidth - 2, line.iHeight - 2}, 0xFF3A2C1C);
        }
        else if (Hover(line) && !finder.mapList) Fill(line, 0x8029475A);
        Fill({line.iX, line.iY + line.iHeight, line.iWidth, 1}, 0xFF33495A);
        Serif({line.iX + 12, line.iY + 6, 330, 24}, row.title, dim ? 0xFF94866A : gold);
        const std::string host = FormatString("%s (Lv %d)", leader.name, leader.level);
        const int wide = FONTHANDLER->GetWidthText(TextFont(), host.c_str(), int(host.size()));
        Label({line.iX + 12, line.iY + 30, wide + 4, 20}, host.c_str(), dim ? (near10 ? 0xFF4F8E76 : 0xFFB4705F) : mint);
        Label({line.iX + 24 + wide, line.iY + 30, line.iWidth - wide - 30, 20}, FormatString("-  %s  -  %s", MapName(row.map),
            row.mode == PARTYMODE_Hunt ? "Hunt mode" : "Normal mode"), dim ? 0xFF7B8B95 : pale);
        if (row.minLevel)
            Label({line.iX + 350, line.iY + 6, 60, 24}, FormatString("Lv %d+", row.minLevel), high ? muted : 0xFFD9705F);
        Label({line.iX + 420, line.iY + 6, 40, 24}, FormatString("%d/%d", row.count, MAX_PARTY_MEMBERS), dim ? 0xFF7B8B95 : pale, true);
        Label({line.iX + 466, line.iY + 6, 14, 24}, ">", dim ? 0xFF7B8B95 : gold);
    }

    const Rectangle2D back(x + 372, y + 468, 32, 32), next(x + 468, y + 468, 32, 32);
    if (!click)
    {
        Caption({x + 18, y + 468, 340, 32}, data.status == Listed ? "Your party is listed. It stays open when you close this window." :
            "Only characters within 10 levels can join a party.");
        PlateButton(back, "<", SlateButton, data.page > 0);
        PlateButton(next, ">", SlateButton, data.page + 1 < pages);
        Label({x + 404, y + 468, 64, 32}, FormatString("%d / %d", data.page + 1, pages), pale, true);
    }
    else if (data.page > 0 && Hover(back)) { QueryFinder(Browse, data.page - 1); return; }
    else if (data.page + 1 < pages && Hover(next)) { QueryFinder(Browse, data.page + 1); return; }

    const Rectangle2D side(x + FinderSplit + 14, y, FinderWidth - FinderSplit - 32, FinderHeight);
    if (finder.editing) FinderForm(side, click);
    else FinderDetails(side, click);
    if (!click && finder.mapList) MapMenu(box, false);
}

void ScrollFinder(int steps)
{
    if (finder.mapList) finder.mapScroll -= steps * 3;
    else
    {
        const int last = max(0, finder.data.total - 1) / PartyFinder::Rows;
        const int page = max(0, min(finder.request.page - steps, last));
        if (page != finder.request.page) QueryFinder(PartyFinder::Browse, page);
    }
}
