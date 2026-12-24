#include "stdafx.h"
#include "ClanClient.h"
#include "SocialWindow.h"
#include <commdlg.h>
#include <map>
#pragma comment(lib, "Comdlg32.lib")

namespace ClanClient
{
using namespace NativeClans;
namespace
{
    Roster roster;
    bool loaded = false;
    DWORD checked = 0, lookup = 0;
    struct Cached
    {
        EXESurfaceOld surface = {};
        char name[32] = {};
        DWORD requested = 0, used = 0;
        ~Cached() { if (surface.sTexture.pcD3DTexture) surface.sTexture.pcD3DTexture->Release(); }
    };
    std::map<int, Cached> cache;
    std::map<std::string, Cached> selection;

    bool Connected()
    {
        return Game::GetGameMode() == GAMEMODE_InGame && UNITDATA && UNITDATA->iID &&
            SOCKETG && SOCKETG->bConnected;
    }

    void Send(Action action, int clan, int target = 0, const char* text = "", unsigned token = 0)
    {
        if (!Connected()) return;
        Command request;
        request.action = action;
        request.clan = clan;
        request.target = target;
        request.token = token;
        STRINGCOPY(request.text, text);
        SENDPACKETG(reinterpret_cast<Packet*>(&request), TRUE);
    }

    bool ReadImage(const wchar_t* path, Emblem& result)
    {
        HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) return false;
        LARGE_INTEGER size;
        if (!GetFileSizeEx(file, &size) || size.QuadPart <= 0 || size.QuadPart > 4194304)
        {
            CloseHandle(file);
            return false;
        }
        std::vector<BYTE> data(size.LowPart);
        DWORD read = 0;
        bool ok = ReadFile(file, data.data(), size.LowPart, &read, nullptr) && read == size.LowPart;
        CloseHandle(file);
        D3DXIMAGE_INFO info;
        if (!ok || FAILED(D3DXGetImageInfoFromFileInMemory(data.data(), read, &info)) ||
            info.Width > 2048 || info.Height > 2048 || !info.Width || !info.Height ||
            (info.ImageFileFormat != D3DXIFF_PNG && info.ImageFileFormat != D3DXIFF_JPG &&
             info.ImageFileFormat != D3DXIFF_BMP)) return false;

        IDirect3DSurface9* surface = nullptr;
        if (FAILED(DX::Graphic::GetDevice()->CreateOffscreenPlainSurface(Side, Side, D3DFMT_A8R8G8B8,
            D3DPOOL_SYSTEMMEM, &surface, nullptr))) return false;
        D3DLOCKED_RECT lock;
        ok = SUCCEEDED(D3DXLoadSurfaceFromFileInMemory(surface, nullptr, nullptr, data.data(), read,
                nullptr, D3DX_FILTER_TRIANGLE, 0, nullptr))
            && SUCCEEDED(surface->LockRect(&lock, nullptr, D3DLOCK_READONLY));
        if (ok)
        {
            for (int y = 0; y < Side; ++y)
                memcpy(result.pixels + y * Side, static_cast<BYTE*>(lock.pBits) + y * lock.Pitch, Side * sizeof(unsigned));
            surface->UnlockRect();
        }
        surface->Release();
        return ok;
    }

    void Store(Cached& entry, const Emblem& image, int side = Side)
    {
        if (!image.name[0] || image.name[31]) return;
        const unsigned* pixels = image.pixels;
        bool blank = true;
        for (auto pixel : image.pixels) if (pixel >> 24) { blank = false; break; }
        if (blank)
        {
            static Emblem original;
            static const bool available = ReadImage(L"game\\images\\clan\\default.bmp", original);
            if (available) pixels = original.pixels;
        }
        auto& texture = entry.surface.sTexture;
        if (!texture.pcD3DTexture && FAILED(DX::Graphic::GetDevice()->CreateTexture(side, side, 1, 0,
            D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture.pcD3DTexture, nullptr))) return;
        // The selection panel samples a 16x16 source rectangle. Scale the
        // complete image into that surface so the native blit cannot crop it.
        IDirect3DSurface9* target = nullptr;
        if (FAILED(texture.pcD3DTexture->GetSurfaceLevel(0, &target))) return;
        const RECT source = { 0, 0, Side, Side };
        HRESULT result = D3DXLoadSurfaceFromMemory(target, nullptr, nullptr, pixels, D3DFMT_A8R8G8B8,
            Side * sizeof(unsigned), nullptr, &source, side == Side ? D3DX_FILTER_NONE : D3DX_FILTER_BOX, 0);
        target->Release();
        if (FAILED(result)) return;
        texture.iWidth = texture.iHeight = side;
        STRINGCOPY(entry.name, image.name);
        entry.requested = TICKCOUNT;
    }
}

