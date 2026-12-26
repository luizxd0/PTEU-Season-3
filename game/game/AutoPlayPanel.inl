// The settings panel, included by AutoPlay.cpp. Each tab is one function that
// either draws it or handles a click, so both always use the same rectangles.
const int Height = 492;
const char* tabs[] = { "Combat", "Potions", "Loot", "Party", "Quests", "Session" };
const int TabCount = _countof(tabs);

Rectangle2D Panel()
{
    if (panelX < 0 || panelY < 0)
    {
        panelX = (RESOLUTION_WIDTH - Width) / 2;
        panelY = (RESOLUTION_HEIGHT - Height) / 2;
    }
    KeepVisible(panelX, panelY, Width, Height);
    return Rectangle2D(panelX, panelY, Width, Height);
}
Rectangle2D Action(Rectangle2D r) { return {r.iX + 16, r.iY + Height - 54, Width - 32, 40}; }
Rectangle2D Tab(Rectangle2D r, int i)
{
    const int width = (Width - 32) / TabCount;
    return {r.iX + 16 + width * i, r.iY + 46, width, 34};
}

// A slider or buff being dragged. Drawing follows the mouse and the result is
// saved once on release, also when that happens outside the game window.
struct Held
{
    const int* slider = nullptr;
    int buff = 0, startY = 0, grabY = 0;
    bool moved = false;
} held;

void Save() { config.Profile(true); }

void Switch(int right, int middle, bool on, int height = 18)
{
    const int knob = height - 4;
    Rectangle2D r(right - 36, middle - height / 2, 36, height);
    Rounded(r, on ? 0xFF2A8F78 : 0xFF3A5163);
    Rounded({on ? r.iX + 34 - knob : r.iX + 2, r.iY + 2, knob, knob}, on ? 0xFFEFFFF8 : 0xFF9FB3BF);
}

// The whole row toggles.
void SwitchRow(Rectangle2D r, const char* name, const char* note, int& field, bool click)
{
    if (click)
    {
        if (!session.running && Hover(r)) { field = !field; Save(); }
        return;
    }
    Rounded(r, !session.running && Hover(r) ? rowHover : rowColor);
    if (note)
    {
        Label({r.iX + 12, r.iY + 5, r.iWidth - 64, 20}, name, pale);
        Caption({r.iX + 12, r.iY + r.iHeight - 23, r.iWidth - 64, 18}, note);
    }
    else Label({r.iX + 12, r.iY, r.iWidth - 64, r.iHeight}, name, pale);
    Switch(r.iX + r.iWidth - 12, r.iY + r.iHeight / 2, field != 0);
}

// Click or drag along the bar.
void Slider(Rectangle2D bar, int& value, int step, int low, int high, DWORD accent, bool click)
{
    if (click)
    {
        if (session.running || !Hover({bar.iX - 8, bar.iY, bar.iWidth + 16, bar.iHeight})) return;
        held.slider = &value;
    }
    const bool grabbed = held.slider == &value;
    if (grabbed)
    {
        const int along = max(0, min(MOUSEHANDLER->GetPosition()->iX - bar.iX, bar.iWidth));
        value = low + (along * (high - low) / bar.iWidth + step / 2) / step * step;
    }
    if (click) return;

    const int middle = bar.iY + bar.iHeight / 2;
    const int filled = (value - low) * bar.iWidth / (high - low);
    const bool lit = !session.running && (grabbed || (!held.slider && !held.buff && Hover(bar)));
    Rounded({bar.iX - 2, middle - 4, bar.iWidth + 4, 8}, trackColor);
    if (filled > 0) Fill({bar.iX, middle - 2, filled, 4}, accent);
    Rounded({bar.iX + filled - 6, middle - 9, 12, 18}, lit ? 0xFFFFFFFF : 0xFFCBD9E0);
    Fill({bar.iX + filled - 1, middle - 4, 2, 8}, 0xFF5B7382);
}

