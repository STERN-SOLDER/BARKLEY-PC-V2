"""Run the production mount and directory scanner against a FAT-like card model."""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
hardware = (root / "src/hardware.cpp").read_text()


def block(signature):
    start = hardware.index(signature)
    end = hardware.index("{", start) + 1
    depth = 1
    while depth:
        depth += (hardware[end] == "{") - (hardware[end] == "}")
        end += 1
    return hardware[start:end]


source = r'''
#include <algorithm>
#include <cassert>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "sd_layout.h"
constexpr int FILE_READ=0, CARD_NONE=0;
std::string canonical(std::string p){for(char& c:p)c=char(std::tolower((unsigned char)c));return p;}
struct Entry {
 bool directory=true;std::string bytes;unsigned modified=42;
 bool operator==(const Entry& o)const{return directory==o.directory&&bytes==o.bytes&&modified==o.modified;}
};
struct File {
 bool present=false,directory=false;
 explicit operator bool()const{return present;}
 bool isDirectory()const{return directory;}
 void close(){}
};
struct SPIClass{void begin(int,int,int,int){}} spi;
struct {SPIClass& getSPIinstance(){return spi;}} tft;
namespace Pins{constexpr int SD_SCK=39,SD_MISO=41,SD_MOSI=40,SD_CS=42;constexpr uint32_t SD_HZ=20000000;}
namespace S3Board{bool available=true;bool ready(){return available;}}
namespace StatusLED{bool last=false;void sdMountResult(bool ok){last=ok;}}
struct {template<class... A>void printf(const char*,A...){}void println(const char*){}} Serial;
struct Card {
 std::map<std::string,Entry> nodes{{"/",{}}};
 std::set<std::string> unreadable,failMkdir;
 std::vector<std::string> created;std::vector<uint32_t> attempts;
 bool mounted=true,noCard=false,failFast=false;
 bool exists(const char* p){return nodes.count(canonical(p));}
 File open(const char* p,int mode){assert(mode==FILE_READ);auto key=canonical(p);auto i=nodes.find(key);return {i!=nodes.end()&&!unreadable.count(key),i!=nodes.end()&&i->second.directory};}
 bool mkdir(const char* p){
  auto key=canonical(p);created.push_back(key);assert(!nodes.count(key));
  auto slash=key.find_last_of('/');auto parent=slash?key.substr(0,slash):"/";
  assert(nodes.count(parent)&&nodes.at(parent).directory&&!unreadable.count(parent));
  if(failMkdir.count(key))return false;nodes[key]={};return true;
 }
 bool begin(int,SPIClass&,uint32_t hz){attempts.push_back(hz);return mounted&&!(failFast&&hz==20000000);}
 void end(){}
 int cardType(){return noCard?CARD_NONE:1;}
} SD;
bool sdCardOK=false,tftReady=true,tftEverReady=true;
'''
source += block("void ensureSDFolders()") + "\n" + block("bool mountSD(")
source += r'''
int main(){
 std::set<std::string> expected;
 for(const char* p:SDLayout::DIRECTORIES){assert(p[0]=='/'&&p[strlen(p)-1]!='/');assert(expected.insert(canonical(p)).second);}
 assert(expected.size()==13&&expected.count("/web/converter")&&expected.count("/saves/gba"));
 assert(mountSD(true)&&StatusLED::last&&SD.created.size()==expected.size());
 for(auto& p:expected)assert(SD.nodes.at(p).directory);
 SD.nodes["/music/keep.mp3"]={false,"music bytes",11};
 SD.nodes["/saves/gba/keep.sav"]={false,"save bytes",12};
 SD.nodes["/web/converter/ffmpeg-core.wasm"]={false,"installed converter bytes",13};
 SD.nodes["/files/user folder"]={true,"",14};
 auto snapshot=SD.nodes;SD.created.clear();
 for(int i=0;i<10;++i)assert(mountSD(true));
 assert(SD.created.empty()&&SD.nodes==snapshot); // no directory or file rewritten
 SD.nodes.erase("/videos");snapshot=SD.nodes;assert(mountSD(true));
 assert(SD.created==std::vector<std::string>{"/videos"});
 SD.nodes.erase("/videos");assert(SD.nodes==snapshot);
 // Name conflicts, including a parent file, are preserved and never renamed.
 SD=Card{};sdCardOK=false;
 SD.nodes["/web"]={false,"user file named web",91};
 SD.nodes["/music"]={false,"user file named music",92};
 SD.nodes["/saves"]={true,"",93};SD.unreadable.insert("/saves");
 SD.failMkdir.insert("/images");snapshot=SD.nodes;
 assert(mountSD(true)&&sdCardOK);
 for(auto& pair:snapshot)assert(SD.nodes.at(pair.first)==pair.second);
 assert(!SD.nodes.count("/web/converter")&&!SD.nodes.count("/saves/gba")&&!SD.nodes.count("/images"));
 assert(SD.nodes.count("/videos")&&SD.nodes.count("/bpc_tmp")); // independent paths still checked
 // FAT case-insensitive lookups do not create a second Music/Web/Converter.
 SD=Card{};sdCardOK=false;SD.nodes[canonical("/Music")]={};SD.nodes[canonical("/WEB")]={};SD.nodes[canonical("/Web/Converter")]={};
 assert(mountSD(true));
 for(const char* p:{"/music","/web","/web/converter"})assert(std::find(SD.created.begin(),SD.created.end(),p)==SD.created.end());
 SD=Card{};sdCardOK=false;assert(mountSD(false)&&SD.created.empty());
 SD=Card{};sdCardOK=false;SD.mounted=false;assert(!mountSD(true)&&SD.created.empty());
 SD=Card{};sdCardOK=false;SD.noCard=true;assert(!mountSD(true)&&SD.created.empty());
 SD=Card{};sdCardOK=false;S3Board::available=false;assert(!mountSD(true)&&SD.created.empty());S3Board::available=true;
 SD=Card{};sdCardOK=false;SD.failFast=true;assert(mountSD(true));assert(SD.attempts==std::vector<uint32_t>({20000000,4000000}));
 puts("PASS production SD mount/scanner:13 unique directories, empty/partial card, repeated mounts preserve every entry and byte, conflicts/unreadable parents, mkdir failure, FAT case, absent card, read-only mount and20/4MHz fallback");
}
'''
with tempfile.TemporaryDirectory(prefix="stern-sd-layout-") as directory:
    path = Path(directory) / "test.cpp"
    path.write_text(source)
    executable = Path(directory) / "test"
    subprocess.run([
        "g++", "-std=c++17", "-g", "-fsanitize=address,undefined",
        "-DCONFIG_IDF_TARGET_ESP32S3=1", "-I" + str(root / "include"),
        str(path), "-o", str(executable)
    ], check=True)
    env = os.environ.copy()
    env["ASAN_OPTIONS"] = "detect_leaks=0"
    subprocess.run([str(executable)], env=env, check=True)
