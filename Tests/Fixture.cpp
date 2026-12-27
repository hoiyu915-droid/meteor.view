// Generates actual painted paths. No metadata filler, zero padding or external assets.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <string>
#include <sys/stat.h>
static uint32_t seed;
static uint32_t rnd(){ seed^=seed<<13; seed^=seed>>17; seed^=seed<<5; return seed; }
static int jitter(int k){ return int(rnd() % (2*k+1))-k; }
static const char *colors[][7] = {
  {"#122e45","#024967","#2a7b89","#48a2a3","#c3e5ca","#e6c290","#ef7949"},
  {"#1c2245","#413c77","#7854a5","#b36fa6","#e6a6a2","#f9cc8d","#fcf1d0"},
  {"#11352f","#1b5845","#438b67","#79a877","#c1cf9d","#eeb26c","#ca573b"},
  {"#291e40","#533456","#925570","#d77873","#ed9859","#ffe0ab","#f9f1cd"}
};
int main(int argc,char **argv) {
  if (argc!=4) { fprintf(stderr,"usage: fixture output.svg sizeMiB variant0to3\n"); return 2; }
  const uint64_t wanted=uint64_t(atoi(argv[2]))<<20;
  int v=std::max(0,std::min(3,atoi(argv[3]))); seed=0x400135u+v*109;
  if (wanted<1024 || wanted>(uint64_t(1024)<<20)) return 2;
  FILE *f=fopen(argv[1],"wbx"); if(!f) { perror("output"); return 1; }
  setvbuf(f,nullptr,_IOFBF,1048576);
  uint64_t bytes=fprintf(f,"<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:inkscape=\"http://www.inkscape.org/namespaces/inkscape\" width=\"6000\" height=\"4000\" viewBox=\"0 0 6000 4000\">\n"
     "<g id=\"Paper\"><rect width=\"6000\" height=\"4000\" fill=\"%s\"/></g>\n<g inkscape:label=\"筆觸\" inkscape:groupmode=\"layer\" fill=\"none\" stroke-linecap=\"round\" stroke-linejoin=\"round\"><g id=\"Fine strokes\">\n",colors[v][0]);
  uint64_t count=0; bool next=false;
  while(bytes<wanted-340) {
    if(!next && bytes>=wanted/2) { bytes+=fprintf(f,"</g><g data-name=\"細節\">\n");next=true; }
    char b[1200];
    int x=rnd()%6000, y=rnd()%4000;
    double wave=sin(x*.0017+v*1.5)*390+sin(x*.003+y*.002+v)*160+cos(y*.004-v)*125;
    double phase=(y+wave+0.08*(x-3000))/3900.;
    double sun=hypot(x-(4400-740*v),y-(1110+v*305));
    int hue=(int(floor(7.0*phase+19))%7);
    if(sun<620) hue=(sun<560?5:6);
    int slope=int(cos(x*.0017+v*1.5)*-8+cos(x*.003+y*.002+v)*-3+jitter(2));
    int n=0;
    if(v==2) {
      n=snprintf(b,sizeof b,"<path d=\"M%d %dl%d %d\" stroke=\"%s\" stroke-width=\"%d\" opacity=\".48\"/>\n",x,y,5+jitter(4),slope,colors[v][hue],2+int(rnd()%4));
    } else if(v==1) {
      n=snprintf(b,sizeof b,"<path stroke=\"%s\" stroke-width=\"%d.%d\" stroke-opacity=\".4\" d=\"M%d.%d %d.%d",colors[v][hue],1+int(rnd()%3),int(rnd()%10),x,int(rnd()%10),y,int(rnd()%10));
      for(int z=0;z<10;z++) n+=snprintf(b+n,sizeof b-n,"c3.%d %d 6.%d %d 9.%d %d",int(rnd()%10),slope/3+jitter(2),int(rnd()%10),slope*2/3+jitter(2),int(rnd()%10),slope+jitter(1));
      n+=snprintf(b+n,sizeof b-n,"\"/>\n");
    } else if(v==3) {
      n=snprintf(b,sizeof b,"<path fill=\"%s\" opacity=\".6\" d=\"M%d %d q8 %d 20 %d q-10 %d -20 %dz\"/>\n",colors[v][hue],x,y,slope-6,2*slope,-slope+6,-2*slope);
    } else {
      n=snprintf(b,sizeof b,"<path d=\"M%d %dc%d %d %d %d %d %d\" stroke=\"%s\" stroke-width=\"%d.%d\" stroke-opacity=\".6\"/>\n",x,y,5+jitter(2),slope/2+jitter(2),13+jitter(2),slope+jitter(2),21+jitter(2),2*slope,colors[v][hue],2+int(rnd()%4),int(rnd()%10));
    }
    if(n<=0 || n>=int(sizeof b) || fwrite(b,1,n,f)!=size_t(n)) return 1;
    bytes+=n; ++count;
  }
  bytes+=fprintf(f,"</g></g>\n<g id=\"Mark\"><circle cx=\"3000\" cy=\"2000\" r=\"45\" fill=\"%s\"/><path fill=\"#ffffff\" d=\"M3000 1974l26 26 -26 26 -26 -26Z\"/></g><g style=\"display:none\" id=\"Hidden\"><rect width=\"1800\" height=\"1800\" fill=\"#ff00ff\"/></g>\n</svg>\n",colors[v][6]);
  if(fclose(f)) return 1;
  printf("%s bytes=%llu painted paths=%llu\n",argv[1],(unsigned long long)bytes,(unsigned long long)count); fflush(stdout);
}
