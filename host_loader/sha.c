#include "sha.h"

/* SHA-256 over bytes, including an unaligned final sector. FAT sizes are
   32-bit, so the bit length fits two words without 64-bit target arithmetic. */
static uint32_t rotate(uint32_t x,unsigned n) {return (x>>n)|(x<<(32-n));}
static uint32_t be32(const uint8_t *b) {
    return (uint32_t)b[0]<<24|(uint32_t)b[1]<<16|(uint32_t)b[2]<<8|b[3];
}
static void put_be(uint8_t *b,uint32_t x) {
    for(unsigned i=4;i;) {b[--i]=(uint8_t)x; x>>=8;}
}
static void block(uint32_t h[8],const uint8_t *data) {
    static const uint32_t k[64]={
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
        0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
        0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
        0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    uint32_t w[16],a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],z=h[7];
    for(unsigned i=0;i<64;i++) {
        unsigned j=i&15;
        if(i<16) w[j]=be32(data+4*i);
        else {
            uint32_t x=w[(i+1)&15],y=w[(i+14)&15];
            w[j]+=(rotate(x,7)^rotate(x,18)^(x>>3))+w[(i+9)&15]+(rotate(y,17)^rotate(y,19)^(y>>10));
        }
        uint32_t t=z+(rotate(e,6)^rotate(e,11)^rotate(e,25))+((e&f)^(~e&g))+k[i]+w[j];
        z=g; g=f; f=e; e=d+t; d=c; c=b; b=a;
        a=t+(rotate(b,2)^rotate(b,13)^rotate(b,22))+((b&c)^(b&d)^(c&d));
    }
    h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;h[5]+=f;h[6]+=g;h[7]+=z;
}
void orf_sha_begin(struct orf_sha *s) {
    static const uint32_t iv[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
                                 0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    for(unsigned i=0;i<8;i++) s->words[i]=iv[i];
    s->bytes=0;
}
int orf_sha_append(struct orf_sha *s,const uint8_t *data,uint32_t n) {
    if(!data || !n || n>UINT32_MAX-s->bytes) return 1;
    unsigned used=s->bytes%64;
    s->bytes+=n;
    if(used) {
        while(used<64 && n) {s->tail[used++]=*data++; n--;}
        if(used<64) return 0;
        block(s->words,s->tail);
    }
    while(n>=64) {block(s->words,data); data+=64; n-=64;}
    for(unsigned i=0;i<n;i++) s->tail[i]=data[i];
    return 0;
}
void orf_sha_end(struct orf_sha *s,uint8_t digest[32]) {
    unsigned used=s->bytes%64;
    s->tail[used++]=0x80;
    if(used>56) {
        while(used<64) s->tail[used++]=0;
        block(s->words,s->tail);
        used=0;
    }
    while(used<56) s->tail[used++]=0;
    put_be(s->tail+56,s->bytes>>29);
    put_be(s->tail+60,s->bytes<<3);
    block(s->words,s->tail);
    for(unsigned i=0;i<8;i++) put_be(digest+4*i,s->words[i]);
}

