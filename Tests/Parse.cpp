#include "../Document.hpp"
#include <chrono>
using namespace Meteor;
int main(int argc,char **argv){
  for(int i=1;i<argc;++i){
   try{
    auto start=std::chrono::steady_clock::now();Document doc(argv[i]);doc.parse();
    double secs=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    printf("parsed %.3fs %s: fast=%d size=%gx%g items=%zu points=%zu styles=%zu runs=%zu layers=%zu\n",secs,argv[i],doc.fast,doc.width,doc.height,doc.items.size(),doc.commands.size(),doc.palette.paints.size(),doc.runs.size(),doc.layers.size());
    for(auto &l:doc.layers)printf("  %s parent%d visible%d %llu\n",l.name.c_str(),l.parent,l.visible,(unsigned long long)l.objects);
   }catch(const std::exception&e){fprintf(stderr,"FAIL %s\n",e.what());return 1;}
  }
}
