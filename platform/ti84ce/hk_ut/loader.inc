#include <fileioc.h>
#include <stdint.h>
#include <string.h>
#define PIN __attribute__((used,noinline,section(".text.utpin")))
/* The packer replaces this marker with the fixed window, active image
   length, archive counts and byte lengths. */
volatile uint8_t utmeta[100] __attribute__((used))="UTbank:manifest:v1";
static uint8_t *utvars[36];
static uint8_t *utwindow;
static uint8_t utactive,utdepth;
static uint8_t utprev[128];
static uint8_t *utback[128];
static PIN void patch_page(uint8_t *dst,const uint8_t *p) {
    unsigned n=p[0]+256u*p[1];
    p+=2;
    while(n--) {
        unsigned at;
        memcpy(&at,p,3);
        p+=3;
        uint8_t *addr=dst+at;
        uint8_t *target=utvars[addr[2]]+(addr[0]+256u*addr[1]);
        memcpy(addr,&target,3);
    }
}
static PIN void change_page(unsigned page) {
    if(page==utactive || page==0) return;
    const uint8_t *source=utvars[page];
    unsigned len=source[0]+256u*source[1];
    memcpy(utwindow,source+2,len);
    patch_page(utwindow,source+2+len);
    utactive=page;
}
PIN int utboot(void) {
    char name[8]={'U','T','B','N','K','0','0',0};
    if(utmeta[3]>36 || !utmeta[3]) return 0;
    memcpy(&utwindow,(const void*)utmeta,3);
    for(unsigned i=0;i<utmeta[3];++i){
        name[5]='0'+i/10; name[6]='0'+i%10;
        uint8_t h=ti_Open(name,"r");
        if(!h) return 0;
        unsigned size=utmeta[4+2*i]+256u*utmeta[5+2*i];
        utvars[i]=(ti_IsArchived(h)&&ti_GetSize(h)==size+8)?ti_GetDataPtr(h):0;
        ti_Close(h);
        if(!utvars[i] || memcmp(utvars[i],"UTCE",4) || utvars[i][4]!=i) return 0;
        utvars[i]+=8;
    }
    patch_page((uint8_t*)0xd1a87f,utvars[0]);
    return 1;
}
extern void utleave(void);
PIN void utenter_c(uint8_t **frame) {
    const uint8_t *desc=frame[0];
    utprev[utdepth]=utactive;
    utback[utdepth++]=frame[1];
    frame[1]=(uint8_t*)utleave;
    frame[0]=utwindow+(desc[1]+256u*desc[2]);
    change_page(*desc);
}
PIN void utleave_c(uint8_t **frame) {
    --utdepth;
    /* No banked caller can be live outside the outermost gate. */
    if(utdepth) change_page(utprev[utdepth]);
    frame[0]=utback[utdepth];
}
