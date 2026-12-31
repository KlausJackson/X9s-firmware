/* runs an X9s .app (MIPS32r2 LE, delay slots, stub calls faked by address). emu APP NM CARD OUT MODE(fix|short) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <io.h>
typedef unsigned u32; typedef int s32;
static unsigned char *M; /* 0x67000000..0x69000000 */
#define BASE 0x67000000u
#define SIZE 0x2000000u
static u32 r[32],hi,lo,pc; static unsigned long long ic;
static void die(const char*m,u32 v){printf("CRASH %s %08x pc %08x ra %08x after %llu\n",m,v,pc,r[31],ic);exit(3);}
static unsigned char*P(u32 a,int n){if(a<BASE||a+n>BASE+SIZE)die("bad address",a);if(a&(n-1))die("unaligned",a);return M+(a-BASE);}
static char*S(u32 a){return(char*)P(a,1);}
static struct{u32 a;char n[48];}sym[4000];static int ns;
static const char*name(u32 a){int i;for(i=0;i<ns;i++)if(sym[i].a==a)return sym[i].n;return 0;}
static u32 addr(const char*n){int i;for(i=0;i<ns;i++)if(!strcmp(sym[i].n,n))return sym[i].a;return 0;}
static const char*card,*out;static int shorty,step_no,bad;
static void host(char*d,const char*p){if(strncmp(p,"/mnt/card",9))sprintf(d,"%s/none%s",out,p);else if(strstr(p,"x9s-backup/"))sprintf(d,"%s/bk/%s",out,strrchr(p,'/')+1);else if(strstr(p,"menu_"))sprintf(d,"%s/%s",out,strrchr(p,'/')+1);else sprintf(d,"%s%s",card,p+9);}
static DIR*dirs[4];static char dpath[4][1024];static int nmsg,drawn;static u32 cb_gui,cb_sys;
#define HEAP 0x68F00000u
static u32 mark=0x68E00000u;
static int quiet;
static void shot(u32 b){if(quiet&&drawn>12){drawn++;return;}char p[600];FILE*f;int i;sprintf(p,"%s/emu%d.ppm",out,drawn++);f=fopen(p,"wb");fprintf(f,"P6 480 272 255\n");for(i=0;i<480*272;i++){int c=*(unsigned short*)P(b+2*i,2);fputc(c>>11<<3,f);fputc((c>>5&63)<<2,f);fputc((c&31)<<3,f);}fclose(f);}
/* script: buttons then messages; type 0x20000000 down, 0x04000000 short up */
static int script[70000]={0x100,0x200,0x10,0x20,0x40,0x80, 0x40,0x200,0x40, -2013,0x80,0x80,0x20,0x40,-2013,-2011,-9999,0x80,0};
static char hang[300];static int quiet;static u32 tcb,tp;static int si;static int pend;static int focus,lost; /* like the device: a background app loses its buttons until it asks for focus again */
static int hook(const char*n){
  u32 a=r[4],b=r[5],c=r[6];u32 v=0;char h[2048];
  #define IS(x) !strcmp(n,x)
  if((IS("open")||IS("opendir"))&&hang[0]&&!strcmp(S(a),hang)){printf("HANG at %s -> device restarts\n",hang);exit(7);}
  if(IS("sys_fsync")){r[2]=0;return 1;}
  if(IS("dlopen")){const char*s=S(a);int ok=strcmp(s,"/mnt/diska/lib/applib.so")==0||!strcmp(s,"/mnt/diska/lib/commonui/commonui.so")||!strcmp(s,"/mnt/diska/lib/fusion.so")||!strcmp(s,"/mnt/diska/lib/style.so")||!strcmp(s,"gui.so")||!strcmp(s,"apconfig.so")||!strcmp(s,"libc_fs.so");printf("dlopen %s -> %s\n",s,ok?"ok":"FAIL");v=ok;}
  else if(IS("open")){int f=b&3;if(b&0x200)f|=O_CREAT;if(b&0x400)f|=O_TRUNC;if(b&8)f|=O_APPEND;host(h,S(a));v=open(h,f|O_BINARY,0666);}
  else if(IS("read"))v=read(a,P(b,1),c);else if(IS("write"))v=write(a,P(b,1),c);else if(IS("close"))v=close(a);
  else if(IS("opendir")){host(dpath[1],S(a));dirs[1]=opendir(dpath[1]);v=dirs[1]?1:0;}
  else if(IS("readdir")){struct dirent*e=readdir(dirs[a]);if(e){struct stat st;sprintf(h,"%s/%s",dpath[a],e->d_name);stat(h,&st);memset(P(HEAP,4),0,1016);*P(HEAP+14,1)=S_ISDIR(st.st_mode)?16:32;strcpy(S(HEAP+16),e->d_name);v=HEAP;}}
  else if(IS("closedir"))closedir(dirs[a]);
  else if(IS("gui_wm_create_window")){printf("window %d,%d %dx%d\n",a,b,c,r[7]);cb_gui=*(u32*)P(r[29]+20,4);v=1;}
  else if(IS("gui_dc_get"))v=77;
  else if(IS("gui_dc_draw_bitmap_ext")){if(a!=77||*(u32*)P(r[29]+16,4)!=480||*(u32*)P(r[29]+20,4)!=272||*(u32*)P(r[29]+24,4)!=2)die("draw args",a);shot(b);}
  else if(IS("register_sys_dispatcher"))cb_sys=a;
  else if(IS("gui_wm_set_focus")){focus=1;printf("focus\n");}
  else if(IS("applib_init")||IS("enter_background_mode")||IS("enter_foreground_mode")){printf("%s\n",n);v=1;if(IS("enter_background_mode"))focus=0;}
  else if(IS("send_async_msg")){printf("message %d to %s: %s\n",*(int*)P(b,4),S(a),S(b+4));v=1;}
  else if(IS("reply_sync_msg"))printf("reply %d\n",*(int*)P(a,4));
  else if(IS("exit_msg_loop")){printf("exit_msg_loop\n");pend=1;}
  else if(IS("set_timer")){tcb=b;tp=c;v=5;printf("timer %d ms\n",a);}
  else if(IS("kill_timer")){tcb=0;v=1;printf("timer stopped\n");}
  else if(IS("lseek"))v=lseek(a,b,c);
  else if(IS("get_msg")){static u32 back;u32 me=addr("get_msg");if(r[31]!=me)back=r[31];
     if(tcb){r[4]=tp;pc=tcb;return 3;}
     r[31]=back;v=!pend&&script[si];}
  else if(IS("dispatch_msg")){int s=script[si++];
     if(s<0){if(s==-9999)s=-4026;*(int*)P(mark,4)=-s;r[4]=mark;pc=cb_sys;return 2;}
     if(!focus){printf("BUTTON %x LOST (no focus)\n",s);lost++;r[2]=1;return 1;}
     *(int*)P(mark+0x800,4)=s;*(int*)P(mark+0x804,4)=(si>1&&script[si]==0&&script[si-1]==0x80)?0x20000000:0x20000000;
     *(int*)P(mark+0x700,4)=13;*(u32*)P(mark+0x708,4)=mark+0x800;r[4]=mark+0x700;pc=cb_gui;return 2;}
  else if(IS("malloc")){}
  else if(IS("exit")){printf("app ended, exit code %d, %llu instructions, %d screens, %d lost buttons\n",a,ic,drawn,lost);exit(lost?4:0);}
  else if(IS("__errno"))v=HEAP+0x1000;
  r[2]=v;return 1;}
