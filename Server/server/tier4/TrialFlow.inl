// Shared by the source server and the adapter for the bundled server build.
constexpr int verkanQuest=5060, raymonQuest=5070, arena=32;
constexpr unsigned royalAmulet=0x07010d00;
using RoyalAmulet::Target;
using RoyalAmulet::targets;
int quest(Player* p){
    int job=playerClass(p);
    if(job<1||job>10)return 0;
    return job<=4||job==9?verkanQuest:raymonQuest;
}
const Target& assigned(Player* p){
    return RoyalAmulet::forLevel(level(p));
}
void directions(Player* p){
    char msg[120];
    RoyalAmulet::describe(msg,sizeof msg,level(p));
    chat(p,msg);
}
constexpr int firstHunt=14600, routes=12;
int startOfTribe(int finalQuest){return firstHunt+(finalQuest==raymonQuest?2*routes:0);}
int finishedHunt(Player* p,int base,int stage){
    for(int route=0;route<routes;route++){
        int id=startOfTribe(base)+2*route+stage-1;
        if(questStatus(p,id)==4)return id;
    }
    return 0;
}
int firstAssignment(Player* p,int base){
    int band=static_cast<int>(&assigned(p)-targets);
    return startOfTribe(base)+4*band+2*(characterID(p)%2);
}
int eligible(Player* p,int id,int display){
    bool hunt=id>=firstHunt&&id<firstHunt+4*routes;
    if(!hunt&&id!=5063&&id!=5073&&id!=5060&&id!=5070)return 1;
    if(!validPlayer(p)||rank(p)!=2)return 0;
    int base=quest(p);
    if(!base||questStatus(p,base)==4)return 0;
    if(!hunt){
        if(id!=base&&id!=base+3)return 0;
        if(!finishedHunt(p,base,2))return 0;
        return id==base+3||(!active(p,id)&&action(p,base,"paid")==1);
    }
    int offset=id-startOfTribe(base);
    if(offset<0||offset>=2*routes)return 0;
    int first=finishedHunt(p,base,1);
    if(offset%2)return first==id-1;
    if(first||id!=firstAssignment(p,base))return 0;
    if(!learnedSkills(p)){
        if(display)chat(p,"Learn every Tier 1, 2 and 3 skill before starting your Tier 4 trial.");
        return 0;
    }
    return 1;
}
int finishStatus(Player* p,int id){
    int status=questStatus(p,id);
    if((id==5060||id==5070)&&active(p,id))
        return action(p,id,"status")==2 ? 3 : 1;
    return status;
}
// Reserve a paid attempt only once. The NPC path remains available after a
// failed spawn or an interrupted connection.
int enterDuel(QuestService* self,Player* p,int id,int& automatic);
int master(QuestService* self,Player* p,int npc,int& automatic){
    if(!validPlayer(p)||automatic!=-1||(npc!=109&&npc!=87))return 0;
    int id=quest(p),town=id==verkanQuest?3:21;
    if(npc!=(id==verkanQuest?109:87)||mapID(p)!=town)return 0;
    if(auto amulet=active(p,id+3)){
        directions(p);
        showDialog(self,p,id+3,collected(amulet)?3:2);
        return 1;
    }
    if(!active(p,id)){
        if(rank(p)==2&&questStatus(p,id)!=4&&finishedHunt(p,id,2)){
            int paid=action(p,id,"paid");
            if(paid<0){chat(p,"The trial is temporarily unavailable. Speak to me again.");return 1;}
            if(!paid)directions(p);
            automatic=paid?id:id+3;
            return 0;
        }
        return 0;
    }
    return enterDuel(self,p,id,automatic);
}
int enterDuel(QuestService* self,Player* p,int id,int& automatic){
    int state=action(p,id,"enter");
    if(state<0){chat(p,"The arena is temporarily unavailable. Speak to me again.");return 1;}
    if(state==2){
        showDialog(self,p,id,3);
        return 1;
    }
    if(state==0){
        directions(p);
        automatic=id+3;
        return 0;
    }
    if((id==raymonQuest && !prepareRaymon()) || !spawnMaster(p)){
        action(p,id,"refund");
        chat(p,"The arena could not open. Your entry is available for another attempt.");
        return 1;
    }
    warp(p,22497,9605,arena);
    return 1;
}
// Only the login server's incremental acceptance can start a new duel.
// Full login snapshots and later progress updates must never spend an entry.
void accepted(QuestService* self,Player* p,int id){
    if(!validPlayer(p)||!id||id!=quest(p)||rank(p)!=2||!active(p,id))return;
    if(mapID(p)!=(id==verkanQuest?3:21)||active(p,id+3))return;
    int automatic=-1;
    if(!enterDuel(self,p,id,automatic)&&automatic==id+3)
        showDialog(self,p,id+3,1);
}
// On a retry the duel is already active. Only a confirmed amulet hand-in
// (never a cancellation) can spend the replacement amulet and reopen it.
void amuletFinished(Player* p,int amulet){
    if(!validPlayer(p)||rank(p)!=2)return;
    int id=quest(p);
    if(!id||amulet!=id+3||!active(p,amulet)||!active(p,id))return;
    if(mapID(p)!=(id==verkanQuest?3:21))return;
    int automatic=-1;
    enterDuel(questService(),p,id,automatic);
}
void removed(Player* p,int id){
    if(!validPlayer(p)||!id||id!=quest(p)||mapID(p)!=arena)return;
    // A cancellation also needs an exit, but grants no reward.
    if(id==verkanQuest)warp(p,2592,-18566,3);
    else warp(p,2287,74131,21);
}
// A concession and a lethal hit can both fire for the same private duel.
// Recording the win before requesting completion also permits a town retry.
void concede(Player* p,Monster* unit){
    int id=quest(p);
    if(!id||!unit||mapID(p)!=arena||!active(p,id)||!playerID(p))return;
    if(monsterID(unit)!=(id==verkanQuest?1197:1196) ||
       !ownedBy(unit,p,playerID(p))||otherKiller(unit,p))return;
    if(action(p,id,"status")==2)return;
    int result=action(p,id,"win");
    if(result!=2){
        if(result<0)chat(p,"The arena could not record the result. Please contact a GM.");
        return;
    }
    showDialog(questService(),p,id,3);
}
bool surrender(Player* p,const unsigned* command){
    // Outgoing host command only. The object serial identifies this exact spawn.
    if(!command||command[1]!=0x50320d00||command[0]!=24||command[3]!=0x10)return false;
    if(!validPlayer(p))return false;
    int id=quest(p);
    if(!id||!active(p,id))return false;
    concede(p,findMonster(command[2]));
    return true; // never let the old promotion bypass the login quest handler
}
void killed(Player* p,Monster* unit,int killer){
    if(!validPlayer(p)||!unit||killer!=playerID(p))return;
    int id=quest(p);
    if(!id)return;
    int monster=monsterID(unit);
    if(auto amulet=active(p,id+3)){
        if(monster==assigned(p).monster&&!collected(amulet)&&std::rand()%10==0)giveAmulet(p,royalAmulet);
    }
    if(mapID(p)==arena)concede(p,unit);
}
