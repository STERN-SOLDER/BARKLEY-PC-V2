#include <initializer_list>
#include "encoder_decoder.h"
#include <cassert>
#include <cstdio>
int main(){
 EncoderDecoder d;d.reset(3);int n=0;
 for(int j=0;j<100;++j)for(int a:{1,0,2,3})n+=d.sample(a);
 assert(n==200);
 for(int j=0;j<100;++j)for(int a:{2,0,1,3})n+=d.sample(a);
 assert(n==0);
 for(int j=0;j<100;++j){assert(d.sample(3)==0);assert(d.sample(1)==0);assert(d.sample(3)==0);}
 assert(d.sample(0)==0&&d.invalidTransitions()==1);
 d.reset(3);assert(d.sample(1)==0&&d.sample(0)==1&&d.sample(1)==0&&d.sample(3)==-1);
 for(uint8_t mode:{1,2,4}){
  d.reset(3);d.mode(mode);int count=0;
  for(int j=0;j<40;++j)for(int a:{1,0,2,3})count+=d.sample(a);
  assert(count==160/mode);
  for(int j=0;j<40;++j)for(int a:{2,0,1,3})count+=d.sample(a);
  assert(count==0);
 }
 EncoderFilter f;f.reset(3);
 assert(!f.sample(1)&&!f.sample(3)&&!f.sample(3)&&f.state()==3);
 assert(!f.sample(1)&&f.sample(1)&&f.state()==1&&!f.sample(1));
 EncoderQueue q;for(int j=0;j<128;++j)assert(q.push(j%2?1:-1));assert(!q.push(1));
 for(int j=0;j<128;++j)assert(q.pop()==(j%2?1:-1));assert(!q.pending()&&!q.pop());
 for(int j=0;j<500;++j){assert(q.push(1));assert(q.pop()==1);}
 using namespace EncoderCalibration;
 for(int mode:{1,2,4}){
  const int n=10*mode;
  Reading cw(n+3,3,0,n/2,n/2),ccw(2,n+2,0,n/2,n/2);
  auto result=infer(cw,ccw);assert(result.edges==mode&&!result.reversed);
  result=infer(ccw,cw);assert(result.edges==mode&&result.reversed);
  cw.invalid=1;assert(!infer(cw,ccw).edges);
  cw.invalid=0;cw.b=0;assert(!infer(cw,ccw).edges);
  cw.b=n/2;assert(!infer(cw,cw).edges);
  ccw.minus++;assert(!infer(cw,ccw).edges);
 }
 puts("PASS configurable edges, stable-sample filter, FIFO order and overflow, automatic calibration and invalid-signal rejection");
 puts("PASS encoder: 100 clockwise/counterclockwise detents, one step per half-cycle, contact bounce, reversal, illegal jump rejection");
}