static u32 stubs[400];static int nst;
static int isstub(u32 a){int i;for(i=0;i<nst;i++)if(stubs[i]==a)return 1;return 0;}
static void run(void){
  u32 next=pc+4;
  for(;;){ if(ic++>4000000000ull)die("too long",0);
    u32 w=*(u32*)P(pc,4),cur=pc,t=next+4;int op=w>>26,s=w>>21&31,q=w>>16&31,d=w>>11&31,sa=w>>6&31,f=w&63;s32 im=(short)w;u32 ui=w&65535;int skip=0;
    #define BR(c) do{if(c)t=cur+4+(im<<2);}while(0)
    #define BL(c) do{if(c)t=cur+4+(im<<2);else skip=1;}while(0)
    if(w==0x0000000c||f==0x0c&&!op)die("raw syscall reached",w);
    switch(op){
    case 0:switch(f){case 0:r[d]=r[q]<<sa;break;case 2:r[d]=s&1?(r[q]>>sa|(sa?r[q]<<(32-sa):0)):r[q]>>sa;break;case 3:r[d]=(s32)r[q]>>sa;break;case 4:r[d]=r[q]<<(r[s]&31);break;case 6:r[d]=r[q]>>(r[s]&31);break;case 7:r[d]=(s32)r[q]>>(r[s]&31);break;
      case 8:t=r[s];break;case 9:t=r[s];r[d]=cur+8;break;case 10:if(!r[q])r[d]=r[s];break;case 11:if(r[q])r[d]=r[s];break;case 13:die("break",w);
      case 16:r[d]=hi;break;case 17:hi=r[s];break;case 18:r[d]=lo;break;case 19:lo=r[s];break;case 24:{long long m=(long long)(s32)r[s]*(s32)r[q];lo=(u32)m;hi=(u32)(m>>32);break;}case 25:{unsigned long long m=(unsigned long long)r[s]*r[q];lo=(u32)m;hi=(u32)(m>>32);break;}
      case 26:if(r[q]){lo=(s32)r[s]/(s32)r[q];hi=(s32)r[s]%(s32)r[q];}break;case 27:if(r[q]){lo=r[s]/r[q];hi=r[s]%r[q];}break;
      case 32:case 33:r[d]=r[s]+r[q];break;case 34:case 35:r[d]=r[s]-r[q];break;case 36:r[d]=r[s]&r[q];break;case 37:r[d]=r[s]|r[q];break;case 38:r[d]=r[s]^r[q];break;case 39:r[d]=~(r[s]|r[q]);break;case 42:r[d]=(s32)r[s]<(s32)r[q];break;case 43:r[d]=r[s]<r[q];break;case 52:if(r[s]==r[q])die("trap: divide by zero",w);break;
      default:die("special",w);}break;
    case 1:switch(q){case 0:BR((s32)r[s]<0);break;case 1:BR((s32)r[s]>=0);break;case 2:BL((s32)r[s]<0);break;case 3:BL((s32)r[s]>=0);break;case 17:r[31]=cur+8;BR((s32)r[s]>=0);break;default:die("regimm",w);}break;
    case 2:t=(cur&0xF0000000)|(w&0x3FFFFFF)<<2;break;case 3:t=(cur&0xF0000000)|(w&0x3FFFFFF)<<2;r[31]=cur+8;break;
    case 4:BR(r[s]==r[q]);break;case 5:BR(r[s]!=r[q]);break;case 6:BR((s32)r[s]<=0);break;case 7:BR((s32)r[s]>0);break;case 20:BL(r[s]==r[q]);break;case 21:BL(r[s]!=r[q]);break;case 22:BL((s32)r[s]<=0);break;case 23:BL((s32)r[s]>0);break;
    case 8:case 9:r[q]=r[s]+im;break;case 10:r[q]=(s32)r[s]<im;break;case 11:r[q]=r[s]<(u32)im;break;case 12:r[q]=r[s]&ui;break;case 13:r[q]=r[s]|ui;break;case 14:r[q]=r[s]^ui;break;case 15:r[q]=ui<<16;break;
    case 28:if(f==2)r[d]=r[s]*r[q];else die("special2",w);break;
    case 31:if(f==0)r[q]=(r[s]>>sa)&(d==31?~0u:(1u<<(d+1))-1);else if(f==4){u32 m=((d-sa==31)?~0u:(1u<<(d-sa+1))-1)<<sa;r[q]=(r[q]&~m)|(r[s]<<sa&m);}else if(f==32&&sa==16)r[d]=(s32)(signed char)r[q];else if(f==32&&sa==24)r[d]=(s32)(short)r[q];else if(f==32&&sa==2)r[d]=(r[q]>>8&0xff00ff)|(r[q]<<8&0xff00ff00);else die("special3",w);break;
    case 32:r[q]=(signed char)*P(r[s]+im,1);break;case 36:r[q]=*P(r[s]+im,1);break;case 33:r[q]=*(short*)P(r[s]+im,2);break;case 37:r[q]=*(unsigned short*)P(r[s]+im,2);break;case 35:r[q]=*(u32*)P(r[s]+im,4);break;case 40:*P(r[s]+im,1)=r[q];break;case 41:*(unsigned short*)P(r[s]+im,2)=r[q];break;case 43:*(u32*)P(r[s]+im,4)=r[q];break;
    case 34:{u32 a=r[s]+im;int k=a&3;u32 v=*(u32*)P(a&~3,4);r[q]=k==3?v:(r[q]&((1u<<(24-8*k))-1))|v<<(24-8*k);break;}
    case 38:{u32 a=r[s]+im;int k=a&3;u32 v=*(u32*)P(a&~3,4);r[q]=k==0?v:(r[q]&~(~0u>>(8*k)))|v>>(8*k);break;}
    case 42:{u32 a=r[s]+im;int k=a&3;u32*x=(u32*)P(a&~3,4);*x=k==3?r[q]:(*x&~((1u<<(8*k+8))-1))|r[q]>>(24-8*k);break;}
    case 46:{u32 a=r[s]+im;int k=a&3;u32*x=(u32*)P(a&~3,4);*x=k==0?r[q]:(*x&((1u<<(8*k))-1))|r[q]<<(8*k);break;}
    default:die("opcode",w);}
    r[0]=0;
    if(skip){pc=next+4;next=pc+4;}else{pc=next;next=t;}
    while(isstub(pc)&&next==pc+4){ /* arrived at a system call */
      int k;u32 ra;const char*n=name(pc);if(!n)die("unnamed call",pc);
      k=hook(n);ra=k==3?addr("get_msg"):r[31];{int i;for(i=3;i<16;i++)r[i]=0xDEAD0000u+i;r[24]=r[25]=0xDEADBEEF;if(k==2){/* callback: a0 set */ }}
      if(k==3){r[4]=tp;next=pc+4;r[31]=ra;break;}
      if(k==2){r[4]=script[si-1]<0?mark:mark+0x700;next=pc+4;r[31]=ra;}else{pc=ra;next=pc+4;}
      if(k==2)break;}
  }}