// Use the skill board's full-size 49 x 46 buttons. LoadImage adds a
// reference even for cached files, so only request each skill once.
UI::Image* SkillIcon(Skill* skill)
{
    const DWORD id = skill ? skill->iID : 0;
    auto found = skillIcons.find(id);
    if (found != skillIcons.end()) return found->second;
    auto flag = UNITDATA->sCharacterData.iFlag;
    const char* folder = flag == CLASSFLAG_Mechanician ? "Mecha" : GetCharacterClassStringByFlag(flag);
    auto icon = skill
        ? UI::ImageLoader::LoadImage("image\\Sinimage\\skill\\%s\\Button\\%s.bmp", folder, skill->szFileName)
        : UI::ImageLoader::LoadImage("image\\Sinimage\\skill\\Skill_Normal.bmp");
    skillIcons.emplace(id, icon);
    return icon;
}

void DrawSkillIcon(Skill* skill, int x, int y, int height, DWORD color = 0xFFFFFFFF)
{
    if (auto icon = SkillIcon(skill))
        UI::ImageRender::Render(icon, x, y, 49, 46, 0, 0, color, height / 46.0f);
}

void DrawPotionIcon(int kind, int tier, int x, int y, DWORD color = 0xFFFFFFFF)
{
    const char codes[] = { 'L', 'M', 'S' };
    auto& icon = potionIcons[kind][tier];
    if (!icon) icon = UI::ImageLoader::LoadImage("image\\Sinimage\\Items\\Potion\\itP%c10%d.bmp", codes[kind], tier + 1);
    if (icon) UI::ImageRender::Render(icon, x, y, 22, 22, 0, 0, color);
}

void SkillRow(Rectangle2D r, const char* title, Role role, bool click)
{
    const int right = r.iX + r.iWidth - 8, y = r.iY + (r.iHeight - 26) / 2;
    Rectangle2D automatic(right - 102, y, 48, 26), previous(right - 50, y, 24, 26), next(right - 24, y, 24, 26);
    const bool editable = !session.running;
    if (click)
    {
        if (!editable) return;
        if (Hover(automatic)) config.skills[role] = -1;
        else if (Hover(previous)) config.Cycle(role, -1);
        else if (Hover(next)) config.Cycle(role, 1);
        else return;
        Save();
        return;
    }
    Skill* skill = config.Selected(role);
    Rounded(r, rowColor);
    if (skill || role == Single) DrawSkillIcon(skill, r.iX + 6, r.iY + 5, r.iHeight - 10);
    else
    {
        Rounded({r.iX + 6, r.iY + 5, 44, r.iHeight - 10}, trackColor);
        Caption({r.iX + 6, r.iY + 5, 44, r.iHeight - 10}, "Off", muted, DT_CENTER);
    }
    const int x = r.iX + 60, width = automatic.iX - x - 4;
    // Name the kind of a skill that was made for something else.
    const SkillUse use = skill ? UseOf(*skill) : UseFor(role);
    const char* kind = use == UseFor(role) ? "" : use == SkillUse::Area ? "  (area)" :
        use == SkillUse::Single ? "  (single)" : "  (effect)";
    Caption({x, r.iY + 6, width, 16}, skill ? FormatString("%s   Lv %d%s", title, skill->iLevel, kind) : title);
    Label({x, r.iY + 23, width, 20}, skill ? skill->szName : config.Auto(role) ? "None learned" :
        role == Single ? "Basic attack" : "Disabled", skill ? pale : muted);
    Chip(automatic, "AUTO", config.Auto(role), editable);
    Chip(previous, "<", false, editable);
    Chip(next, ">", false, editable);
}

// The buffs in the order they are shown: enabled ones by priority, then the rest.
struct BuffRows
{
    std::vector<Skill*> rows;
    int enabled = 0, step = 0;
    Rectangle2D area;

    explicit BuffRows(Rectangle2D r) : area(r.iX + 366, r.iY + 126, 328, 238)
    {
        for (int slot = 0; slot < MaxBuffSlots; ++slot)
            if (auto skill = config.SelectedBuff(slot)) rows.push_back(skill);
        enabled = int(rows.size());
        for (auto& skill : USESKILLS.saUseSkill)
            if (EligibleBuff(skill) && config.BuffPosition(skill.iID) < 0) rows.push_back(&skill);
        // Seven full rows fit. Classes with more buffs get shorter ones.
        step = area.iHeight / max(7, int(rows.size()));
    }

    int Find(int id) const
    {
        for (size_t i = 0; i < rows.size(); ++i) if (int(rows[i]->iID) == id) return int(i);
        return -1;
    }

