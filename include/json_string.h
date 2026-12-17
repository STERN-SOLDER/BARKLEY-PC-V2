#pragma once
#include <stddef.h>
namespace JSONString {
                                                                                   
template<class S>S quote(const S& in){
 S out="\"";out.reserve(in.length()+8);const char* hex="0123456789abcdef";
 for(size_t i=0;i<in.length();){unsigned char c=in[i];
  if(c=='"'||c=='\\'){out+='\\';out+=char(c);++i;}
  else if(c<32){out+="\\u00";out+=hex[c>>4];out+=hex[c&15];++i;}
  else if(c<128){out+=char(c);++i;}
  else {unsigned n=c>=0xc2&&c<=0xdf?2:c>=0xe0&&c<=0xef?3:c>=0xf0&&c<=0xf4?4:0;bool ok=n&&i+n<=in.length();
   for(unsigned j=1;ok&&j<n;++j)ok=(static_cast<unsigned char>(in[i+j])&0xc0)==0x80;
   if(ok&&n>=3){unsigned char b=in[i+1];ok=!(c==0xe0&&b<0xa0)&&!(c==0xed&&b>=0xa0)&&!(c==0xf0&&b<0x90)&&!(c==0xf4&&b>=0x90);}
   if(ok){for(unsigned j=0;j<n;++j)out+=in[i++];}else{out+="\\ufffd";++i;}
  }
 }out+='"';return out;
}
}
