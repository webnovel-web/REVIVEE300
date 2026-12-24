#pragma once
typedef unsigned Word;
typedef struct {
 Word (*fetch)(const char*,Word);
 Word (*alloc)(Word);
 void (*release)(Word);
 Word (*hash)(Word,Word,const unsigned char*);
 Word (*read)(Word*);
} BootOps;
typedef struct {
 Word rt,dv;
 void (*ticket)(Word,Word);
 void (*stored)(Word,Word);
 void (*reset)(void);
 Word (*bind)(Word);
 Word (*claim)(Word);
 void (*end)(Word);
 Word (*capture)(Word,Word,const unsigned char*,short*,unsigned char*);
 Word (*prepare)(Word,void*,const unsigned char*,Word,Word,Word,Word);
 Word (*row)(Word*); Word overclock;

} Bridge;
#define S59 ((volatile unsigned*)0xb00f6d20u)
#define ALIGN59(x) ((((x)&0xfffffff)|0xb0000000u)+511u & ~511u)
#define BR ((Bridge*)(((((S59[19]&0xfffffff)|0xb0000000u)+511u)&~511u)+8192u))