void ClearSelection() { selection.clear(); }

void ReceiveSelection(const SelectionEmblem& image)
{
    if (image.id <= 0 || !image.character[0] || image.character[31] || selection.size() >= 6) return;
    Store(selection[image.character], image, 16);
}

EXESurfaceOld* SelectionBadge(const char* character, const char** name)
{
    for (auto& pair : selection)
    {
        if (pair.second.name[0] && !_stricmp(pair.first.c_str(), character))
        {
            *name = pair.second.name;
            return &pair.second.surface;
        }
    }
    return nullptr;
}

void Reset()
{
    ClearSelection();
    loaded = false;
    checked = lookup = 0;
    roster = {};
    cache.clear();
}

bool Loaded() { return loaded; }
const Roster& Members() { return roster; }
bool Leader() { return loaded && roster.clan && UNITDATA && !_stricmp(roster.leader, UNITDATA->GetName()); }

void Sync(bool visible)
{
    if (!Connected()) return;
    if (loaded) UNITDATA->sCharacterData.iClanID = roster.icon;
    if (checked && TICKCOUNT - checked < (visible || !loaded ? 5000u : 60000u)) return;
    checked = TICKCOUNT;
    Send(Action::Refresh, 0);
}

EXESurfaceOld* Badge(int icon, char** name)
{
    if (icon <= 0) return nullptr;
    auto it = cache.find(icon);
    if (it == cache.end())
    {
        if (!Connected()) return nullptr;
        // Image boxes hold only the icon ID, so inactive textures can be evicted safely.
        if (cache.size() >= 512)
        {
            auto oldest = cache.begin();
            const DWORD now = TICKCOUNT;
            for (auto candidate = cache.begin(); candidate != cache.end(); ++candidate)
                if (now - candidate->second.used > now - oldest->second.used) oldest = candidate;
            cache.erase(oldest);
        }
        it = cache.try_emplace(icon).first;
    }
    auto& entry = it->second;
    const DWORD now = TICKCOUNT;
    entry.used = now;
    if ((!entry.requested || now - entry.requested > (entry.name[0] ? 300000u : 5000u))
        && (!lookup || now - lookup >= 150) && Connected())
    {
        entry.requested = lookup = now;
        Send(Action::Lookup, icon);
    }
    if (!entry.name[0]) return nullptr;
    if (name) *name = entry.name;
    return &entry.surface;
}

void Receive(Packet* packet)
{
    if (!Connected()) return;
    if (packet->iHeader == RosterCode && packet->iLength == sizeof(Roster))
    {
        const auto& reply = *reinterpret_cast<const Roster*>(packet);
        if (reply.count < 0 || reply.count > Capacity || reply.name[31] || reply.leader[31]) return;
        for (int i = 0; i < reply.count; ++i) if (reply.members[i].name[31]) return;
        roster = reply;
        loaded = true;
        UNITDATA->sCharacterData.iClanID = roster.icon;
    }
    else if (packet->iHeader == EmblemCode && packet->iLength == sizeof(Emblem))
    {
        const auto& image = *reinterpret_cast<const Emblem*>(packet);
        auto it = cache.find(image.id);
        if (it != cache.end()) Store(it->second, image);
    }
    else if (packet->iHeader == CommandCode && packet->iLength == sizeof(Command))
    {
        const auto& reply = *reinterpret_cast<const Command*>(packet);
        if (reply.text[95]) return;
        if (reply.action == Action::OpenNpc && reply.token)
            SocialWindow::OpenClan(reply.target, reply.token);
        else if (reply.action == Action::Changed)
        {
            auto player = UNITDATABYID(reply.target);
            if (player && player->IsPlayer()) player->sCharacterData.iClanID = reply.clan;
        }
        else if (reply.action == Action::Invalidate)
        {
            auto it = cache.find(reply.clan);
            if (it != cache.end()) it->second.requested = 0;
        }
        else if (reply.action == Action::Notice) TITLEBOX("%s", reply.text);
        else if (reply.action == Action::Offer && reply.token)
        {
            if (MESSAGEBOX->IsOpen() || INPUTBOX->IsOpen() || roster.clan)
                return Send(Action::Decline, 0, 0, "", reply.token);
            MESSAGEBOX->SetBoxType(CMessageBox::BOXTYPEID_YesNo);
            MESSAGEBOX->SetTitle("Clan invitation");
            MESSAGEBOX->SetDescription(FormatString("%s", reply.text));
            MESSAGEBOX->SetEvent([token = reply.token](const UIEventArgs&) {
                Send(MESSAGEBOX->GetType() ? Action::Join : Action::Decline, 0, 0, "", token);
            });
            MESSAGEBOX->SetAutoClose(15);
            MESSAGEBOX->Show();
        }
    }
}

