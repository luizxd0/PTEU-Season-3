#include <windows.h>
#include <assert.h>
#include <stdio.h>
#include <fstream>
#include <iterator>
#include <vector>

static void* sqlEntry;
static void* vampEntry;

static BYTE* MapImage(const char* path) {
    std::ifstream stream(path, std::ios::binary);
    std::vector<char> file((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    assert(!file.empty());
    auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(file.data());
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS32*>(file.data() + dos->e_lfanew);
    auto memory = static_cast<BYTE*>(VirtualAlloc(nullptr, nt->OptionalHeader.SizeOfImage,
                                                MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    assert(memory);
    auto section = IMAGE_FIRST_SECTION(nt);
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i)
        memcpy(memory + section[i].VirtualAddress, file.data() + section[i].PointerToRawData,
               section[i].SizeOfRawData);
    return memory;
}

static void ReturnConstant(BYTE* address, unsigned value) {
    address[0] = 0xB8;
    memcpy(address + 1, &value, 4);
    address[5] = 0xC3;
}

__declspec(naked) static int __cdecl RunSql(int unused, int type, char* destination, int size, int indicator) {
    __asm {
        push ebp
        mov ebp, esp
        push ebx
        sub esp, 20h
        mov ebx, [ebp + 10h]
        mov eax, [ebp + 18h]
        mov [esp + 0Ch], eax
        call dword ptr [sqlEntry]
        add esp, 20h
        pop ebx
        pop ebp
        ret
    }
}

struct Quest {
    int unused;
    int id;
};
struct QuestList {
    int unused;
    Quest** begin;
    Quest** end;
};

static int __fastcall IsActive(QuestList* list, void*, int id) {
    for (Quest** current = list->begin; current != list->end; ++current)
        if ((*current)->id == id)
            return 1;
    return 0;
}

__declspec(naked) static int __cdecl RunVamp(void* manager, int* maximum) {
    __asm {
        push ebp
        mov ebp, esp
        push ebx
        push esi
        push edi
        sub esp, 340h
        mov eax, [ebp + 8]
        call dword ptr [vampEntry]
        mov edx, [ebp + 0Ch]
        mov ecx, [ebp - 324h]
        mov [edx], ecx
        add esp, 340h
        pop edi
        pop esi
        pop ebx
        pop ebp
        ret
    }
}

static void CheckVamp(int firstId, int secondId, bool accepted) {
    Quest first{0, firstId}, second{0, secondId};
    Quest* quests[2]{&first, &second};
    QuestList list{0, quests, quests + 2};
    void* holder[3]{nullptr, nullptr, &list};
    char manager[0x100]{};
    *reinterpret_cast<void**>(manager + 0xF8) = holder;
    int maximum = 0;
    assert(RunVamp(manager, &maximum) == static_cast<int>(accepted));
    assert(maximum == 3);
}

int main(int argc, char** argv) {
    assert(argc == 4);
    for (int index = 1; index <= 2; ++index) {
        BYTE* server = MapImage(argv[index]);
        ReturnConstant(server + 0xE6022, 1);
        ReturnConstant(server + 0xE5FDA, 6);
        sqlEntry = server + 0xE5FD4;
        char previous[] = "Bee Dog";
        assert(RunSql(0, 4, previous, sizeof(previous), -1) == 1 && previous[0] == 0);
        char actual[] = "Vamp";
        assert(RunSql(0, 4, actual, sizeof(actual), 4) == 1 && !strcmp(actual, "Vamp"));
        char numeric[] = "unchanged";
        assert(RunSql(0, 2, numeric, sizeof(numeric), -1) == 1 && !strcmp(numeric, "unchanged"));
        assert(RunSql(0, 4, numeric, 0, -1) == 1 && !strcmp(numeric, "unchanged"));
        assert(RunSql(0, 4, nullptr, 20, -1) == 1);
        assert(RunSql(0, 6, numeric, sizeof(numeric), -1) == 6);
        VirtualFree(server, 0, MEM_RELEASE);
    }
    BYTE* client = MapImage(argv[3]);
    ReturnConstant(client + 0xBBCBC, 1);
    ReturnConstant(client + 0xBC012, 0);
    client[0x8300] = 0xB8;
    *reinterpret_cast<void**>(client + 0x8301) = reinterpret_cast<void*>(&IsActive);
    client[0x8305] = 0xFF;
    client[0x8306] = 0xE0;
    vampEntry = client + 0xBBC6C;
    CheckVamp(5040, 2000, true);
    CheckVamp(2000, 5040, true);
    CheckVamp(5050, 2000, true);
    CheckVamp(2000, 5050, true);
    CheckVamp(5040, 5050, true);
    CheckVamp(2000, 2001, false);
    CheckVamp(5041, 5051, false);
    VirtualFree(client, 0, MEM_RELEASE);
    printf("Both server SQL bridges and the client Vamp filter passed native execution checks.\n");
return 0;}
