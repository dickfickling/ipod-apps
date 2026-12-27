/* Makes puzzles with the real Sudoku code on this machine, checks each has exactly one answer with
 * an unrelated solver, then presses random buttons and plays one to the end:
 *   cc -O2 -w -fsanitize=address,undefined -fno-sanitize-recover -I sdk tests/sudoku_sim.c -o work/sudoku && work/sudoku 300 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "../apps/sudoku.c"
static void s_click(void) {}
static u32 T, fake; static int quits; const iPod *ipod;
static void f0(int a,int b,int c,int d,int e){if(state>=BOARD&&(a<0||b<0||a+c>160||b+d>107)){printf("off screen %d %d %d %d\n",a,b,c,d);exit(1);}}
static void ft(const char*s,int x,int y,int f,int a,int b){} static void fi(const u8*s,int x,int y,int w,int h,int b){f0(x,y,w,h,b);}
static void fr(void){} static void fti(const char*a,const char*b){} static void fto(int a,int b){}
static u32 fm(void){return T+=fake;} static int frn(int n){return rand()%n;}
static int ff(char*o,const char*f,...){va_list a;va_start(a,f);return vsprintf(o,f,a);}
static int fsv(const char*n,const void*d,int s){return 1;} static int fld(const char*n,void*d,int s){return 0;}
static void fm1(int a){} static void fq(void){quits++;}
static int answers(u8 *g){                         /* counts up to 2, by plain search */
    int best=-1,bn=10,bc=0;
    for(int i=0;i<81;i++)if(!g[i]){int c=0,n=0;for(int j=0;j<81;j++)if(together(i,j)&&g[j])c|=1<<g[j];
        for(int d=1;d<10;d++)n+=!(c>>d&1); if(n<bn)bn=n,best=i,bc=c;}
    if(best<0)return 1; int t=0;
    for(int d=1;d<10&&t<2;d++)if(!(bc>>d&1)){g[best]=d;t+=answers(g);} g[best]=0; return t;
}
#define CHECK(c) do{if(!(c)){printf("BROKEN %s\n",#c);exit(1);}}while(0)
int main(int c,char**v){
    static iPod I={.click = s_click, .version=1,.fill=f0,.text=ft,.image=fi,.redraw=fr,.title=fti,.tone=fto,.millis=fm,.random=frn,.format=ff,.use_menu=fm1,.quit=fq,.save=fsv,.load=fld,.take_buttons=fm1}; ipod=&I;
    int games=atoi(v[1]); app_main.start();
    for(int L=0;L<3;L++){ long clues=0,again=0,gave=0; int lo=81,hi=0;
        for(int s=0;s<games;s++){ make_level=L;make_step=tries=0; while(!make_more()); again+=tries; gave+=tries==30;
            u8 g[81]; memcpy(g,making,81); int n=givens(g); clues+=n; if(n<lo)lo=n; if(n>hi)hi=n; CHECK(answers(g)==1); CHECK(solvable(making,L)); }
        printf("%-6s %d puzzles, one answer each; clues %d to %d, average %.1f; thrown away per puzzle %.2f, gave up %ld\n",LEVELS[L],games,lo,hi,(double)clues/games,(double)again/games,gave); }
    int solved=0,placed=0; fake=1;
    for(int i=0;i<3000000;i++){ int r=rand()%40; T+=20; if(r<5){ if(r!=MENU||rand()%60==0) app_main.button(r);} else if(r<20)app_main.wheel(rand()%25-12); else app_main.tick(); if(i%16==0)app_main.draw();
        CHECK(row>=0&&row<4&&at>=0&&at<81&&pick>=0&&pick<=CLEAR); if(state>=BOARD){CHECK(!game.given[at]); for(int k=0;k<81;k++)CHECK(!game.given[k]||game.cell[k]==game.given[k]); placed=givens(game.cell)>placed?givens(game.cell):placed;} }
    printf("random play: nothing broken, up to %d squares full, quit asked %d times\n",placed,quits);
    make_level=1;make_step=tries=0;while(!make_more());begin();game.seconds=61;
    u8 g[81];memcpy(g,game.given,81); for(int i=0;i<81;i++)if(!g[i])for(int d=1;d<10;d++){int ok=1;for(int j=0;j<81;j++)if(together(i,j)&&g[j]==d)ok=0;if(!ok)continue;g[i]=d;if(answers(g)==1)break;g[i]=0;}
    for(int n=0;n<81&&state==BOARD;n++){ for(at=0;game.cell[at];at++); CHECK(state==BOARD); app_main.button(SELECT); int turns=0; while(pick!=g[at]){app_main.wheel(NOTCH);CHECK(++turns<11);} app_main.button(SELECT); }
    CHECK(state==SOLVED&&!game.going&&best[1]); app_main.draw(); puts("a game played to the end is recognised as solved"); }
