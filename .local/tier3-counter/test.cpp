#include <initializer_list>
#include "common.h"
#include <cassert>
static void patch(B* p,B op){
    DWORD old;assert(VirtualProtect(p,1,PAGE_EXECUTE_READWRITE,&old));*p=op;
    assert(VirtualProtect(p,1,old,&old));FlushInstructionCache(GetCurrentProcess(),p,1);
}
// TLS and the embedded CRT startup are disabled only on test copies. Route
// the internal printf shim through the initialized test CRT instead.
static int __cdecl printText(char* dst,int size,int limit,const char* fmt,va_list args){
    return _vsnprintf_s(dst,size,limit,fmt,args);
}
static void __declspec(naked) formatShim(){
    __asm {
        push ebp
        mov ebp,esp
        push [ebp+20]
        push [ebp+12]
        push [ebp+8]
        push edx
        push ecx
        call printText
        mov esp,ebp
        pop ebp
        ret
    }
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
static LONG WINAPI diagnostic(EXCEPTION_POINTERS* e){
    puts("Trap"); auto c=e->ContextRecord;
    printf("Exception %lx at %lx accessing %lx, eax=%lx ecx=%lx edx=%lx\n",e->ExceptionRecord->ExceptionCode,c->Eip,e->ExceptionRecord->ExceptionInformation[1],c->Eax,c->Ecx,c->Edx);
    ExitProcess(10);
}
int main(){
    setvbuf(stdout, nullptr, _IONBF,0);
    AddVectoredExceptionHandler(1,diagnostic);
    for(auto file:{"load-client\\game.dll"}){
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
            // Simulate only the engine globals and active quest list. Invoke the game's
            // original OnRenderTimer and AddSkillInfo in the relocated client image.
            assert(VirtualAlloc((void*)0x3670000,0x10000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
            B* writer=lib+0x5e80;
            int diff=(B*)&formatShim-writer-5;
            patch(writer,0xe9);
            for(int i=0;i<4;i++)patch(writer+i+1,((B*)&diff)[i]);
            char* left=(char*)0x36762a0;
            char* right=(char*)0x3677628;
            B engine[0x200]{},questGame[16]{},list[16]{},hopy[0x500]{};
            at<B*>(lib,0x298e24)=at<B*>(engine,0x130)=at<B*>(engine,8)=at<B*>(engine,0x1c)=engine;
            B* rows[]={hopy,q};
            at<B*>(questGame,8)=list;
            at<B**>(list,4)=rows;at<B**>(list,8)=rows+2;
            at<int>(hopy,4)=1001;at<WORD>(hopy,0x30)=10;at<WORD>(hopy,0x44)=3;
            strcpy_s((char*)hopy+0x58,32,"Hopy");
            auto check=[&](int id,const char* title,const char* count){
                at<int>(timer,0xb4)=id;
                *left=*right=0;
                int lines=((int(__thiscall*)(void*,B*))(lib+0x5d290))(questGame,timer);
                assert(lines==(*title?1:0));
                assert(!strcmp(left,title) && !strcmp(right,count));
            };
            check(1001,"Hopy:\r","3/10\r");
            puts("Native control: Hopy 3/10");
            const char* label[]={"Monsters:\r","Bargon:\r","Skeleton Warrior:\r","Head Cutter:\r","Armored Beetle:\r","Skeleton Ranger:\r","Titan:\r"};
            int goals[3][3]={{30,40,50},{25,35,45},{50,70,100}};
            for(int job=1;job<=10;job++){
                int kind=job==3||job==5?1:job==7||job==8||job==10?2:0;
                int id=job<=4||job==9?5041:5051;
                at<int>(q,4)=id;
                for(int age=0;age<3;age++){
                    int target=kind==2?0:1+age+kind*3;
                    int goal=goals[kind][age];
                    sprintf_s((char*)timer+0xe4,64,"Tier 3 - Weapon stage %d/3",age+1);
                    at<WORD>(equipment,0x2dc)=age;at<WORD>(equipment,0x2de)=target?target:9999;
                    at<WORD>(equipment,0x2e2)=goal;
                    for(int kills:{0,1,goal-1,goal}){
                        at<int>(timer,0xb4)=id;
                        at<WORD>(equipment,0x2e0)=goal-kills;
                        runProgress(equipment,q);
                        auto text=(char*)timer+0x124;
                        assert(strstr(text,"quest weapon.") && !strstr(text,"/") && !strstr(text,"left") && !strstr(text,"defeated"));
                        char value[32];sprintf_s(value,"%d/%d\r",kills,goal);
                        check(id,label[target],value);
                        assert(!at<WORD>(q,0x30) && !at<WORD>(q,0x44));
                        check(1001,"Hopy:\r","3/10\r");
                    }
                }
                strcpy_s((char*)timer+0xe4,64,"Tier 3 - Weapon ready");
                at<int>(timer,0xb4)=id;
                at<WORD>(equipment,0x2dc)=3;
                runProgress(equipment,q);
                assert(strstr((char*)timer+0x124,"Return"));
                check(id,"","");
            }
            puts("120 native Tier 3 counter checks across all classes, Hopy isolation and hand-in passed.");
            puts("Five-day timer, status packet and HP checks passed.");
        }
        FreeLibrary((HMODULE)lib);
    }
}
