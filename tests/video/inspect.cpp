#include "video/avi.h"
#include <fstream>
#include <vector>
#include <cassert>
#include <cstdio>
struct Input:VideoAVI::IO {std::vector<uint8_t> bytes;uint32_t size()const override{return bytes.size();}bool readAt(uint32_t p,void* out,size_t n)override{if(uint64_t(p)+n>bytes.size())return false;memcpy(out,bytes.data()+p,n);return true;}};
int main(int argc,char** argv){assert(argc==2);std::ifstream f(argv[1],std::ios::binary);Input in;in.bytes={std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>()};VideoAVI::Movie m;if(!m.open(in)){fprintf(stderr,"%s\n",m.problem);return 1;}assert(m.width==320&&m.height==240&&m.audioBytes>0);std::vector<uint8_t> jpg(VideoAVI::MAX_JPEG);uint32_t n;assert(m.frame(m.frames()-1,jpg.data(),jpg.size(),n)&&jpg[0]==255&&jpg[1]==216);uint8_t pcm[1024];size_t got=0;assert(m.pcm(m.audioBytes/4*2,pcm,sizeof(pcm),got)&&got);bool nonzero=false;for(size_t i=0;i<got;++i)nonzero|=pcm[i]!=0;assert(nonzero);puts("PASS browser-converted AVI accepted by actual firmware Movie parser/index; last JPEG seek and real nonzero PCM");}
