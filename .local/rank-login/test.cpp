// Local 32-bit regression test. Only use the isolated server.dll loader fixtures.
// Exercise the built extension and real SendChat. Stub SQL, engine and network I/O.
#include "../classic-rewards/common.h"
#include <cassert>
#include <ctime>
#include <initializer_list>
struct User { void* unused; B* data; };
static B ud[0x7000],services[0x600],definition[0x214];
static User user{nullptr,ud};
static int stats[5],chats,items,statuses;
static char lastChat[256];
static void stub(B* code,void* target){
    DWORD old;
    assert(VirtualProtect(code,5,PAGE_EXECUTE_READWRITE,&old));
    code[0]=0xe9;
    at<U>(code,1)=U(target)-U(code+5);
    assert(VirtualProtect(code,5,old,&old));
    FlushInstructionCache(GetCurrentProcess(),code,5);
}
static B* symbol(B* ext,const char* name){
    FILE* f=nullptr;
    assert(!fopen_s(&f,"ClassicServer.map","r"));
    char line[1024],key[256];U addr=0;
    while(fgets(line,sizeof line,f)){
        if(sscanf_s(line," %*x:%*x %255s %x",key,256u,&addr)==2 && !strcmp(key,name)){
            fclose(f);
            assert(addr>=0x10001000 && addr<0x10018000);
            return ext+ (addr-0x10000000);
        }
    }
    abort();
}
static bool __fastcall openDb(void*,void*,const char*){return true;}
static bool __fastcall query(void*,void*,const char* sql,const char* acct,const char* name){
    assert(strstr(sql,"PTLocalRank3") && !strcmp(acct,"fixture") && !strcmp(name,"Test"));
    return true;
}
static short __stdcall fetch(void*){return 0;}
static int __fastcall number(void*,void*,int col){assert(col>0 && col<5);return stats[col];}
static int __fastcall complete(void*,void*,User*,int,int,int){return 42;}
static int __fastcall master(void*,void*,User*,int,int){return 43;}
static B* __stdcall lookup(U id){at<U>(definition,24)=id;return definition;}
static void __fastcall createItem(void*,void*,B* item,B* def,int,int,int,int,int,int,int,int){
    at<U>(item,24)=at<U>(def,24);item[28]='R';
}
static int __fastcall stamp(void*,void*,B*,U start){assert(start+fiveDays==U(stats[2]));return 1;}
static int __stdcall registerItem(B* data,B* item){
    assert(data==ud && at<U>(item,24)==ringID(stats[1]));
    at<U>(ud,0x6398)=at<U>(item,24);
    return 1;
}
static void __stdcall sendItem(B*,B*,int){++items;}
static void __fastcall capture(B* data,B* packet){
    assert(data==ud);
    if(at<U>(packet,4)==0x6a6a002d){
        assert(at<U>(packet,16)==U(stats[2]) && at<U>(packet,20)==U(stats[3]));
        ++statuses;return;
    }
    assert(at<U>(packet,4)==0x48471005 && at<U>(packet,8)==15 && !at<U>(packet,12));
    strcpy_s(lastChat,(char*)packet+16);
    assert(at<WORD>(packet,0)==strlen(lastChat)+28);
    ++chats;
}
static B* callTarget(B* site){assert(*site==0xe8);return site+5+at<int>(site,1);}
int main(){
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
    strcpy_s((char*)ud+32,32,"fixture");
    strcpy_s((char*)ud+0xa4,32,"Test");
    B* ext=(B*)LoadLibraryA(".\\ClassicServer.dll");assert(ext);
    stub(symbol(ext,"?open@Db@@QAE_NPBD@Z"),openDb);
    stub(symbol(ext,"?run@Db@@QAE_NPBD00@Z"),query);
    stub(symbol(ext,"?number@Db@@QAEHH@Z"),number);
    stub(symbol(ext,"_SQLFetch@4"),fetch);
    for(bool login:{true,false}){
        B* lib=(B*)LoadLibraryA(login?"..\\classic-rewards\\load-login\\server.dll":"..\\classic-rewards\\load-game\\server.dll");
        assert(lib && lib==(B*)GetModuleHandleA("server.dll"));
        at<B*>(lib,0x1757b0)=services;
        at<B*>(services,0x5dc)=at<B*>(services,0x5f4)=services;
        stub(lib+0xa0f70,capture);
        stub(lib+0xac6e0,complete);
        stub(lib+0xb1ef0,master);
        stub(lib+0x66e40,lookup);
        stub(lib+0x67fe0,createItem);
        stub(lib+0x6b700,stamp);
        stub(lib+0x67f70,registerItem);
        stub(lib+0x6ba50,sendItem);
        for(int job=1;job<=10;job++){
            chats=items=statuses=0;
            at<U>(ud,0x6398)=0;
            stats[1]=job; stats[2]=int(time(nullptr))+86400;stats[3]=stats[4]=0;
            if(login){
                using Finish=int(__thiscall*)(void*,User*,int,int,int);
                auto handin=(Finish)callTarget(lib+0xb4a0e);
                auto load=(Finish)callTarget(lib+0xaf2c5);
                int id=(job<=4||job==9)?5041:5051;
                assert(handin(services,&user,id,0,0)==42);
                assert(chats==1 && items==1 && statuses==1 && strstr(lastChat,"weapon and ring"));
                assert(load(services,&user,0,1,0)==42);
                assert(chats==1 && items==1 && statuses==2);
                at<U>(ud,0x6398)=0; // Crash before inventory save.
                assert(load(services,&user,0,1,0)==42);
                assert(chats==2 && items==2 && statuses==3 && strstr(lastChat,"weapon and ring"));
                stats[2]=int(time(nullptr))-90;
                assert(load(services,&user,0,1,0)==42);
                assert(chats==3 && items==2 && statuses==4 && strstr(lastChat,"trial has ended"));
            }else{
                using Talk=int(__thiscall*)(void*,User*,int,int);
                auto talk=(Talk)callTarget(lib+0xf0f71);
                stats[2]=int(time(nullptr))-90;
                stats[3]=stats[4]=1;
                int npc=(job<=4||job==9)?109:87;
                assert(talk(services,&user,npc,-1)==43);
                assert(chats==1 && statuses==1 && strstr(lastChat,"maximum HP"));
                stats[4]=0;
                assert(talk(services,&user,npc,-1)==43);
                assert(chats==1 && statuses==2);
            }
        }
        assert(FreeLibrary((HMODULE)lib));
        puts(login?"PASS: hand-in, relog with/without ring and expiry, 10 classes":"PASS: both Skill Masters, first and repeat visits, 10 classes");
    }
}
