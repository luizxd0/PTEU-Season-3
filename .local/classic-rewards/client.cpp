#include "common.h"
static Status state;
static B* base(){return (B*)GetModuleHandleA("game.dll");}
static bool samePlayer(const char* name){
    // No CRT calls on the max-HP calculation path.
    if(!name||!state.name[0])return false;
    for(int i=0;i<32;i++){
        if(name[i]!=state.name[i])return false;
        if(!name[i])return true;
    }
    return false;
}
extern "C" void __stdcall TrialStatus(const Status* s){
    if(s && (s->size&65535)==sizeof(Status) && s->header==0x6a6a002d && !s->count &&
       s->marker==0x3354504c && valid(s->name) && s->claimed<=1)state=*s;
}
extern "C" void __stdcall Health(B* player){
    if(state.claimed && samePlayer((char*)player) && at<int>(player,0x174)>=2 && at<int>(player,0xb8)>=40){
        auto& maxHP=at<short>(player,0x126);
        if(maxHP>0 && maxHP<=32752)maxHP+=15;
    }
}
static bool trialItem(B* item){
    return (at<int>(item,0x1d4)==7 && at<unsigned short>(item,0x1dc)>=3 && at<int>(item,0xe0)==2)
        || (isRing(at<U>(item,24)) && at<int>(item,0xf0)==1);
}
static U duration(B* item,const char* name){
    if(!samePlayer(name)||!state.until)return 0;
    U created=at<U>(item,0x1ec);
    return created && created<state.until ? state.until-created : 0;
}
extern "C" U __fastcall Lifetime(B* item,void*){
    if(trialItem(item))return duration(item,*(const char**)0x362a3b8);
    return ((U(__fastcall*)(B*))(base()+0x133a50))(item);
}
static bool update(B* quest,B* data,B* timers){
    U q=at<U>(quest,4);
    if(q!=5041 && q!=5051)return false;
    B* item=data+0x100;
    unsigned short age=at<unsigned short>(item,0x1dc);
    unsigned short target=at<unsigned short>(item,0x1de);
    unsigned short left=at<unsigned short>(item,0x1e0);
    unsigned short goal=at<unsigned short>(item,0x1e2);
    const char* names[]={"","Bargons","Skeleton Warriors","Head Cutters","Armored Beetles","Skeleton Rangers","Titans"};
    const char* maps[]={"","Forgotten Land","Dungeon 1","Oasis or Dungeon 1","Forgotten Land","Oasis","Oasis or Battlefield of the Ancients"};
    const char* zones[]={"Forgotten Land","Oasis","Dungeon 1"};
    char title[64]{},text[150]{};
    if(age<3 && goal && left<=goal && (target==9999 || (target>=1 && target<=6))){
        sprintf_s(title,"Tier 3 - Weapon stage %u/3",age+1);
        sprintf_s(text,"Hunt %s in %s with your quest weapon. %u/%u defeated, %u left.",
            target==9999?"monsters":names[target],target==9999?zones[age]:maps[target],goal-left,goal,left);
    }else if(age>=3){
        strcpy_s(title,"Tier 3 - Weapon ready");
        sprintf_s(text,"All three stages complete. Return to %s for your rank and five-day rewards.",q==5041?"Verkan in Ricarten":"Raymon in Pillai");
    }else return false;
    strcpy_s((char*)quest+0x388,256,text);
    for(int i=0;i<81;i++){
        B* timer=timers+0x210*i;
        if(!at<int>(timer,0x64)||at<U>(timer,0x20)!=0x096a0003 || at<U>(timer,0xb4)!=q)continue;
        char* label=(char*)timer+0xe4;
        bool changed=strncmp(label,title,64)!=0;
        if(changed){
            strcpy_s(label,64,title);
            at<int>(timer,0x80)=0;
            at<int>(timer,0xcc)=0;
            at<int>(timer,0xd4)=0;
            at<int>(timer,0xd8)=0;
        }
        strcpy_s((char*)timer+0x124,150,text);
        return changed;
    }
    return false;
}
extern "C" void __stdcall Progress(B* quest,B* data){
    if(update(quest,data,base()+0xe6ee150))
        ((void(__cdecl*)(int,int))0x543a30)(25,400);
}