    // Where the held buff lands. A disabled one is only enabled between enabled ones.
    int Target(int from) const
    {
        const int top = MOUSEHANDLER->GetPosition()->iY - held.grabY - area.iY;
        const int to = max(0, min((top + step / 2) / step, int(rows.size()) - 1));
        if (from < enabled) return min(to, enabled - 1);
        return to < enabled ? to : from;
    }
};

bool HeldBuffMoved()
{
    if (abs(MOUSEHANDLER->GetPosition()->iY - held.startY) > 4) held.moved = true;
    return held.moved;
}

void DropBuff(Rectangle2D r)
{
    BuffRows list(r);
    const int from = list.Find(held.buff);
    if (from < 0 || !HeldBuffMoved()) return;
    const int to = list.Target(from);
    if (to == from) return;
    // Moving down leaves a gap above, so the next one is a row further.
    const int next = to > from ? to + 1 : to;
    PlaceBefore(config.buffSkills, held.buff, next < list.enabled ? int(list.rows[next]->iID) : 0);
    Save();
}

void BuffRow(Rectangle2D r, Skill& skill, int number, bool lifted)
{
    const bool on = number > 0, editable = !session.running;
    const bool lit = lifted || (editable && !held.buff && !held.slider && Hover(r));
    if (lifted) Rounded({r.iX + 3, r.iY + 4, r.iWidth, r.iHeight}, 0x90000000);
    Rounded(r, lifted ? 0xFF2F6F6A : lit ? rowHover : on ? 0xFF1C3F43 : rowColor);
    const int middle = r.iY + r.iHeight / 2;
    if (editable)
        for (int x = 0; x < 2; ++x)
            for (int y = -1; y <= 1; ++y)
                Fill({r.iX + 8 + x * 4, middle - 1 + y * 5, 2, 2}, lit ? pale : 0xFF6C8797);
    const int mark = min(18, r.iHeight - 6); // Keeps neighbors apart in short rows
    if (on)
    {
        Rounded({r.iX + 21, middle - mark / 2, 20, mark}, gold);
        Caption({r.iX + 21, middle - 9, 20, 18}, FormatString("%d", number), 0xFF1B2530, DT_CENTER);
    }
    const int icon = min(28, r.iHeight - 4);
    DrawSkillIcon(&skill, r.iX + 48, middle - icon / 2, icon, on ? 0xFFFFFFFF : 0xAABBBBBB);
    Label({r.iX + 84, r.iY, 146, r.iHeight}, skill.szName, on ? pale : muted);
    // Buffs that cancel each other take turns, so say why one is not being cast.
    const bool active = on && BuffActive(skill.iID);
    if (active || (on && RivalActive(skill.iID)))
        Caption({r.iX + 230, r.iY, 48, r.iHeight}, active ? "Active" : "On hold", active ? mint : gold, DT_RIGHT);
    Switch(r.iX + r.iWidth - 8, middle, on, mark);
}

void BuffList(Rectangle2D r, bool click)
{
    BuffRows list(r);
    const int count = int(list.rows.size()), x = list.area.iX, width = list.area.iWidth;
    auto row = [&](int i) { return Rectangle2D(x, list.area.iY + i * list.step, width, list.step - 3); };
    if (click)
    {
        if (session.running) return;
        for (int i = 0; i < count; ++i)
        {
            if (!Hover(row(i))) continue;
            const auto* mouse = MOUSEHANDLER->GetPosition();
            if (mouse->iX >= x + width - 50)
            {
                config.ToggleBuff(list.rows[i]->iID);
                Save();
            }
            else
            {
                held.buff = list.rows[i]->iID;
                held.startY = mouse->iY;
                held.grabY = mouse->iY - row(i).iY;
            }
            return;
        }
        return;
    }

    Card({r.iX + 356, r.iY + 92, 348, 302}, "BUFF PRIORITY", count && !session.running ? "Drag to change the order" : nullptr);
    if (!count)
    {
        Label({x, r.iY + 220, width, 24}, "No buffs learned", muted, true);
        return;
    }
    const int from = held.buff ? list.Find(held.buff) : -1;
    const bool lifted = from >= 0 && HeldBuffMoved();
    if (lifted)
    {
        // Show the order as it will be, with a gap for the lifted row.
        const int to = list.Target(from);
        Skill* skill = list.rows[from];
        list.rows.erase(list.rows.begin() + from);
        list.rows.insert(list.rows.begin() + to, skill);
        if (from >= list.enabled && to < list.enabled) ++list.enabled;
    }
    int gap = -1;
    for (int i = 0; i < count; ++i)
    {
        if (lifted && int(list.rows[i]->iID) == held.buff)
        {
            gap = i;
            Rounded(row(i), gold);
            Rounded({x + 1, row(i).iY + 1, width - 2, list.step - 5}, trackColor);
        }
        else BuffRow(row(i), *list.rows[i], i < list.enabled ? i + 1 : 0, false);
    }
    if (gap >= 0)
    {
        auto floating = row(0);
        floating.iY = max(row(0).iY, min(MOUSEHANDLER->GetPosition()->iY - held.grabY, row(count - 1).iY));
        BuffRow(floating, *list.rows[gap], gap < list.enabled ? gap + 1 : 0, true);
    }
    Caption({x, r.iY + 367, width, 20}, "Cast from top to bottom, only when not active.", muted, DT_CENTER);
}

