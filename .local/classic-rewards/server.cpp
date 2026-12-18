#include "common.h"
#include "db.h"
#include <ctime>
struct User { void* unused; B* data; };
static B* base(){return (B*)GetModuleHandleA("server.dll");}
template<class T> static T fn(unsigned r){return (T)(base()+r);}
void message(User* u,const char* txt){
    // Use ChatServer::SendChat(User*, color, text) in these two server builds.
    // RVA 0x36560 expects a format string in the color slot.
    using SendChat = void(__thiscall*)(void*,User*,int,const char*);
    B* globals=at<B*>(base(),0x1757b0);
    fn<SendChat>(0x361d0)(at<void*>(globals,0x5dc),u,15,txt);
}
void notify(B* ud,Status* s){
    void* target=base()+0xa0f70;
    __asm {
        mov ecx,ud
        mov edx,s
        push 1
        call target
        add esp,4
    }
}
static bool hasRing(B* ud,U id){
    for(int i=0;i<316;i++)if(at<U>(ud,0x5594+12*i)==id)return true;
    return false;
}
static void setStats(B* item,U id){
    bool mag=id==0x03050200,range=id==0x03050400;
    at<int>(item,0xf0)=1; // non-droppable, like the trial weapon
    at<int>(item,0xa8)=40;
    at<int>(item,0x70)=range?50:40;
    at<int>(item,0x7c)=range?10:20;
    at<float>(item,0x78)=0.4f;
    at<float>(item,0x90)=mag?0.6f:0.3f;
    at<float>(item,0x94)=mag?0.3f:0.6f;
    at<float>(item,0x9c)=mag?0.f:20.f;
    at<float>(item,0xa0)=mag?20.f:0.f;
    at<float>(item,0xa4)=50.f;
}
static void issue(User* user,int job,U deadline){
    B* ud=user->data;
    U id=ringID(job);
    if(hasRing(ud,id))return;
    B* def=fn<B*(__stdcall*)(U)>(0x66e40)(id);
    if(!def){report("Missing reward ring template");return;}
    B* service=at<B*>(at<B*>(base(),0x1757b0),0x5f4);
    alignas(8) B item[0x214]{};
    fn<void(__thiscall*)(void*,B*,B*,int,int,int,int,int,int,int,int)>(0x67fe0)(service,item,def,0x22,0,0,0,0,0,0,0);
    if(at<U>(item,24)!=id || !item[28]){report("Unexpected ring template");return;}
    setStats(item,id);
    fn<int(__thiscall*)(void*,B*,U)>(0x6b700)(service,item,deadline-fiveDays);
    if(!fn<int(__stdcall*)(B*,B*)>(0x67f70)(ud,item)){report("Cannot register ring");return;}
    fn<void(__stdcall*)(B*,B*,int)>(0x6ba50)(ud,item,1);
    message(user,"> Tier 3: your weapon and ring expire five days after hand-in. Return for +15 HP.");
    report("Tier 3 ring issued");
}
static void syncTrial(User* user,int npc){
    if(!user||!user->data)return;
    B* ud=user->data;
    const char* account=(char*)ud+0x20;
    const char* name=(char*)ud+0xa4;
    if(!valid(name))name=(char*)ud+0x40;
    if(!valid(name)||!valid(account))return;
    Db db;
    const char* sql=npc==109?"EXEC dbo.PTLocalRank3 ?,?,109":npc==87?"EXEC dbo.PTLocalRank3 ?,?,87":"EXEC dbo.PTLocalRank3 ?,?,0";
    if(!db.open() || !db.run(sql,account,name) || !db.row()){report("Cannot load Tier 3 status");return;}
    int job=db.number(1);Status packet;
    packet.until=db.number(2);packet.claimed=db.number(3);
    int fresh=db.number(4);
    strcpy_s(packet.name,name);
    notify(ud,&packet);
    if(job<1 || job>10 || packet.until<fiveDays)return;
    if(fresh){message(user,"> Tier 3 complete! Your maximum HP permanently increased by 15.");report("Tier 3 health claimed");}
    if(!npc && !packet.claimed){
        if(time(nullptr)<packet.until) issue(user,job,packet.until);
        else message(user,"> Your five-day trial has ended. Visit your Skill Master for +15 HP.");
    }
}
extern "C" int __fastcall Completed(void* self,void*,User* u,int id,int login,int force){
    int result=fn<int(__thiscall*)(void*,User*,int,int,int)>(0xac6e0)(self,u,id,login,force);
    if(!id||id==5041||id==5051)syncTrial(u,0);
    return result;
}
extern "C" int __fastcall Master(void* self,void*,User* u,int npc,int automatic){
    if(automatic==-1 && (npc==109||npc==87))syncTrial(u,npc);
    return fn<int(__thiscall*)(void*,User*,int,int)>(0xb1ef0)(self,u,npc,automatic);
}
static bool safeName(const char* name){
    if(!valid(name) || strpbrk(name,".\\/:*?\"<>|") || name[strlen(name)-1]==' ')return false;
    for(auto p=(const unsigned char*)name;*p;p++)if(*p<32)return false;
    return true;
}
struct RemovePacket{U size,opcode,padding[3];char account[32],name[32];};
static_assert(sizeof(RemovePacket)==84);
static bool accepted(B* ud,RemovePacket* p){
    return ud && p && (p->size&65535)==84 && p->opcode==0x48470087 && valid((char*)ud+32)
        && valid(p->account) && !_stricmp((char*)ud+32,p->account) && safeName(p->name);
}
template<class Database> bool archive(Database& db,const char* account,const char* name){
    if(!db.open()||!db.begin()||!db.run("EXEC dbo.PTLocalArchive ?,?",account,name)||!db.row())return false;
    int cid=db.number(1); if(cid<=0)return false;
    const char* folder="Data\\CharacterDelete";
    if(!CreateDirectoryA(folder,nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS)return false;
    char source[160],dest[160];
    sprintf_s(source,"Data\\Character\\%s.chr",name);
    sprintf_s(dest,"%s\\%s.%d.chr",folder,name,cid);
    auto attrs=GetFileAttributesA(source);
    if(attrs==INVALID_FILE_ATTRIBUTES || (attrs&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))return false;
    if(!MoveFileA(source,dest))return false;
    if(!db.finish(true)){
        if(!MoveFileA(dest,source))report("Archive rollback needs attention: character remains in CharacterDelete");
        return false;
    }
    return true;
}
extern "C" void __stdcall RemoveCharacter(B* ud,RemovePacket* p){
    if(!accepted(ud,p)){report("Character removal rejected: invalid selection or account");return;}
    Db db;
    if(!archive(db,(char*)ud+32,p->name))report("Character removal declined or rolled back (check ownership, clan and archive)");
    else report("Character archived and removed");
}
