#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "badge.h"
extern volatile u32 frames; int entry(const struct badge_api*);
static u16 fb[360*360]; static int ax,ay,aw,ah,pos; static u32 clk=12345; static int nshots; static const char*nm; 
static u32 shots[]={3,40,120,250,400,700}; static u32 heap;
static void area(int x,int y,int w,int h){if(x<0||y<0||x+w>360||y+h>360||(x&1)||(y&1)){printf("BAD AREA %d %d %d %d\n",x,y,w,h);exit(1);}ax=x;ay=y;aw=w;ah=h;pos=0;}
static void push(const u8*p,u32 n){for(u32 i=0;i<n;i+=2,pos++){if(pos>=aw*ah){printf("OVERRUN\n");exit(1);}fb[(ay+pos/aw)*360+ax+pos%aw]=p[i]<<8|p[i+1];}}
static void pc(u16 c,u32 n){u8 q[2]={c>>8,c};while(n--)push(q,2);}
static void done(void){if(pos!=aw*ah){printf("SHORT %d\n",pos);exit(1);}}
static void fill(int x,int y,int w,int h,u16 c){area(x,y,w,h);pc(c,w*h);}
static void text(int x,int y,int s,u16 f,u16 b,const char*t){printf("  text '%s'\n",t);fill(x,y,(int)strlen(t)*6*s,8*s,f);}
static void shot(void){char p[99];snprintf(p,99,"/tmp/ps/%s_%d.ppm",nm,nshots++);FILE*f=fopen(p,"wb");fprintf(f,"P6 360 360 255\n");for(int i=0;i<360*360;i++){int dx=i%360-180,dy=i/360-180;u16 c=dx*dx+dy*dy>180*180?0x4208:fb[i];fputc((c>>11)<<3,f);fputc((c>>5&63)<<2,f);fputc((c&31)<<3,f);}fclose(f);}
static int taps(int*x,int*y){u32 k=frames/12*2654435761u;*x=60+(k>>8)%240;*y=60+(k>>17)%270;return frames%12<4;}
static int down(void){u32 f=frames;return !getenv("NOTOUCH")&&f>=60&&f%200<120;}
static int touch(int*x,int*y){if(getenv("TAPS"))return taps(x,y);int k=frames*3;*x=180+(k%200-100);*y=110+(k/3%90);return down();}
static u32 btns(void){return 0;}
static int poll(int*c,int*a){static u32 last;if(frames/150!=last){last=frames/150;*c=EV_CLICK;*a=1<<(last%3);return 1;}return 0;}
static int ex(void){if(nshots<6&&frames>=shots[nshots])shot();return frames>1500||clk>400000;}
static void sl(u32 m){clk+=m;} static u32 ms(void){return clk;}
static void*ma(u32 n){heap+=n;return malloc(n);} static void fr(void*p){free(p);}
int main(int c,char**v){nm=v[1];struct badge_api a={1,area,push,pc,done,fill,text,btns,touch,poll,ex,sl,ms,0,0,ma,fr};int r=entry(&a);printf("%s returned %d after %u frames, heap %u, shots %d\n",nm,r,frames,heap,nshots);return 0;}
