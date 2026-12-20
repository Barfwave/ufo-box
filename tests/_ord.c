#define main aux_main
#include "aux_kits_test.c"
#undef main
int main2(void);
int main(void){ return main2(); }
int main2(void){
  for(uint32_t g=0;g<2;g++){ int seen[200]={0}; int n=g?DRUM_KITS:DRUM_AUX; int cur=g?DRUM_AUX:0; printf("g%u:",g);
    for(int i=0;i<n;i++){ if(i<14)printf(" %s",DRUM_KIT_NAMES[cur]); seen[cur]++; cur=drum_kit_step(g,cur,1);} 
    int ok=1; for(int k=0;k<n+0;k++){ if(g==0&&k>=DRUM_AUX)break; }
    int cnt=0; for(int k=0;k<DRUM_KITS;k++) cnt+=seen[k]==1; printf("\n distinct visited %d of %d\n",cnt,n);} return 0;}
