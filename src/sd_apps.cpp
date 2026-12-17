#include "sd_apps.h"
#include "target_config.h"
#include "image_stream.h"
#include <mbedtls/sha256.h>
#include <ctype.h>
#include <string.h>
namespace SDApps {
namespace {
App apps[24]; int used = 0;
uint32_t le32(const uint8_t* p) { return p[0] | uint32_t(p[1])<<8 | uint32_t(p[2])<<16 | uint32_t(p[3])<<24; }
bool at(File& f, uint32_t pos, uint8_t* p, size_t n) { return f.seek(pos) && f.read(p,n)==n; }

}
bool safeName(const char* name) {
    const size_t n=strlen(name); if(!n || n>48 || name[0]=='.' || strstr(name,"..")) return false;
    for(size_t i=0;i<n;++i) if(!isalnum((unsigned char)name[i]) && name[i]!='_' && name[i]!='-' && name[i]!='.') return false;
    return true;
}
bool inspect(File& f, App& app, bool verifyImage,uint8_t* completeSHA,VerifyProgress progress,uint8_t* workspace,size_t workspaceBytes,uint8_t* snapshot,size_t snapshotBytes) {
    uint8_t p[288]; app={};
    if(!f || f.isDirectory() || f.size()<sizeof(p) || f.size()>TargetConfig::APP_SIZE || !at(f,0,p,sizeof(p))) return false;
    if(p[0]!=0xe9 || p[1]<1 || p[1]>16 || (uint16_t(p[12]) | uint16_t(p[13])<<8) != TargetConfig::CHIP_ID || p[23]!=1 || le32(p+32)!=0xabcd5432) return false;
    if(!memchr(p+80,0,32) || !memchr(p+48,0,32)) return false;
    strlcpy(app.role,(char*)p+80,sizeof(app.role)); strlcpy(app.version,(char*)p+48,sizeof(app.version));
    const size_t n=strlen(app.role);
    if(n<10 || strncmp(app.role,"STERN_",6) || strcmp(app.role+n-3,"_V1") ||
       !strcmp(app.role,"STERN_SHELL_V1") || !strcmp(app.role,"STERN_UPDATER_V1")) return false;
    const size_t len=n-9; if(!len || len>=sizeof(app.id)) return false;
    for(size_t i=0;i<len;++i) {
        const char c=app.role[i+6];
        if((c<'A'||c>'Z') && (c<'0'||c>'9') && c!='_') return false;
        app.id[i]=tolower(c); app.label[i]=(i==0?c:tolower(c));
        if(c=='_') app.label[i]=' ';
    }
    return !verifyImage || ImageStream::verify(f,p[1],completeSHA,progress,workspace,workspaceBytes,snapshot,snapshotBytes);
}
void scan() {
    used=0; File dir=SD.open("/apps"); if(!dir || !dir.isDirectory()) return;
    for(File f=dir.openNextFile();f;f=dir.openNextFile()) {
        App a; String name=f.name(); const int slash=name.lastIndexOf('/'); if(slash>=0) name=name.substring(slash+1);
        if(used<24 && name.endsWith(".bin") && inspect(f,a) && name==String(a.id)+".bin" &&
           SD.exists((String("/apps/")+a.id+".sha256").c_str()) && !find(a.id)) apps[used++]=a;
        f.close(); delay(0);
    }
}
int count(){return used;}
const App* get(int i){return i>=0 && i<used?apps+i:nullptr;}
const App* find(const char* id){for(int i=0;i<used;++i)if(!strcmp(id,apps[i].id))return apps+i;return nullptr;}
}
