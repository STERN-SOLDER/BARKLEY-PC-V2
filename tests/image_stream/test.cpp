#include <Arduino.h>
#include "image_stream.h"
#include <vector>
#include <cassert>
#include <cstdio>
struct MemoryFile {std::vector<uint8_t> bytes;size_t pos=0,reads=0,seeks=0;int failRead=-1;size_t size(){return bytes.size();}bool seek(size_t p){++seeks;pos=p;return p<=size();}size_t read(uint8_t* p,size_t n){if(failRead>=0&&int(reads)==failRead)return 0;++reads;if(n>size()-pos)n=size()-pos;memcpy(p,bytes.data()+pos,n);pos+=n;return n;}};
uint8_t progress=0;void observe(const char* phase,uint8_t value){assert(!strcmp(phase,"Checking SD file")&&value>=progress&&value<=100);progress=value;}
void append32(std::vector<uint8_t>& v,uint32_t n){for(int i=0;i<4;++i)v.push_back(n>>(8*i));}
std::vector<uint8_t> make(unsigned extra){std::vector<uint8_t> v(24);v[0]=0xe9;v[1]=3;uint8_t sum=0xef;for(unsigned i=0;i<3;++i){append32(v,0x3c000020);unsigned n=i==0?256:i==1?1024*1024+extra:31;append32(v,n);for(unsigned j=0;j<n;++j){uint8_t b=(j*19+i*37)&255;v.push_back(b);sum^=b;}}while(v.size()%16!=15)v.push_back(0);v.push_back(sum);uint8_t digest[32];SHA256(v.data(),v.size(),digest);v.insert(v.end(),digest,digest+32);return v;}
int main(){MemoryFile empty;IOMemory::fail=true;assert(!ImageStream::verify(empty,1)&&IOMemory::active==0);IOMemory::fail=false;for(unsigned align=0;align<16;++align){MemoryFile f;f.bytes=make(align);uint8_t expected[32],actual[32];SHA256(f.bytes.data(),f.bytes.size(),expected);progress=0;assert(ImageStream::verify(f,3,actual,observe)&&!memcmp(expected,actual,32)&&progress==100&&f.seeks==1&&f.reads<280);
 auto original=f.bytes;
 for(size_t offset:{size_t(320),f.bytes.size()-33,f.bytes.size()-1}){f.bytes=original;f.bytes[offset]^=1;f.reads=0;progress=0;assert(!ImageStream::verify(f,3,actual,observe));}
 f.bytes=original;for(int fail:{0,1,2,10,100,260}){f.reads=0;f.failRead=fail;progress=0;assert(!ImageStream::verify(f,3,actual,observe));}f.failRead=-1;
 f.bytes=original;for(int i=0;i<4;++i)f.bytes[28+i]=0;f.reads=0;assert(!ImageStream::verify(f,3));
 }
 assert(IOMemory::active==0);
 puts("PASS actual one-pass image verifier:16 segment alignments,1MiB payload/complete SHA, embedded SHA/checksum, read/length corruption, monotonic real progress; one seek and<280 reads instead of repeated full passes");}
