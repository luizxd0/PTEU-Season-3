#pragma once
#include <windows.h>
#include <cstdio>
#include <cstring>
using B = unsigned char;
using U = unsigned;
template<typename T> inline T& at(void* p, int offset) { return *reinterpret_cast<T*>((B*)p+offset); }
constexpr U fiveDays=432000;
struct Status {
    U size=sizeof(Status), header=0x6a6a002d, count=0, marker=0x3354504c;
    U until=0, claimed=0;
    char name[32]{};
};
inline bool isRing(U id){return id==0x03050200||id==0x03050300||id==0x03050400;}
inline U ringID(int job){
    if(job==7||job==8||job==10)return 0x03050200;
    if(job==3||job==5)return 0x03050400;
    return 0x03050300;
}
inline bool valid(const char* name){return name && *name && memchr(name,0,32);}

