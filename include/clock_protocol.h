#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
namespace ClockProtocol {
struct Request {uint64_t millis=0;int offset=0;char zone[40]={};};
                                                                                 
inline bool parse(const char* text,Request& r){
 if(!text||strncmp(text,"time sync ",10))return false;
 Request next;const char* p=text+10;unsigned digits=0;
 while(*p>='0'&&*p<='9'){if(++digits>13)return false;next.millis=next.millis*10+unsigned(*p++-'0');}
 if(digits!=13||*p++!=' ')return false;
 bool negative=false;if(*p=='-'||*p=='+')negative=*p++=='-';
 digits=0;while(*p>='0'&&*p<='9'){if(++digits>3)return false;next.offset=next.offset*10+unsigned(*p++-'0');}
 if(!digits||next.offset>840||*p++!=' ')return false;if(negative)next.offset=-next.offset;
 size_t n=0;while(*p){char c=*p++;if(n>=sizeof(next.zone)-1||!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='/'||c=='_'||c=='-'||c=='+'))return false;next.zone[n++]=c;}
 if(!n||next.millis<1704067200000ULL||next.millis>4102444800000ULL)return false;r=next;return true;
}
}