int main(int c,char**v){FILE*f;static unsigned char F[4<<20];char l[300],t;u32 a;int i,n;setvbuf(stdout,0,_IONBF,0);
  M=calloc(SIZE,1);card=v[3];out=v[4];f=fopen(v[1],"rb");fread(F,1,sizeof F,f);fclose(f);
  for(i=0;i<*(unsigned short*)(F+44);i++){u32*p=(u32*)(F+*(u32*)(F+28)+32*i);memset(P(p[2],1),0xAA*0,p[5]);memcpy(P(p[2],1),F+p[1],p[4]);}
  if(c>6)strcpy(hang,v[6]);
  if(c>5&&!strcmp(v[5],"backup")){script[6]=0x40;script[7]=0x80;script[8]=0x80;script[9]=0x80;script[10]=0;}
  else if(c>5){ /* long run: N times "start an app, come back, move around, one system message" */
    int k=0,j,b[]={0x40,-2013,0x20,0x10,0x20,0x10,-1010,0x100,0x200,-2011};
    while(script[k]!=-2013)k++;                       /* keep the button setup; the cursor is on Music after it */
    k=6;script[k++]=0x80;for(i=0;i<atoi(v[5]);i++)for(j=0;j<10;j++)script[k++]=b[j];
    script[k++]=0x80;script[k]=0;quiet=1;}
  f=fopen(v[2],"r");while(fgets(l,300,f))if(sscanf(l,"%x %c %47s",&a,&t,sym[ns].n)==3&&a>=BASE&&(t=='T'||t=='t'))sym[ns++].a=a;fclose(f);
  for(i=0;i<ns;i++){u32*w=(u32*)P(sym[i].a,4);for(n=0;n<3;n++)if(w[n]==0xc)stubs[nst++]=sym[i].a;}
  /* start as the system does: main(argc, argv) in its own thread */
  r[29]=0x68D00000;*(u32*)P(0x68D10000,4)=0x68D10100;strcpy(S(0x68D10100),"/mnt/card/apps/ebook/ebook.app");
  pc=addr("main");r[4]=1;r[5]=0x68D10000;r[31]=addr("exit");for(i=16;i<24;i++)r[i]=0xCAFE0000+i;if(!pc)die("no main",0);run();return 0;}
