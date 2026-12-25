/* The real MAC-MAN code, played with random buttons on this machine, checking the rules as it goes:
 *   cc -O2 -w -fsanitize=address,undefined -fno-sanitize-recover -I sdk tests/macman_sim.c -o work/sim && work/sim 2000
 * This is how the walk-through-walls bug was pinned down. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "../apps/MAC-MAN.c"
static u32 T; static int saved; const iPod *ipod;
static void f0(int a,int b,int c,int d,int e){(void)a;(void)b;(void)c;(void)d;(void)e;}
static void ft(const char*s,int x,int y,int f,int a,int b){(void)s;}
static void fi(const u8*s,int x,int y,int w,int h,int b){(void)s;}
static void fr(void){} static void fti(const char*a,const char*b){} static void fto(int a,int b){if(a<20||b<=0)abort();}
static void fb(int on){} static u32 fm(void){return T;} static int frn(int n){return rand()%n;} static int ff(char*o,const char*f,...){va_list a;va_start(a,f);return vsprintf(o,f,a);}
static int fsv(const char*n,const void*d,int s){saved=*(int*)d;return 1;} static int fld(const char*n,void*d,int s){return 0;}
#define CHECK(c) do{if(!(c)){printf("BROKEN %s seed %d t %u level %d\n",#c,seed,T,level);exit(1);}}while(0)
static int bfs(int x,int y,int out[H][W],int avoid){ int q[H*W],a=0,b=0; for(int i=0;i<H*W;i++)out[i/W][i%W]=999; out[y][x]=0;q[b++]=y*W+x;
 while(a<b){int c=q[a++],cx=c%W,cy=c/W;for(int d=0;d<4;d++)if(open_to(cx,cy,d)){int nx=cx+DX[d],ny=cy+DY[d];int bad=0;
  if(avoid&&(int)(dark_until-now)<=0)for(int i=0;i<pods_out;i++)if(far(nx,ny,pods[i].x,pods[i].y)<=2&&out[cy][cx]<4)bad=1;
  if(!bad&&out[ny][nx]==999){out[ny][nx]=out[cy][cx]+1;q[b++]=ny*W+nx;}}} return b; }
int main(int c,char**v){
 static iPod I={.version=1,.fill=f0,.text=ft,.image=fi,.redraw=fr,.title=fti,.tone=fto,.millis=fm,.random=frn,.format=ff,.save=fsv,.load=fld,.take_buttons=fb}; ipod=&I;
 int maxl=0,games=atoi(v[1]),use_turns=0; long tot=0,lev=0; int hist[12]={0};
 for(int seed=1;seed<=games;seed++){ srand(seed); T=seed*7; memset(&mac,0,sizeof mac);best=0;state=READY; then=T; now=T; app_main.start();
  int D[H][W]; int plans=0; u32 limit=T+1000*1800, last=T; int lastleft=left;
  while(state!=OVER&&T<limit){ int was=state==PLAYING&&!turn,dir=mac.dir; T+=20; app_main.tick();
   if(was&&state==PLAYING)CHECK(mac.dir==dir);
   if(state==READY){ CHECK(bfs(0,0,D,0)==W*H); for(int y=0;y<H;y++)for(int x=0;x<W;x++){CHECK(exits(x,y)>=2);CHECK(open_to(x,y,1)==open_to(W-1-x,y,3));}
     app_main.button(SELECT); last=T; continue; }
   if(left!=lastleft){lastleft=left;last=T;}
   int n=0;for(int y=0;y<H;y++)for(int x=0;x<W;x++)n+=!!food[y][x]; CHECK(n==left);
   for(int i=-1;i<pods_out;i++){Mover*a=i<0?&mac:&pods[i]; CHECK(inside(a->x,a->y,W)); CHECK(a->p>=0&&a->p<CELL); if(a->p)CHECK(open_to(a->x,a->y,a->dir));}
   if(state!=PLAYING)continue;
   if(rand()%6==0)app_main.button((int[]){PREVIOUS,NEXT,SELECT}[rand()%3]);
   T+=rand()%45;
  }
  CHECK(state==OVER||T>=limit); if(state==OVER)CHECK(saved==score&&lives==0); tot+=score;lev+=level;hist[level>11?11:level]++; if(level>maxl)maxl=level; }
 printf("%d games, no rule broken. average score %ld, average level %.1f, highest %d, turns %d\nended on level:",games,tot/games,(double)lev/games,maxl,use_turns); for(int i=1;i<12;i++)printf(" %d:%d",i,hist[i]); puts(""); }