void CombatOptions(Rectangle2D r, bool click)
{
    const int x = r.iX + 26, width = 310;
    if (!click) Card({r.iX + 16, r.iY + 92, 330, 302}, "ATTACK", "Auto picks the strongest");
    SkillRow({x, r.iY + 126, width, 50}, "Single", Single, click);
    SkillRow({x, r.iY + 180, width, 50}, "Area", Area, click);

    Rectangle2D hits(x, r.iY + 234, width, 34);
    Rectangle2D fewer(x + width - 134, hits.iY + 5, 24, 24), more(x + width - 32, hits.iY + 5, 24, 24);
    if (click)
    {
        const int next = config.threshold + Hover(more) - Hover(fewer);
        if (!session.running && next != config.threshold && next >= 1 && next <= 10)
        {
            config.threshold = next;
            Save();
        }
    }
    else
    {
        Rounded(hits, rowColor);
        Label({x + 12, hits.iY, 150, hits.iHeight}, "Use area skill at", pale);
        Label({fewer.iX + 24, hits.iY, 78, hits.iHeight}, FormatString(config.threshold == 1 ? "%d mob" : "%d mobs", config.threshold), mint, true);
        Chip(fewer, "-", false, !session.running && config.threshold > 1);
        Chip(more, "+", false, !session.running && config.threshold < 10);
    }
    SwitchRow({x, r.iY + 272, width, 34}, "Target bosses", nullptr, config.bosses, click);

    if (!click)
    {
        Rounded({x, r.iY + 310, width, 74}, rowColor);
        Label({x + 12, r.iY + 314, 180, 20}, "Hunt range", huntColor);
        Label({x + 200, r.iY + 314, 98, 20}, FormatString("%d units", config.radius), pale, true);
        Caption({x + 12, r.iY + 362, width - 24, 18}, "Attacks and loot inside the gold circle.");
    }
    Slider({x + 18, r.iY + 337, width - 36, 22}, config.radius, 100, 100, 1200, huntColor, click);
    BuffList(r, click);
}

const char* potionNames[] = { "Health", "Mana", "Stamina" };
const DWORD potionColors[] = { 0xFFE8705F, 0xFF5FA3EE, 0xFF7CCB6A };

void PotionOptions(Rectangle2D r, bool click)
{
    int* levels[] = { &config.hp, &config.mp, &config.sp };
    if (!click) Card({r.iX + 16, r.iY + 92, Width - 32, 302}, "DRINK POTIONS", "Slide to 0 to turn one off");
    const PotionStock stock;
    for (int k = 0; k < PotionKinds; ++k)
    {
        Rectangle2D row(r.iX + 26, r.iY + 126 + k * 74, Width - 52, 68);
        if (!click)
        {
            Rounded(row, rowColor);
            Fill({row.iX, row.iY + 6, 3, row.iHeight - 12}, potionColors[k]);
            Rounded({row.iX + 14, row.iY + 16, 36, 36}, trackColor);
            DrawPotionIcon(k, 2, row.iX + 21, row.iY + 23, *levels[k] ? 0xFFFFFFFF : 0x80BBBBBB);
            Label({row.iX + 62, row.iY + 13, 130, 22}, potionNames[k], pale);
            Caption({row.iX + 62, row.iY + 35, 130, 18}, FormatString("%d carried", stock.count[k]),
                stock.count[k] ? muted : gold);
            Label({row.iX + row.iWidth - 126, row.iY, 116, row.iHeight},
                *levels[k] ? FormatString("Below %d%%", *levels[k]) : "Off", *levels[k] ? pale : muted, true);
        }
        Slider({row.iX + 206, row.iY + 22, 320, 24}, *levels[k], 5, 0, 95, potionColors[k], click);
    }
    if (!click)
        Caption({r.iX + 26, r.iY + 354, Width - 52, 26},
            "Belt slots go first, then both bag pages. If you run out, the hunt continues.", muted, DT_CENTER);
}

