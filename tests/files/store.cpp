#include "SD.h"
#include "file_path.h"
#include <cassert>
#include <fstream>
#include "../../src/sd_store.cpp"
void put(const char* p,const std::string& s){auto f=SD.open(p,FILE_WRITE);assert(f);assert(f.write((const uint8_t*)s.data(),s.size())==s.size());f.close();}
std::string get(const char* p){File f=SD.open(p);std::string s(f.size(),'\0');assert(f.read((uint8_t*)s.data(),s.size())==s.size());return s;}
void reset(){Mock::cuts=-1;Mock::writeFail=false;Mock::calls=0;std::filesystem::remove_all(Mock::root);std::filesystem::create_directories(Mock::root/"roms/gba");std::filesystem::create_directories(Mock::root/"apps");assert(SDStore::prepare());}
int main(int argc,char** argv){assert(argc>1);Mock::root=argv[1];
 for(const char* bad:{"","roms/gba/x.gba","/../x","/roms/../a","/roms//a","/roms/","/bpc_tmp/a","/BPC_TMP/a","/a/bpc_tmp/c","/a. ","/a.","/a\\b","/a\"b"})assert(!FilePath::valid(bad,false));
 for(const char* good:{"/roms/gba/Harry Potter.gba",u8"/files/Привет.txt","/empty","/.folder/data.bin","/roms/nes/game.nes"})assert(FilePath::valid(good,false));assert(FilePath::valid("/")&&!FilePath::valid("/",false));
 const std::string target="/roms/gba/"+std::string(100,'x')+".gba",before="old working ROM",after(25000,'N');char digest[65];
 for(int cut=0;cut<13;++cut){reset();put(target.c_str(),before);put(SDStore::TEMP,after);assert(SDStore::hash(SDStore::TEMP,digest));Mock::cuts=cut;Mock::calls=0;try{SDStore::publish(target.c_str(),false,digest,after.size());}catch(const std::runtime_error&){}Mock::cuts=-1;assert(SDStore::recover());auto actual=get(target.c_str());assert(actual==before||actual==after);}
 reset();put(target.c_str(),before);put(SDStore::TEMP,after);assert(SDStore::hash(SDStore::TEMP,digest));assert(SDStore::publish(target.c_str(),false,digest,after.size()));assert(get(target.c_str())==after);
                                                                            
 std::string bytes("a\0b\xff",4);for(const char* name:{"/files.txt",u8"/roms/gba/тест.dat","/empty"}){auto contents=std::string(name)=="/empty"?std::string():bytes;assert(SDStore::prepare());put(SDStore::TEMP,contents);assert(SDStore::hash(SDStore::TEMP,digest));assert(SDStore::publish(name,false,digest,contents.size()));assert(get(name)==contents);}
                                                                        
 reset();put(target.c_str(),before);put(SDStore::TEMP,after);SDStore::Record partial{};partial.magic=0x42504333;File part=SD.open("/bpc_tmp/commit.dat",FILE_WRITE);assert(part.write((const uint8_t*)&partial,200)==200);part.close();assert(SDStore::recover()&&get(target.c_str())==before);
                                                                                          
 reset();const char* name="/apps/demo.bin";put(name,before);put("/apps/demo.sha256",std::string(64,'0'));put(SDStore::TEMP,after);assert(SDStore::hash(SDStore::TEMP,digest));SDStore::LegacyRecord old{};old.magic=0x42504332;old.size=after.size();strlcpy(old.path,name,sizeof(old.path));strlcpy(old.digest,digest,sizeof(old.digest));old.app=old.hadData=old.hadHash=1;uint32_t h=2166136261;auto* p=(const uint8_t*)&old;for(size_t i=0;i<offsetof(SDStore::LegacyRecord,crc);++i)h=(h^p[i])*16777619;old.crc=h;File journal=SD.open("/bpc_tmp/commit.dat",FILE_WRITE);assert(journal.write(p,sizeof(old))==sizeof(old));journal.close();assert(SD.rename(name,"/bpc_tmp/old.dat"));assert(SDStore::recover());assert(get(name)==before);
 puts("PASS production SD transactions: generic/long/Unicode/empty/binary files, traversal/internal-path rejection,13 injected power cuts preserve old or verified new file, previous-version journal recovery");
}
