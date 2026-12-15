#include "../src/pair/pair_store.h"
#include <assert.h>
#include <stdio.h>
using namespace pairing;
struct Mock {
    Record records[2*slots];
    size_t bytes=sizeof(Record);
    Mock(){ memset(records,0xff,sizeof records); }
    Record read(unsigned i){assert(i<2*slots); return records[i];}
    bool erase(unsigned page){assert(page<2);memset(records+page*slots,0xff,slots*sizeof(Record));return true;}
    void write(unsigned i,const Record& r){assert(i<2*slots);memcpy(records+i,&r,bytes);}
};
int main(){
    Journal<Mock> j;
    uint8_t a[5]={1,2,3,4,5}, k[16]={42};
    assert(j.scan() && j.latest==-1);
    uint32_t next=100;
    for(unsigned i=0;i<500;++i){
        if(i==slots || i==3){
            for(unsigned n=0;n<sizeof(Record);++n){
                auto copy=j;
                copy.flash.bytes=n;
                assert(!copy.reserve(a,k,next));
                assert(copy.scan() && copy.current.next==next);
                copy.flash.bytes=sizeof(Record);
                assert(copy.reserve(a,k,next) && copy.scan() && copy.current.next==next+block);
            }
        }
        assert(j.reserve(a,k,next));
        next+=block;
        assert(j.scan() && j.current.next==next && j.current.generation==i+1);
        assert(!memcmp(a,j.current.address,5) && !memcmp(k,j.current.key,16));
    }
    assert(!j.reserve(a,k,UINT32_MAX));
    j.flash.records[j.latest].key[1]^=1;
    assert(!j.scan());
    puts("PASS 500 boots, 80 interrupted writes, counter overflow and CRC");
}
