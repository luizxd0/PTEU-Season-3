#include <windows.h>
#include <cassert>
#include <cstdio>
#include <initializer_list>
using B=unsigned char;
static B connection[0x900]{};
static int warnings, errors, diagnostics, calls, rows;
static short result;
static void* timer;
static short __stdcall execute(void* h){assert(h==connection);++calls;return result;}
static short __stdcall rowCount(void* h,int* count){assert(h==connection);*count=rows;return 0;}
static void __cdecl emitWarning(void*,const char* fmt,...){assert(strstr(fmt,"No row was updated"));++warnings;}
static void __cdecl emitError(void*,const char* fmt,...){assert(strstr(fmt,"Error"));++errors;}
static void __fastcall diagnostic(int,void*){++diagnostics;}
static void replace(B* code, const void* data, int length){
    DWORD old;
    assert(VirtualProtect(code,length,PAGE_EXECUTE_READWRITE,&old));
    memcpy(code,data,length);
    assert(VirtualProtect(code,length,old,&old));
    FlushInstructionCache(GetCurrentProcess(),code,length);
}
static void stub(B* code,void* fn){
    B j[5]={0xe9};
    *(DWORD*)(j+1)=DWORD(fn)-DWORD(code+5);
    replace(code,j,5);
}
static void __declspec(naked) run(B* db){
    __asm{
        push esi
        mov esi,[esp+8]
        call timer
        pop esi
        ret
    }
}
int main(){
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
    HMODULE ext=LoadLibraryA("..\\..\\Server-Files\\login-server\\ClassicServer.dll");
    assert(ext);
    *(B**)(connection+16)=connection;
    *(int*)(connection+0x880)=*(int*)(connection+0x884)=1;
    for(auto file:{"old-login\\server.dll","old-game\\server.dll","test-login\\server.dll","test-game\\server.dll"}){
        bool old=file[0]=='o';
        B* lib=(B*)LoadLibraryA(file);assert(lib);
        auto ex=&execute;auto rc=&rowCount;
        replace(lib+0x12c260,&ex,4);
        replace(lib+0x12c264,&rc,4);
        stub(lib+0x7c3b0,emitWarning);
        stub(lib+0x7c130,emitError);
        stub(lib+0xe5020,diagnostic);
        // Return after the timer call, where the real server closes the connection.
        replace(lib+0x6e086,"\xc3",1);
        timer=lib+0x6e07f;
        for(int test:{0,1,2,3}){
            calls=errors=warnings=diagnostics=0;
            rows=test==0?1:0;
            result=test==2?100:test==3?-1:0; // SQL_NO_DATA and SQL_ERROR
            run(connection);
            assert(calls==1 && errors==(test==3) && warnings==(old && (test==1||test==2)));
            assert(diagnostics==errors+warnings);
        }
        // Other queries still use the strict helper.
        calls=errors=warnings=diagnostics=rows=result=0;
        ((int(__thiscall*)(void*))(lib+0xe59b0))(connection);
        assert(calls==1 && warnings==1 && !errors);
        printf("%s PASS: updated, zero rows, SQL_NO_DATA, SQL_ERROR and strict unrelated update\n",file);
        assert(FreeLibrary((HMODULE)lib));
    }
}
