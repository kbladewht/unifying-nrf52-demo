#pragma once
#include <stdint.h>
#include <string.h>

namespace pairing {
struct Record {
    uint32_t generation, next;
    uint8_t address[5], key[16], reserved[3];
    uint32_t crc, commit;
};
static_assert(sizeof(Record)==40, "record layout");
constexpr unsigned slots = 4096 / sizeof(Record);
constexpr uint32_t magic = 0x34424955;
constexpr uint32_t block = 4096;
inline uint32_t checksum(const Record& r) {
    uint32_t c = ~0u;
    const auto bytes = reinterpret_cast<const uint8_t*>(&r);
    for (unsigned i=0; i<32; ++i) {
        c ^= bytes[i];
        for (int b=0; b<8; ++b) c=(c>>1) ^ ((c&1)?0xedb88320u:0u);
    }
    return ~c;
}
// Append records, switching pages only when full. Program commit last.
// Ignore incomplete writes, but fail closed on a damaged committed record.
template<class Flash> struct Journal {
    Flash flash;
    Record current{};
    int latest = -1;
    bool scan() {
        latest=-1;
        current=Record{};
        for(unsigned i=0; i<2*slots; ++i) {
            Record r=flash.read(i);
            if(r.commit!=magic) continue;
            if(r.crc!=checksum(r)) return false;
            if(r.generation>current.generation) { current=r; latest=i; }
        }
        return true;
    }
    bool reserve(const uint8_t *addr,const uint8_t *key,uint32_t start) {
        if(start>UINT32_MAX-block || current.generation==UINT32_MAX) return false;
        Record r{};
        r.generation=current.generation+1;
        r.next=start+block;
        memcpy(r.address,addr,5);
        memcpy(r.key,key,16);
        r.crc=checksum(r);
        r.commit=magic;
        unsigned page=latest<0?0:unsigned(latest)/slots;
        unsigned pos=latest+1;
        Record blank;
        memset(&blank,0xff,sizeof blank);
        while(pos<(page+1)*slots) {
            Record old=flash.read(pos);
            if(!memcmp(&old,&blank,sizeof old)) break;
            ++pos;
        }
        if(pos==(page+1)*slots) {
            page ^= 1;
            if(!flash.erase(page)) return false;
            pos=page*slots;
        }
        flash.write(pos,r);
        Record saved=flash.read(pos);
        if(memcmp(&saved,&r,sizeof r)) return false;
        latest=pos;
        current=r;
        return true;
    }
};
}
