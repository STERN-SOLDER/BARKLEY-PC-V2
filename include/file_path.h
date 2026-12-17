#pragma once
#include <stddef.h>
#include <string.h>
#include <strings.h>
namespace FilePath {
constexpr size_t MAX=240;
                                                                                   
inline bool valid(const char* p,bool root=true){
 if(!p||p[0]!='/'||strlen(p)>MAX)return false;
 if(!p[1])return root;
 const char* start=p+1;
 for(const char* q=start;;++q){
  unsigned char c=*q;
  if(c&&c!='/'){if(c<32||c==127||strchr("\\\"<>:|?*",c))return false;continue;}
  size_t n=q-start;if(!n||n>200||start[n-1]==' '||start[n-1]=='.')return false;
  if((n==1&&start[0]=='.')||(n==2&&!memcmp(start,"..",2))||(n==7&&!strncasecmp(start,"bpc_tmp",7)))return false;
  if(!c)return true;start=q+1;
 }
}
inline const char* basename(const char* p){const char* s=strrchr(p,'/');return s?s+1:p;}
}