void Invite(const char* name)
{
    if (Leader() && *name && strnlen(name, 32) < 32) Send(Action::Invite, roster.clan, 0, name);
}

void Ask(Action action, unsigned npcToken)
{
    const bool create = action == Action::Create;
    if (create && (!npcToken || roster.clan)) return;
    INPUTBOX->SetTitle(create ? "Create clan" : "Invite player");
    INPUTBOX->SetDescription(create ? "Clan name (500,000 gold)" : "Enter an online character name.");
    INPUTBOX->SetTextMode(create ? 16 : 31);
    INPUTBOX->SetEvent([action, clan = roster.clan, npcToken](const UIEventArgs&) {
        if (!INPUTBOX->GetType() || roster.clan != clan) return;
        const auto text = INPUTBOX->GetText();
        if (text.empty() || text.size() > (action == Action::Create ? 16u : 31u))
        {
            TITLEBOX("Enter a valid name.");
            return;
        }
        Send(action, clan, 0, text.c_str(), npcToken);
    });
    INPUTBOX->Show();
}

void Confirm(Action action, const Member* target, unsigned npcToken)
{
    if (action == Action::Disband && (!npcToken || !Leader() || roster.count != 1)) return;
    MESSAGEBOX->SetBoxType(CMessageBox::BOXTYPEID_YesNo);
    MESSAGEBOX->SetTitle("Clan");
    MESSAGEBOX->SetDescription(FormatString(
        action == Action::Kick ? "Remove %s from the clan?" :
        action == Action::Transfer ? "Make %s the new leader?" :
        action == Action::Leave ? "Leave %s?" : "Permanently disband %s?",
        target ? target->name : roster.name));
    MESSAGEBOX->SetEvent([action, clan = roster.clan, id = target ? target->character : 0, npcToken](const UIEventArgs&) {
        if (MESSAGEBOX->GetType() && roster.clan == clan) Send(action, clan, id, "", npcToken);
    });
    MESSAGEBOX->Show();
}

void ChooseEmblem()
{
    if (!Leader()) return;
    Emblem image;
    image.id = roster.clan;
    wchar_t path[MAX_PATH] = {};
    OPENFILENAMEW picker = {};
    picker.lStructSize = sizeof(picker);
    picker.hwndOwner = GetActiveWindow();
    picker.lpstrTitle = L"Choose a clan emblem (resized to 32 x 32)";
    picker.lpstrFilter = L"Clan pictures (*.png, *.jpg, *.bmp)\0*.png;*.jpg;*.jpeg;*.bmp\0";
    picker.lpstrFile = path;
    picker.nMaxFile = _countof(path);
    picker.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&picker)) return;
    if (!ReadImage(path, image))
    {
        TITLEBOX("Choose a PNG, JPG or BMP up to 4 MB and 2048 x 2048.");
        return;
    }
    if (Connected() && Leader() && image.id == roster.clan)
        SENDPACKETG(reinterpret_cast<Packet*>(&image), TRUE);
}
}
