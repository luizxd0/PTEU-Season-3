#include "TrialServer.h"
#include "RaymonArena.h"
#include "../../../shared/RoyalAmulet.h"
namespace Tier4Trial {
using Player = User;
using Monster = UnitData;
using QuestService = QuestServer;
static bool validPlayer(Player* p){return p && p->pcUserData;}
static int playerClass(Player* p){return p->pcUserData->sCharacterData.iClass;}
static int level(Player* p){return p->GetCharacterLevel();}
static int rank(Player* p){return p->pcUserData->sCharacterData.iRank;}
static unsigned characterID(Player* p){return p->iCharacterID;}
static int mapID(Player* p){return p->pcUserData->iMapID;}
static int playerID(Player* p){return p->pcUserData->iID;}
static int monsterID(Monster* m){return m->sCharacterData.iUniqueMonsterID;}
static bool ownedBy(Monster* m,Player* p,int id){return m->pcExclusiveTarget==p->pcUserData && m->lExclusiveTargetID==id;}
static PacketQuestUpdateData* active(Player* p,int id){return QUESTSERVER->GetActiveQuestData(p,id);}
static int collected(PacketQuestUpdateData* q){return q->saItemsCollected[0];}
static int questStatus(Player* p,int id){return (int)p->GetQuestStatus(id);}
static bool learnedSkills(Player* p){
    auto record=reinterpret_cast<PacketCharacterRecordData*>(p->pcUserData->psCharacterFile);
    if(record && record->iLength>=offsetof(PacketCharacterRecordData,baData)){
        auto& points=record->sCharacterSaveData.sSkillInfo.baSkillPoints;
        for(int i=0;i<12;i++)if(!points[i])return false;
    }
    return true;
}
static void chat(Player* p,const char* text){CHATSERVER->SendChat(p,CHATCOLOR_White,text);}
static QuestService* questService(){return QUESTSERVER;}
static void showDialog(QuestService* service,Player* p,int id,int type){service->SendNpcQuestMessage(p,id,type);}
static bool prepareRaymon(){return RaymonArena::Prepare();}
static bool spawnMaster(Player* p){return QUESTSERVER->OpenMonsterQuestArea(p,SIN_QUEST_CODE_CHANGEJOB4)!=FALSE;}
static void warp(Player* p,int x,int z,int map){CHARACTERSERVER->SetPositionWarp(p->pcUserData,x*256,z*256,map);}
static void giveAmulet(Player* p,unsigned id){
    auto definition=ITEMSERVER->FindItemDefByCode(id);
    if(!definition)return;
    Item item{};
    ITEMSERVER->CreateItem(&item,definition,EItemSource::QuestReward);
    if(item.sItemID.ToInt()!=id)return;
    item.eCraftType=ITEMCRAFTTYPE_Quest;
    ITEMSERVER->ReformItem(&item);
    if(ITEMSERVER->AddItemInventory(p->pcUserData,&item))
        ITEMSERVER->SendItemData(p->pcUserData,&item,TRUE);
}
static int action(Player* p,int id,const char* operation){
    int result=-1;
    auto db=SQLCONNECTION(DATABASEID_UserDB_LocalServer_Quest_Sub,3);
    if(db->Open()){
        if(db->Prepare("EXEC dbo.Tier4TrialAction ?,?,?")){
            db->BindParameterInput(1,PARAMTYPE_Integer,&p->iCharacterID);
            db->BindParameterInput(2,PARAMTYPE_Integer,&id);
            db->BindParameterInput(3,PARAMTYPE_String,(void*)operation,12);
            if(db->Execute() && db->Fetch())db->GetData(1,PARAMTYPE_Integer,&result);
        }
        db->Close();
    }
    return result;
}
static Monster* findMonster(unsigned serial){return UNITSERVER->GetUnit(serial);}
static bool otherKiller(Monster* m,Player* p){return m->pcKillerData && m->pcKillerData!=p->pcUserData;}
#include "TrialFlow.inl"
}
