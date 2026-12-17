#pragma once
#include "file_path.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
namespace FileRemoval {
enum class State:uint8_t {Idle,Running,Done,Cancelled,Failed};
                                                                             
                                                                           
class Job {
 State state_=State::Idle;
 char target_[FilePath::MAX+1]={},current_[FilePath::MAX+1]={},error_[96]={};
 uint32_t id_=0,files_=0,folders_=0;
 void fail(const char* why){snprintf(error_,sizeof(error_),"%s",why);state_=State::Failed;}
 void parent(){
  if(!strcmp(current_,target_)){state_=State::Done;return;}
  char* slash=strrchr(current_,'/');
  if(!slash||size_t(slash-current_)<strlen(target_)){fail("Path escaped deletion target");return;}
  *slash=0;
 }
public:
 bool active()const{return state_==State::Running;}
 State state()const{return state_;}uint32_t id()const{return id_;}
 uint32_t files()const{return files_;}uint32_t folders()const{return folders_;}
 const char* target()const{return target_;}const char* error()const{return error_;}
 const char* status()const{switch(state_){case State::Running:return "running";case State::Done:return "done";case State::Cancelled:return "cancelled";case State::Failed:return "failed";default:return "idle";}}
 template<class FS> bool begin(FS& fs,const char* path){
  if(active())return false;
  if(!FilePath::valid(path,false))return false;
  auto file=fs.open(path);if(!file)return false;file.close();
  snprintf(target_,sizeof(target_),"%s",path);snprintf(current_,sizeof(current_),"%s",path);
  error_[0]=0;files_=folders_=0;if(!++id_)++id_;state_=State::Running;return true;
 }
 void cancel(){if(active())state_=State::Cancelled;}
 template<class FS> void tick(FS& fs,unsigned limit=4){
  for(unsigned work=0;active()&&work<limit;++work){
   if(!FilePath::valid(current_,false)){fail("Unsafe/protected path; remaining files kept");break;}
   auto entry=fs.open(current_);
   if(!entry){fail("Cannot open entry; card may be unavailable");break;}
   const bool directory=entry.isDirectory();
   if(directory){
    auto child=entry.openNextFile();
    if(child){
                                                                
     const char* name=FilePath::basename(child.name());
     char next[FilePath::MAX+1];
     const int n=snprintf(next,sizeof(next),"%s/%s",current_,name);
     child.close();entry.close();
     if(n<0||size_t(n)>=sizeof(next)||!FilePath::valid(next,false)){fail("Unsupported/protected child; remaining files kept");break;}
     memcpy(current_,next,size_t(n)+1);continue;
    }
    child.close();entry.close();
    if(!fs.rmdir(current_)){fail("Cannot remove folder; remaining files kept");break;}
    ++folders_;
   }else{
    entry.close();if(!fs.remove(current_)){fail("Cannot remove file; remaining files kept");break;}++files_;
   }
   parent();
  }
 }
};
}
