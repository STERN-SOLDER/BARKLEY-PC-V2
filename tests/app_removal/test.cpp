#include "app_removal.h"
#include "audio_retry.h"
#include <cassert>
#include <map>
#include <set>
#include <string>
#include <vector>
struct File {bool valid=false,directory=false;explicit operator bool()const{return valid;}bool isDirectory(){return directory;}void close(){}};
struct Card {
 std::map<std::string,std::string> files;
 std::set<std::string> directories,unreadable,fail;
 std::vector<std::string> removed;
 bool exists(const char* p){return files.count(p)||directories.count(p);}
 File open(const char* p){return {exists(p)&&!unreadable.count(p),bool(directories.count(p))};}
 bool remove(const char* p){removed.push_back(p);if(fail.count(p))return false;return files.erase(p)>0;}
};
int main(){
 using AppRemoval::Result;
 for(const char* id:{"","../music","a/b","a\\b","name.bin","bad-id","a b","aaaaaaaaaaaaaaaaaaaaaaaaa"}){Card fs;assert(AppRemoval::remove(fs,id)==Result::Invalid&&fs.removed.empty());}
 assert(!AppRemoval::validID(nullptr));
 Card card;card.files={{"/apps/images.bin","BIN"},{"/apps/images.sha256","SHA"},{"/apps/other.bin","OTHER"},{"/images/keep.raw","PHOTO"}};
 assert(AppRemoval::remove(card,"images")==Result::Removed&&card.files.size()==2&&card.files.at("/apps/other.bin")=="OTHER"&&card.files.at("/images/keep.raw")=="PHOTO");
 assert(card.removed==std::vector<std::string>({"/apps/images.bin","/apps/images.sha256"}));assert(AppRemoval::remove(card,"images")==Result::Removed);
 for(bool checksum:{false,true}){
  Card fs;fs.files={{"/apps/a.bin","BIN"},{"/apps/a.sha256","SHA"}};const auto before=fs.files;
  fs.unreadable.insert(checksum?"/apps/a.sha256":"/apps/a.bin");assert(AppRemoval::remove(fs,"a")==Result::OpenFailed&&fs.files==before&&fs.removed.empty());
 }
 {Card fs;fs.files["/apps/a.bin"]="BIN";fs.directories.insert("/apps/a.sha256");assert(AppRemoval::remove(fs,"a")==Result::NotFile&&fs.files.at("/apps/a.bin")=="BIN"&&fs.removed.empty());}
 {Card fs;fs.files={{"/apps/a.bin","BIN"},{"/apps/a.sha256","SHA"}};auto before=fs.files;fs.fail.insert("/apps/a.bin");assert(AppRemoval::remove(fs,"a")==Result::BinFailed&&fs.files==before);}
 {Card fs;fs.files={{"/apps/a.bin","BIN"},{"/apps/a.sha256","SHA"}};fs.fail.insert("/apps/a.sha256");assert(AppRemoval::remove(fs,"a")==Result::HashFailed&&!fs.files.count("/apps/a.bin")&&fs.files.at("/apps/a.sha256")=="SHA");fs.fail.clear();assert(AppRemoval::remove(fs,"a")==Result::Removed&&fs.files.empty());}
 AudioRetry retry;uint32_t now=UINT32_MAX-100;
 for(uint32_t wait:{250u,500u,1000u,2000u,4000u,5000u,5000u}){assert(retry.due(now));retry.defer(now);assert(retry.wait==wait&&!retry.due(now+wait-1));now+=wait;assert(retry.due(now));}
 retry.reset();assert(retry.due(now)&&retry.next==250);
 puts("PASS app deletion: exact BIN/SHA only, invalid IDs, preflight conflicts/read failures, partial failure/retry/idempotence; audio retry250..5000ms with millis rollover");
}
