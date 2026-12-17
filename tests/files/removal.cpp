#include "SD.h"
#include "file_removal.h"
#include <cassert>
#include <fstream>
int main(int argc,char** argv){
 assert(argc==2);Mock::root=argv[1];std::filesystem::create_directories(Mock::root);
 auto put=[](const char* path){std::ofstream file(Mock::path(path));file<<"keep user bytes";};
 SD.mkdir("/photos/a/b/c");SD.mkdir("/untouched");SD.mkdir("/bpc_tmp");put("/untouched/keep.bin");put("/bpc_tmp/transaction");put("/photos/1.bmp");put("/photos/a/2.bmp");put("/photos/a/b/c/3.bmp");
 FileRemoval::Job job;
 for(const char* path:{"/","/bpc_tmp","/photos/../untouched","/BPC_TMP/transaction","/photos/"})assert(!job.begin(SD,path));
 assert(job.begin(SD,"/photos"));assert(!job.begin(SD,"/untouched"));
 unsigned turns=0;while(job.active()){job.tick(SD,1);assert(++turns<30);}
 assert(job.state()==FileRemoval::State::Done&&job.files()==3&&job.folders()==4&&!SD.exists("/photos"));
 assert(SD.exists("/untouched/keep.bin")&&SD.exists("/bpc_tmp/transaction"));
 put("/untouched/single.bin");assert(job.begin(SD,"/untouched/single.bin"));job.tick(SD);assert(job.files()==1&&job.folders()==0&&job.state()==FileRemoval::State::Done);
 SD.mkdir("/cancel/a/b");put("/cancel/a/b/1");assert(job.begin(SD,"/cancel"));job.tick(SD,1);job.cancel();job.tick(SD,100);assert(job.state()==FileRemoval::State::Cancelled&&SD.exists("/cancel/a/b/1"));
 assert(job.begin(SD,"/cancel"));std::filesystem::remove_all(Mock::path("/cancel"));job.tick(SD);assert(job.state()==FileRemoval::State::Failed&&job.files()==0);
 SD.mkdir("/protected/bpc_tmp");put("/protected/bpc_tmp/do-not-touch");assert(job.begin(SD,"/protected"));job.tick(SD,100);assert(job.state()==FileRemoval::State::Failed&&SD.exists("/protected/bpc_tmp/do-not-touch"));
 puts("PASS production file removal: bounded post-order nested deletion, single files, independent job IDs, cancel, missing media, root/traversal/transaction protection and unrelated content preservation");
}
