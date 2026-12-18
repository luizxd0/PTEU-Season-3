#include "QuestWeaponRecord.h"
// Compatibility layer for the bundled Win32 quest code. Only the two
// initial quest registration calls (accept, login) go through Register.
using Byte = unsigned char;
using Word = unsigned short;
struct Item {
    Byte header[24];
    unsigned id;
    Byte body[0x1d4-28];
    int craft, effect;
    Word age, monster, remaining, required;
    Byte tail[0x214-0x1e4];
};
static_assert(sizeof(Item)==0x214);
struct User { void* unused; Byte* data; };
struct Update { int packet[2], id; };
struct Slot { unsigned id, chk1, chk2; };
extern "C" {
void __stdcall Original(User*,Update*,int);
int __stdcall Create(User*,Item*,int);
int __stdcall Add(Byte*,Item*);
void __stdcall Send(Byte*,Item*,int);
void __stdcall MonsterName(User*,int);

int __stdcall Targets(Item* item, unsigned stage) {
    unsigned type = (item->id >> 16) & 255;
    unsigned monster=0, count=0;
    if (stage>=1 && stage<=3) {
        if (type==4 || type==9) {
            monster=9999;
            count=stage==1 ? 50 : stage==2 ? 70 : 100;
        } else {
            bool ranged = type==6 || type==8;
            monster=stage+(ranged?3:0);
            count=stage*10+(ranged?15:20);
        }
    }
    item->monster=Word(monster);
    item->remaining=item->required=Word(count);
    return 1;
}

void __stdcall Register(User* user, Update* update, int initial) {
    Original(user,update,initial);
    if (!initial || !update || (update->id!=5041 && update->id!=5051) || !user || !user->data) return;
    Item weapon;
    if (!Create(user,&weapon,0) || !weapon.id || weapon.craft!=7) return;
    Slot* slots = reinterpret_cast<Slot*>(user->data+0x5594);
    for (int i=0;i<316;i++)
        if (slots[i].id==weapon.id &&
            !IsSavedNormalWeapon(*reinterpret_cast<Byte**>(user->data+0xaec8),weapon.id,slots[i].chk1,slots[i].chk2)) return;
    if (Add(user->data,&weapon)) {
        Send(user->data,&weapon,1);
        MonsterName(user,weapon.monster);
    }
}
}
