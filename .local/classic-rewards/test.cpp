#include <cassert>
#include "server.cpp"
#define base clientBase
#include "client.cpp"
#undef base
struct FakeDb {
    bool commit,ok;
    bool open(){return true;}
    bool begin(){return true;}
    bool run(const char*,const char*,const char*){return ok;}
    bool row(){return true;}
    int number(int){return 712;}
    bool finish(bool){return commit;}
};
static B data[0x7000],item[0x314],quest[0x500],timer[81*0x210];
int main(){
    for(int job=1;job<=10;job++){
        U id=ringID(job);
        assert(isRing(id));setStats(item,id);
        assert(at<int>(item,0xf0) && at<int>(item,0xa8)==40 && at<float>(item,0x9c)+at<float>(item,0xa0)==20);
        Status s{};s.until=1000000+432000;strcpy_s(s.name,"Test");TrialStatus(&s);
        at<U>(item,24)=id;at<U>(item,0x1ec)=1000000;
        assert(trialItem(item) && duration(item,"Test")==432000 && !duration(item,"Other"));
        at<U>(item,24)=0x03050500;assert(!trialItem(item));
        at<int>(item,0x1d4)=7;at<int>(item,0xe0)=2;at<int>(item,0x1dc)=3;
        at<U>(item,0x1ec)=999950;
        assert(trialItem(item) && duration(item,"Test")==432050);
        at<int>(item,0x1dc)=2;assert(!trialItem(item));
        at<U>(data,0x174)=2;at<U>(data,0xb8)=41;
        strcpy_s((char*)data,32,"Test");at<short>(data,0x126)=200;
        Health(data);assert(at<short>(data,0x126)==200);
        s.claimed=1;TrialStatus(&s);Health(data);assert(at<short>(data,0x126)==215);
        strcpy_s((char*)data,32,"Other");Health(data);assert(at<short>(data,0x126)==215);
        memset(timer,0,sizeof timer);memset(item,0,sizeof item);
        int q=job<=4||job==9?5041:5051;
        at<int>(quest,4)=at<int>(timer,0xb4)=q;at<int>(timer,0x20)=0x096a0003;at<int>(timer,0x64)=1;
        for(int a=0;a<=3;a++){
            at<WORD>(item,0x2dc)=a;
            at<WORD>(item,0x2de)=id==0x03050200?9999:id==0x03050400?a+4:a+1;
            at<WORD>(item,0x2e0)=12;at<WORD>(item,0x2e2)=30;
            assert(update(quest,item,timer));assert(!update(quest,item,timer));
            auto desc=(char*)timer+0x124;
            if(a<3){assert(strstr(desc,"18/30 defeated, 12 left"));at<WORD>(item,0x2e0)=11;assert(!update(quest,item,timer));assert(strstr(desc,"19/30 defeated, 11 left"));}
            else assert(strstr(desc,"Return"));
        }
    }
    puts("All class profiles, Q stage refresh, live counters, shared expiration, max HP and character isolation passed.");
    assert(!safeName("../test") && !safeName("test:other") && !safeName("") && safeName("Test"));
    RemovePacket p{84,0x48470087};strcpy_s(p.name,"Test");strcpy_s(p.account,"account");
    strcpy_s((char*)data+32,32,"other");assert(!accepted(data,&p));
    strcpy_s((char*)data+32,32,"Account");assert(accepted(data,&p));p.size=80;assert(!accepted(data,&p));
    char temp[64];sprintf_s(temp,"fixture-%lu-%llu",GetCurrentProcessId(),GetTickCount64());
    assert(CreateDirectoryA(temp,nullptr)&&SetCurrentDirectoryA(temp));
    assert(CreateDirectoryA("Data",nullptr) && CreateDirectoryA("Data\\Character",nullptr));
    const char* source="Data\\Character\\Test.chr";
    HANDLE h=CreateFileA(source,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    assert(h!=INVALID_HANDLE_VALUE);CloseHandle(h);
    FakeDb db{false,false};
    assert(!archive(db,"account","Test"));
    db.ok=true;assert(!archive(db,"account","Test"));assert(GetFileAttributesA(source)!=INVALID_FILE_ATTRIBUTES);
    db.commit=true;assert(archive(db,"account","Test"));assert(GetFileAttributesA("Data\\CharacterDelete\\Test.712.chr")!=INVALID_FILE_ATTRIBUTES);
    assert(GetFileAttributesA(source)==INVALID_FILE_ATTRIBUTES);
    puts("Character selection, file backup and rollback tests passed.");
}
