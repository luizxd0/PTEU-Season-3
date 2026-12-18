#include <initializer_list>
#include "common.h"
#include <cassert>
static void patch(B* p,B op){
    DWORD old;assert(VirtualProtect(p,1,PAGE_EXECUTE_READWRITE,&old));*p=op;
    assert(VirtualProtect(p,1,old,&old));FlushInstructionCache(GetCurrentProcess(),p,1);
}
static void* bridge;
static void __declspec(naked) runProgress(B* data,B* q){
    __asm{
        push edi
        mov eax,[esp+8]
        mov edi,[esp+12]
        call bridge
        pop edi
        ret
    }
}
static void __declspec(naked) runHP(B* data){
    __asm{
        push esi
        mov esi,[esp+8]
        call bridge
        pop esi
        ret
    }
}
static B* entry(B* p){assert(*p==0xe8);return p+5+at<int>(p,1);}
static B player[0x200],equipment[0x314],q[0x500];
int main(){
    for(auto file:{"load-login\\server.dll","load-game\\server.dll","load-client\\game.dll"}){
        B* lib=(B*)LoadLibraryA(file);
        if(!lib){printf("Load failed: %s %lu\n",file,GetLastError());return 1;}
        printf("%s loaded at %p\n",file,lib);
        if(strstr(file,"client")){
            assert(VirtualAlloc((void*)0x3620000,0x10000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
            *(B**)0x362a3b8=player;
            strcpy_s((char*)player,32,"Test");
            Status s;s.until=1000000+fiveDays;s.claimed=1;strcpy_s(s.name,"Test");
            ((void(__thiscall*)(void*,U,Status*))(lib+0x5df50))(player,s.header,&s);
            at<U>(equipment,0x1d4)=7;at<U>(equipment,0xe0)=2;at<WORD>(equipment,0x1dc)=3;at<U>(equipment,0x1ec)=999990;
            auto time=(U(__fastcall*)(B*))entry(lib+0x133e0a);
            assert(time(equipment)==fiveDays+10);
            at<U>(equipment,0x1d4)=0;assert(!time(equipment));
            at<U>(equipment,24)=0x03050300;at<U>(equipment,0xf0)=1;assert(time(equipment)==fiveDays+10);
            patch(lib+0x9f39b,0xc3);bridge=lib+0x9f395;
            at<int>(player,0xb8)=51;at<int>(player,0x174)=2;at<short>(player,0x126)=444;
            runHP(player);assert(at<short>(player,0x126)==459);
            patch(lib+0x5da3f,0xc3);bridge=lib+0x5da37;
            B* timer=lib+0xe6ee150;at<int>(timer,0x64)=1;at<U>(timer,0x20)=0x096a0003;
            at<int>(timer,0xb4)=at<int>(q,4)=5041;
            strcpy_s((char*)timer+0xe4,64,"Tier 3 - Weapon stage 2/3");
            at<WORD>(equipment,0x2dc)=1;at<WORD>(equipment,0x2de)=2;
            at<WORD>(equipment,0x2e0)=39;at<WORD>(equipment,0x2e2)=40;
            runProgress(equipment,q);
            assert(strstr((char*)timer+0x124,"Skeleton Warriors") && strstr((char*)timer+0x124,"39 left"));
            puts("Installed code paths for status packet, five-day timer, HP and Q counter OK.");
        }else{
            bool login=strstr(file,"login")!=nullptr;
            int site=login?0xb4a0e:0xf0f71,old=login?0xac6e0:0xb1ef0;
            patch(lib+old,0x33);patch(lib+old+1,0xc0);patch(lib+old+2,0x40);patch(lib+old+3,0xc2);
            patch(lib+old+4,login?16:12);patch(lib+old+5,0);
            if(login)assert(((int(__thiscall*)(void*,void*,int,int,int))entry(lib+site))(nullptr,nullptr,5041,0,0)==1);
            else assert(((int(__thiscall*)(void*,void*,int,int))entry(lib+site))(nullptr,nullptr,109,-1)==1);
        }
        assert(FreeLibrary((HMODULE)lib));
    }
}
