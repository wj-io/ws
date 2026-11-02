/* Internal shared content digest. Include after the standard integer/string headers. */
/* SHA-256 is used for content identity, never Lua object identity. */
typedef struct Digest { uint32_t h[8]; uint64_t count; unsigned char block[64]; size_t used; } Digest;
static uint32_t rotate(uint32_t n,unsigned b) { return (n>>b)|(n<<(32-b)); }
static void digest_block(Digest *d,const unsigned char *p) {
    static const uint32_t k[64]={
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
        0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
        0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
        0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    uint32_t w[64];
    for(unsigned i=0;i<16;i++) w[i]=(uint32_t)p[4*i]<<24|(uint32_t)p[4*i+1]<<16|(uint32_t)p[4*i+2]<<8|p[4*i+3];
    for(unsigned i=16;i<64;i++) {
        uint32_t a=rotate(w[i-15],7)^rotate(w[i-15],18)^(w[i-15]>>3);
        uint32_t b=rotate(w[i-2],17)^rotate(w[i-2],19)^(w[i-2]>>10);
        w[i]=w[i-16]+a+w[i-7]+b;
    }
    uint32_t a=d->h[0],b=d->h[1],c=d->h[2],e=d->h[4],f=d->h[5],g=d->h[6],h=d->h[7],x=d->h[3];
    for(unsigned i=0;i<64;i++) {
        uint32_t t=h+(rotate(e,6)^rotate(e,11)^rotate(e,25))+((e&f)^(~e&g))+k[i]+w[i];
        uint32_t u=(rotate(a,2)^rotate(a,13)^rotate(a,22))+((a&b)^(a&c)^(b&c));
        h=g;g=f;f=e;e=x+t;x=c;c=b;b=a;a=t+u;
    }
    d->h[0]+=a;d->h[1]+=b;d->h[2]+=c;d->h[3]+=x;d->h[4]+=e;d->h[5]+=f;d->h[6]+=g;d->h[7]+=h;
}
static void digest_update(Digest *d,const unsigned char *p,size_t n) {
    d->count+=n;
    while(n) { size_t take=64-d->used;if(take>n) take=n;memcpy(d->block+d->used,p,take);d->used+=take;p+=take;n-=take;
        if(d->used==64) {digest_block(d,d->block);d->used=0;} }
}
static void sha256(const unsigned char *p,size_t n,char out[65]) {
    Digest d={.h={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19}};
    digest_update(&d,p,n);uint64_t bits=d.count*8;unsigned char one=0x80,zero=0;
    digest_update(&d,&one,1);while(d.used!=56) digest_update(&d,&zero,1);
    unsigned char tail[8];for(unsigned i=0;i<8;i++) tail[7-i]=(unsigned char)(bits>>(8*i));digest_update(&d,tail,8);
    for(unsigned i=0;i<8;i++) snprintf(out+8*i,9,"%08" PRIx32,d.h[i]);out[64]=0;
}