void LootOptions(Rectangle2D r, bool click)
{
    const int left = r.iX + 26, x = r.iX + 254, y = r.iY + 128;
    const char* tiers[] = { "Mini", "Medium", "Great", "Mystic", "Grand" };
    const bool editable = !session.running;
    if (!click)
    {
        Card({r.iX + 16, r.iY + 92, 218, 302}, "PICK UP");
        Card({r.iX + 244, r.iY + 92, 460, 302}, "POTIONS");
        Caption({left, r.iY + 246, 198, 18}, "Fills the bag you have open");
        Caption({left, r.iY + 264, 198, 18}, "first, then the other page.");
    }
    SwitchRow({left, r.iY + 126, 198, 52}, "Gold", "Even with full bags", config.gold, click);
    SwitchRow({left, r.iY + 184, 198, 52}, "Other items", "Gear, stones and more", config.items, click);

    Rectangle2D all(x + 332, r.iY + 97, 50, 22), none(x + 388, r.iY + 97, 50, 22);
    if (click)
    {
        if (!editable) return;
        if (Hover(all)) { config.potionMask = AllPotions; Save(); }
        if (Hover(none)) { config.potionMask = 0; Save(); }
    }
    else
    {
        Chip(all, "All", config.potionMask == AllPotions, editable);
        Chip(none, "None", !config.potionMask, editable);
        for (int t = 0; t < PotionTiers; ++t)
            Caption({x + 64 + 46 * t, y, 44, 20}, tiers[t], muted, DT_CENTER);
        Caption({x + 294, y, 44, 20}, "Carried", muted, DT_CENTER);
        Caption({x + 340, y, 98, 20}, "Stop at", muted, DT_CENTER);
    }
    const PotionStock stock;
    for (int k = 0; k < PotionKinds; ++k)
    {
        const int top = y + 24 + k * 62;
        int& limit = config.limits[k];
        Rectangle2D minus(x + 340, top + 14, 24, 28), plus(x + 414, top + 14, 24, 28);
        if (click)
        {
            const int step = KEYBOARDHANDLER->IsKeyDown(VK_SHIFT) ? 1 : 10;
            const int next = max(0, min(limit + (Hover(plus) - Hover(minus)) * step, MaxLimit));
            if (next != limit) { limit = next; Save(); }
        }
        else
        {
            const bool full = limit && stock.count[k] >= limit;
            Rounded({x, top, 438, 56}, rowColor);
            Fill({x, top + 6, 3, 44}, potionColors[k]);
            Label({x + 10, top, 58, 56}, potionNames[k], pale);
            Label({x + 294, top, 44, 56}, FormatString("%d", stock.count[k]), full ? gold : pale, true);
            Label({x + 364, top, 50, 56}, limit ? FormatString("%d", limit) : "No cap", limit ? mint : muted, true);
            Chip(minus, "-", false, editable && limit > 0);
            Chip(plus, "+", false, editable && limit < MaxLimit);
        }
        for (int t = 0; t < PotionTiers; ++t)
        {
            Rectangle2D cell(x + 66 + 46 * t, top + 8, 40, 40);
            const int bit = PotionBit(k, t);
            if (click)
            {
                if (Hover(cell)) { config.potionMask ^= bit; Save(); }
                continue;
            }
            const bool active = (config.potionMask & bit) != 0;
            Rounded(cell, active ? mint : 0xFF365062);
            Rounded({cell.iX + 1, cell.iY + 1, 38, 38}, editable && Hover(cell) ? 0xFF426074 : active ? 0xFF1A514C : trackColor);
            DrawPotionIcon(k, t, cell.iX + 9, cell.iY + 9, active ? 0xFFFFFFFF : 0x80BBBBBB);
        }
    }
    if (!click)
        Caption({x, y + 214, 438, 20}, "Click a bottle to pick it up or skip it.  +/- 10, hold Shift for 1.", muted, DT_CENTER);
}

