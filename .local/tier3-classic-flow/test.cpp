#define main OldChecks
#include "oldchecks.h"
#undef main
#include "flow.cpp"
static int registered, created, added, sent, named;
using TargetFn=int(__stdcall*)(Item*,unsigned);
static TargetFn target;
void __stdcall Original(User*, Update*, int){ registered++; }
int __stdcall Create(User*,Item* item,int age){
    assert(age==0); created++;
    *item={}; item->id=0x01050900; item->craft=7;
    return target(item,1);
}
int __stdcall Add(Byte* data, Item* item){
    auto slots=(Slot*)(data+0x5594);
    assert(slots[315].id==0);
    slots[315].id=item->id; added++; return 1;
}
void __stdcall Send(Byte*,Item* item,int flag){
    assert(flag && item->monster==1 && item->required==30 && item->remaining==30); sent++;
}
void __stdcall MonsterName(User*,int id){ assert(id==1);named++; }
static void Hook(Byte* p,void* address){
    *p=0xe9; *(unsigned*)(p+1)=unsigned(address)-unsigned(p+5);
}
static Byte* kill;
__declspec(naked) static void __cdecl Kill(Byte* item,Byte* unit,Byte* manager){
    __asm{
        push esi
        push ebx
        push edi
        mov esi,[esp+16]
        mov ebx,[esp+20]
        mov edi,[esp+24]
        call dword ptr [kill]
        pop edi
        pop ebx
        pop esi
        ret
    }
}
static Byte player[0x210], manager[0x44], unit[0x3a80], mapdata[0x2000], equipped[0x314], data[0xb000];
int main(int argc,char** argv){
    assert(argc==4);
    Byte* client=MapImage(argv[3]);
    // Replace only the process's stage table address in our test copy.
    Byte* table[]={mapdata};
    Byte* bridge=client+0x5d620+*(int*)(client+0x5d61c);
    assert(*(unsigned*)(bridge+20)==0xcf4748);
    *(void**)(bridge+20)=table;
    *(void**)(manager+0x40)=player;
    kill=client+0x5d5ec;
    client[0x5d698]=0xc3; // no unrelated quest bookkeeping
    client[0x5d64b]=0xc3; // no network traffic on maturity
    Item& item=*(Item*)(equipped+0x100);
    auto check=[&](int monster,int mapid,bool credit){
        *(int*)(unit+0x3a74)=monster;
        *(int*)(mapdata+0x1fd4)=mapid;
        int before=item.remaining;
        Kill(equipped,unit,manager);
        assert(item.remaining==before-int(credit));
    };
    for (int i=1;i<=2;i++){
        Byte* server=MapImage(argv[i]);
        target=(TargetFn)(server+0xa9210);
        for(int t:{1,2,4,5,6,7,8,9,10}){
            item={}; item.id=0x01000000|(t<<16);item.craft=7;
            bool caster=t==4 || t==9, ranged=t==6 || t==8;
            int maps[]={8,10,13}, amounts[]={50,70,100};
            for(int age=0;age<3;age++){
                item.age=age;
                assert(target(&item,age+1));
                int mon=caster?9999:age+(ranged?4:1);
                int goal=caster?amounts[age]:10*age+(ranged?25:30);
                assert(item.monster==mon && item.remaining==goal && item.required==goal);
                check(110,11,false);
                if(caster) check(80,maps[(age+1)%3],false);
                else check(mon+1,10,false);
                for(int k=0;k<goal;k++) check(caster?80:mon,maps[age],true);
                check(caster?80:mon,maps[age],false);
            }
            assert(target(&item,4) && !item.monster && !item.remaining && !item.required);
            check(1,10,false);
        }
        printf("Server %d and client: all weapon types, three stages, wrong targets/maps, full counters and stop passed.\n",i);
        if(i==1){
            Hook(server+0xff740,memset); Hook(server+0xb3900,Original);Hook(server+0xa8820,Create);
            Hook(server+0x67f70,Add);Hook(server+0x6ba50,Send);Hook(server+0xb7a50,MonsterName);
            using Reg=void(__stdcall*)(User*,Update*,int);
            User u{nullptr,data}; Update up{};
            for(int site:{0xb2a52,0xb78d3}){
                Reg reg=(Reg)(server+site+5+*(int*)(server+site+1));
                for(int q:{5040,5050,5000,5041,5051}){
                    up.id=q; memset(data,0,sizeof data);
                    int expected=q==5041 || q==5051;
                    registered=created=added=sent=named=0;
                    reg(&u,&up,1);reg(&u,&up,1);
                    assert(registered==2 && created==2*expected && added==expected && sent==expected && named==expected);
                    memset(data,0,sizeof data); reg(&u,&up,1);
                    assert(added==2*expected && sent==2*expected);
                }
            }
            // Same base ID with a matching saved signature. Only a normal weapon allows the grant.
            Byte file[0x800]{};
            unsigned size=0x6f0+4;
            
            
            // encode 44 literal bytes and a zero run to the craft field, then the tail
            size=0x6f4; file[size++]=44;
            *(unsigned*)(file+size+0x14)=11;
            *(unsigned*)(file+size+0x20)=22;
            *(unsigned*)(file+size+0x28)=0x01050900;
            size+=44;
            for(int j=0;j<4;j++) file[size++]=0xee; // 4*110=440
            file[size++]=1; int craft=size++; file[size++]=0xbf;
            *(unsigned*)file=size; *(unsigned*)(file+0x6e4)=1;
            *(unsigned*)(file+0x6ec)=size-0x6f0;
            *(unsigned*)(file+0x6f0)=size-0x6f0;
            for(int flag:{7,0,1}){
                memset(data,0,sizeof data); *(Byte**)(data+0xaec8)=file;
                *(Slot*)(data+0x5594)={0x01050900,11,22};
                file[craft]=flag; added=0;
                up.id=5041;
                ((Reg)(server+0xb78d8+*(int*)(server+0xb78d4)))(&u,&up,1);
                assert(added==(flag!=7));
            }
            puts("Shared base ID test passed for quest and normal variants.");
            puts("Login and acceptance hooks: missing/existing weapon, cancellation recovery and unrelated quests passed with stubbed game services.");
        }
        VirtualFree(server,0,MEM_RELEASE);
    }
    VirtualFree(client,0,MEM_RELEASE);
    return OldChecks(argc,argv);
}

