/* Native menu preview, NOT the lifted game. Retail art remains user supplied. */
#include <psp2/display.h>
#include <psp2/ctrl.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define W 960
#define H 544
#define BLOCK 0x200000
#define ROOT "ux0:data/trespasser-vita"
static uint32_t *bg, *fb;
static unsigned aw,ah;
static int loaded,selected,page;
static const char *items[]={"NEW GAME","LOAD GAME","OPTIONS","CREDITS","EXIT"};
static const unsigned char glyphs[36][7]={
{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
{7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
{17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
{14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
{14,17,17,15,1,1,14}};
static void rect(int x,int y,int w,int h,uint32_t col) {
 for(int j=0;j<h;j++) for(int i=0;i<w;i++) if((unsigned)(x+i)<W&&(unsigned)(y+j)<H)fb[(y+j)*W+x+i]=col;
}
static void label(int x,int y,const char *s,int k,uint32_t color) {
 for(;*s;s++,x+=6*k){int n=*s>='A'&&*s<='Z'?*s-'A':*s>='0'&&*s<='9'?*s-'0'+26:-1;
 if(n>=0){for(int j=0;j<7;j++)for(int i=0;i<5;i++)if(glyphs[n][j]&(16>>i))rect(x+i*k,y+j*k,k,k,color);}
 else if(*s=='-')rect(x,y+3*k,4*k,k,color);
 }
}
static void logline(const char *msg,int trunc){
 int fd=sceIoOpen(ROOT "/boot.log",SCE_O_WRONLY|SCE_O_CREAT|(trunc?SCE_O_TRUNC:SCE_O_APPEND),0666);
 if(fd>=0){sceIoWrite(fd,msg,strlen(msg));sceIoClose(fd);}
}
/* TGA truecolor type 2/10; 24/32-bit, either origin, bounded to 2048. */
static int tga(const char *name){
 FILE *f=fopen(name,"rb"); unsigned char h[18],p[4]; unsigned x,y,i=0,n;
 if(!f)return 0;
 if(fread(h,1,18,f)!=18 || h[1] || (h[2]!=2&&h[2]!=10)||(h[16]!=24&&h[16]!=32)||(h[17]&0xc0))goto fail;
 aw=h[12]|h[13]<<8; ah=h[14]|h[15]<<8;
 if(!aw||!ah||aw>2048||ah>2048||fseek(f,h[0],SEEK_CUR))goto fail;
 n=aw*ah; bg=malloc(n*4u); if(!bg)goto fail;
 while(i<n){unsigned count=1,repeat=0;
 if(h[2]==10){int b=fgetc(f);if(b<0)goto fail;count=(b&127)+1;repeat=b&128;}
 if(count>n-i)goto fail;
 for(unsigned j=0;j<count;j++,i++){
 if(!repeat||!j)if(fread(p,1,h[16]/8,f)!=h[16]/8)goto fail;
 x=i%aw;y=i/aw;if(!(h[17]&32))y=ah-1-y;if(h[17]&16)x=aw-1-x;
 bg[y*aw+x]=0xff000000u|((uint32_t)p[0]<<16)|((uint32_t)p[1]<<8)|p[2];
 }}
 fclose(f);return 1;
 fail:free(bg);bg=NULL;fclose(f);return 0;
}
static void render(void){
 for(unsigned y=0;y<H;y++)for(unsigned x=0;x<W;x++)
 fb[y*W+x]=loaded?bg[(y*ah/H)*aw+x*aw/W]:0xff151e19u;
 rect(26,23,908,52,0xff17201bu);
 label(42,37,"JURASSIC PARK - TRESPASSER",3,0xffd8e7d8u);
 rect(26,88,390,412,0xff171e19u);
 label(45,104,"VITA MENU PREVIEW",2,0xff50cbeeu);
 if(!page){
 for(int i=0;i<5;i++){
 int y=144+i*52;rect(44,y,353,42,i==selected?0xff396a85u:0xff2b3730u);
 label(58,y+10,items[i],3,0xffe9eee9u);
 }
 }else{
 label(45,151,items[selected],3,0xffe9eee9u);
 if(selected==0||selected==1){label(45,206,"ENGINE NOT CONNECTED",2,0xff50cbeeu);label(45,240,"GAMEPLAY UNAVAILABLE",2,0xffe9eee9u);}
 else if(selected==2){label(45,206,"DISPLAY 960 X 544",2,0xffe9eee9u);label(45,240,loaded?"RETAIL ART FOUND":"RETAIL ART MISSING",2,0xffe9eee9u);}
 else {label(45,206,"TRESPASSER RECOMPILED",2,0xffe9eee9u);label(45,240,"SAULOB AND CONTRIBUTORS",2,0xffe9eee9u);}
 label(45,350,"CIRCLE - BACK",2,0xffe9eee9u);
 }
 label(45,428,loaded?"RETAIL BACKGROUND LOADED":"COPY ORIGINAL MENU FILE",2,0xffe9eee9u);
 label(45,463,"D PAD - X - CIRCLE",2,0xffe9eee9u);
 rect(26,509,908,24,0xff17201bu);
 label(42,514,"EXPERIMENTAL - NO GAMEPLAY",2,0xff50cbeeu);
}
int main(void){
 sceIoMkdir("ux0:data",0777);sceIoMkdir(ROOT,0777);logline("MENU_PREVIEW_START\n",1);
 loaded=tga(ROOT "/data/menu/ms_bkgnd.tga")||tga(ROOT "/menu/ms_bkgnd.tga")||tga(ROOT "/data/menu/MS_BKGND.TGA");
 logline(loaded?"RETAIL_BACKGROUND_LOADED\n":"RETAIL_BACKGROUND_MISSING\n",0);
 SceUID mem=sceKernelAllocMemBlock("menu_fb",SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,2*BLOCK,NULL);
 void *base=NULL;if(mem<0||sceKernelGetMemBlockBase(mem,&base)<0||!base){logline("FRAMEBUFFER_FAILED\n",0);return 1;}
 SceDisplayFrameBuf d;memset(&d,0,sizeof d);d.size=sizeof d;d.pitch=W;d.pixelformat=SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;d.width=W;d.height=H;
 sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
 unsigned frame=0,prev=0,slot=0;int dirty=1;
 while(1){
 SceCtrlData pad;memset(&pad,0,sizeof pad);sceCtrlPeekBufferPositive(0,&pad,1);
 unsigned pressed=pad.buttons&~prev;prev=pad.buttons;
 if(pressed&SCE_CTRL_CIRCLE){page=0;dirty=1;}
 if(!page){
 if(pressed&SCE_CTRL_UP){selected=(selected+4)%5;dirty=1;}
 if(pressed&SCE_CTRL_DOWN){selected=(selected+1)%5;dirty=1;}
 if(pressed&SCE_CTRL_CROSS){if(selected==4)break;page=1;dirty=1;}
 }
 if(dirty){fb=(uint32_t*)((unsigned char*)base+slot*BLOCK);render();d.base=fb;
 if(sceDisplaySetFrameBuf(&d,SCE_DISPLAY_SETBUF_NEXTFRAME)<0){logline("PRESENT_FAILED\n",0);break;}
 slot^=1;dirty=0;
 }
 if(sceDisplayWaitVblankStart()<0){logline("VBLANK_FAILED\n",0);break;}
 if(++frame==120)logline("MENU_PREVIEW_120_VBLANKS\n",0);
 }
 logline("MENU_PREVIEW_EXIT\n",0);sceDisplaySetFrameBuf(NULL,SCE_DISPLAY_SETBUF_NEXTFRAME);sceDisplayWaitVblankStart();sceKernelFreeMemBlock(mem);free(bg);sceKernelExitProcess(0);return 0;
}