void PartyOptions(Rectangle2D r, bool click)
{
    const int x = r.iX + 26, width = Width - 52;
    if (!click)
    {
        const auto count = PARTYHANDLER->GetPartyData().iMembersCount;
        Card({r.iX + 16, r.iY + 92, Width - 32, 302}, "PARTY WHILE HUNTING",
            count ? FormatString("%d of %d members", count, MAX_PARTY_MEMBERS) : "Playing solo");
    }
    SwitchRow({x, r.iY + 126, width, 58}, "Auto accept", "Joins when another player sends you a party request.", config.autoAccept, click);
    SwitchRow({x, r.iY + 192, width, 58}, "Auto invite", "Invites players near you within 10 levels, once per hunt.", config.autoInvite, click);
    if (click) return;
    if (SETTINGSHANDLER->GetModel()->GetSettings().bNoPartyRequest)
        Label({x, r.iY + 270, width, 22}, "Party requests are disabled in Game Settings, so none can be accepted.", gold, true);
    Caption({x, r.iY + 300, width, 20}, "Only the leader or a solo player with room in the party sends invites.", muted, DT_CENTER);
    Caption({x, r.iY + 320, width, 20}, "Raid requests always wait for your answer.", muted, DT_CENTER);
}

void QuestOptions(Rectangle2D r, bool click)
{
    const int x = r.iX + 26, width = Width - 52;
    if (!click) Card({r.iX + 16, r.iY + 92, Width - 32, 302}, "WHEN A QUEST IS DONE", "With auto pathing");
    SwitchRow({x, r.iY + 126, width, 58}, "Next quest", "Goes on with the next quest in the list that still needs monsters.", config.nextQuest, click);
    SwitchRow({x, r.iY + 192, width, 58}, "Go to the NPC", "When no quest is left, stops the hunt and walks to the NPC.", config.handIn, click);
    if (click) return;
    Label({x, r.iY + 270, width, 22}, config.nextQuest ?
        config.handIn ? "Finishes every quest, then walks to the NPC." : "Finishes every quest, then keeps hunting there." :
        config.handIn ? "Finishes the selected quest, then walks to the NPC." : "Finishes the selected quest, then keeps hunting there.", gold, true);
    Caption({x, r.iY + 300, width, 20}, "Select a quest on the left side of the screen and turn on Auto pathing below the arrow.", muted, DT_CENTER);
    Caption({x, r.iY + 320, width, 20}, "Quests that need a teleport come last. You choose the destination at the Warp Gate.", muted, DT_CENTER);
}

