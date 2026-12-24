typedef unsigned char uint8_t;
typedef unsigned int uint32_t;
typedef unsigned int uintptr_t;
#define UINT32_MAX 0xffffffffu
struct orf_sha { uint32_t words[8], bytes; uint8_t tail[64]; };
void orf_sha_begin(struct orf_sha *);
int orf_sha_append(struct orf_sha *,const uint8_t *,uint32_t);
void orf_sha_end(struct orf_sha *,uint8_t digest[32]);

