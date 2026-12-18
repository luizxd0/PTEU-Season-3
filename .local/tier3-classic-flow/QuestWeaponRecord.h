#pragma once
// The normal and quest versions share their base item ID. Ignore an inventory
// match only if its exact ID and both checksums identify a saved normal item.
// The Win32 record is zero-run encoded. Reject unknown or incomplete records.
static __forceinline bool IsSavedNormalWeapon(const unsigned char* file,
    unsigned id, unsigned first, unsigned second)
{
    if (!file || !first || !second) return false;
    const unsigned length = *reinterpret_cast<const unsigned*>(file);
    if (length < 0x6f0 || length > 0x1b310) return false;
    const unsigned count = *reinterpret_cast<const unsigned*>(file+0x6e4);
    if (count > 200 || *reinterpret_cast<const unsigned*>(file+0x6ec) != length-0x6f0)
        return false;
    unsigned pos=0x6f0;
    for (unsigned i=0; i<count; i++) {
        if (length-pos<4) return false;
        const unsigned size=*reinterpret_cast<const unsigned*>(file+pos);
        if (size<5 || size>length-pos) return false;
        unsigned end=pos+size, written=0;
        pos+=4;
        unsigned char record[0x224];
        while (pos<end) {
            unsigned ctrl=file[pos++], n=ctrl&127;
            if (!n || n>sizeof(record)-written || (!(ctrl&128) && n>end-pos)) return false;
            for (unsigned j=0; j<n; j++)
                record[written++]=(ctrl&128) ? 0 : file[pos++];
        }
        if (written!=sizeof(record)) return false;
        if (*reinterpret_cast<unsigned*>(record+0x28)==id &&
            *reinterpret_cast<unsigned*>(record+0x14)==first &&
            *reinterpret_cast<unsigned*>(record+0x20)==second)
            return *reinterpret_cast<unsigned*>(record+0x1e4)!=7;
    }
    return false;
}