void SessionOptions(Rectangle2D r)
{
    const int x = r.iX + 26, width = Width - 52;
    const bool recorded = session.started && session.player == profileID;
    Card({r.iX + 16, r.iY + 92, Width - 32, 302}, session.running ? "THIS HUNT" : "LAST HUNT");
    if (recorded)
    {
        const DWORD until = session.running && !session.manualWalk ? TICKCOUNT : session.ended;
        const DWORD seconds = (until - session.started - session.pausedMs) / 1000;
        const INT64 exp = session.running ? CHARACTERGAME->GetEXP() - session.initialExp : session.exp;
        const int coins = session.running ? UNITDATA->sCharacterData.iGold - session.initialGold : session.coins;
        int index = 0;
        auto tile = [&](const char* name)
        {
            Rectangle2D box(x + index++ * 226, r.iY + 126, 216, 104);
            Rounded(box, rowColor);
            Caption({box.iX, box.iY + 10, box.iWidth, 18}, name, muted, DT_CENTER);
            return box;
        };
        auto box = tile("Hunt time");
        Label({box.iX, box.iY + 36, box.iWidth, 28}, FormatString("%02u:%02u:%02u", seconds / 3600, seconds / 60 % 60, seconds % 60), gold, true, true);
        // A rate over a few seconds would only be noise.
        auto amount = [&](const char* name, INT64 value)
        {
            auto box = tile(name);
            Label({box.iX, box.iY + 36, box.iWidth, 28}, FormatString("%+lld", value), gold, true, true);
            if (seconds >= 60)
                Caption({box.iX, box.iY + 74, box.iWidth, 18}, FormatString("%+lld per hour", value * 3600 / seconds), mint, DT_CENTER);
        };
        amount("EXP", exp);
        amount("Gold", coins);
    }
    else
    {
        Rounded({x, r.iY + 126, width, 104}, rowColor);
        Label({x, r.iY + 150, width, 26}, "No hunt recorded yet", gold, true, true);
        Caption({x, r.iY + 180, width, 20}, "Start a hunt to track time, EXP and gold.", muted, DT_CENTER);
    }
    const char* tips[][2] = {
        { "F8", "Starts or stops a hunt" },
        { "Hold left click", "Walk by hand. The hunt resumes where you let go" },
        { "Minimize", "The hunt keeps running in the background" },
    };
    for (int i = 0; i < _countof(tips); ++i)
    {
        Rounded({x, r.iY + 248 + i * 34, 120, 26}, rowColor);
        Caption({x, r.iY + 248 + i * 34, 120, 26}, tips[i][0], mint, DT_CENTER);
        Caption({x + 134, r.iY + 248 + i * 34, width - 134, 26}, tips[i][1]);
    }
}

void Options(Rectangle2D r, bool click)
{
    switch (tab)
    {
        case CombatTab: CombatOptions(r, click); break;
        case PotionsTab: PotionOptions(r, click); break;
        case LootTab: LootOptions(r, click); break;
        case PartyTab: PartyOptions(r, click); break;
        case QuestsTab: QuestOptions(r, click); break;
        case SessionTab: if (!click) SessionOptions(r); break;
    }
}

// Finishes a drag once the button is up. Closing the panel or starting a hunt
// keeps the slider's value and puts a buff back.
void UpdateHeld()
{
    if (!held.slider && !held.buff) return;
    const bool usable = panel && !session.running;
    if (usable && MouseDown()) return;
    if (held.slider) Save();
    else if (usable) DropBuff(Panel());
    held = Held{};
}

void DrawPanel()
{
    const auto r = Panel();
    const bool exhausted = allowance.Remaining(TICKCOUNT) == 0;
    Frame(r, "AUTO PLAY");
    Caption({r.iX + 18, r.iY + 8, 170, 30}, session.running ? "Stop the hunt to edit" :
        "Saved for this character", session.running ? gold : muted);
    DrawClose(r);
    for (int i = 0; i < TabCount; ++i) TabButton(Tab(r, i), tabs[i], tab == i);
    Options(r, false);

    const char* blocked = exhausted ? "Free hour used. It resets at 00:00 server time, or use an Auto Play item" :
        session.running ? nullptr : BlockReason();
    Label({r.iX + 16, r.iY + Height - 92, Width - 32, 32}, blocked ? blocked : status,
        session.running ? mint : gold, true);
    const auto action = Action(r);
    Rounded(action, blocked ? 0xFF243D50 : session.running ? (Hover(action) ? 0xFF9A4B42 : 0xFF743C36)
        : (Hover(action) ? 0xFF2A8877 : 0xFF1D6658));
    Label(action, session.running ? "STOP HUNTING   [F8]" : blocked ? "HUNT UNAVAILABLE" : "START HUNTING   [F8]",
        blocked ? muted : session.running ? 0xFFFFDCC8 : 0xFFE6FFF5, true, true);
}

void ClickPanel(Rectangle2D r)
{
    if (Hover(CloseButton(r))) panel = false;
    else if (Hover({r.iX, r.iY, Width, 44}))
    {
        dragging = true;
        dragOffsetX = MOUSEHANDLER->GetPosition()->iX - r.iX;
        dragOffsetY = MOUSEHANDLER->GetPosition()->iY - r.iY;
    }
    else if (Hover(Action(r)))
    {
        if (session.running) Stop("Stopped");
        else Start();
    }
    else
    {
        for (int i = 0; i < TabCount; ++i)
            if (Hover(Tab(r, i))) { tab = i; return; }
        Options(r, true);
    }
}
