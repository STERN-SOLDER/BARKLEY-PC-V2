from pathlib import Path
import subprocess,tempfile,os
r=Path(__file__).resolve().parents[2];s=(r/'src/main.cpp').read_text()
def function(name,ret='void'):
 a=s.index(ret+' '+name+'(');i=s.index('{',a);depth=1;j=i+1
 while depth:depth+=(s[j]=='{')-(s[j]=='}');j+=1
 return s[a:j]+'\n'
fixture='''
#include "sdk.h"
#include "system_settings.h"
#include "preference_groups.h"
#include "ui_theme.h"
#include "network_service.h"
#include "../wheel/mock_runtime.h"
using UITheme::themes;
ClassicList::State settingsWheel,homeWheel,filesWheel;int& settingsIndex=settingsWheel.cursor;int& selected=homeWheel.cursor;int& selectedFile=filesWheel.cursor;
int settingsGroup=-1,fileCount=7;const int MENU_COUNT=13;bool fileDetail=false,dirty=false,oledDirty=false,bootAnimation=true;uint8_t theme=0,menuTextSize=1;uint16_t bright=0xfe60;char preferenceNotice[55]={};
enum class Screen{Home,Commands,Settings,Files};Screen screen=Screen::Settings;
namespace SystemSettings{bool peripheral5VEnabled(){return true;}Config c;const Config& get(){return c;}}
namespace S3Board {uint8_t encoderMode(){return 2;}bool screenOffByButton(){return false;}bool displaySupplyEnabled(){return true;}}
namespace ShellSounds {struct Config{uint8_t enabled=1,volume=35;};Config config(){return {};}}
namespace SharedAudio {uint8_t volume(){return 50;}}
namespace NetworkService{State state_;const State& state(){return state_;}}
'''
checks='''
int main(){
 std::set<int> seen;settingsGroup=-1;drawSettings();assert(WheelMenu::lastFrame.count==6);
 for(int group=0;group<6;++group){settingsGroup=group;settingsWheel.reset();for(int item=0;item<preferenceCount();++item){settingsWheel.reset(item);drawSettings();const auto& m=WheelMenu::lastFrame;assert(!strcmp(m.heading,PreferenceGroups::name(group)));assert(m.count==preferenceCount());int id=PreferenceGroups::item(group,item);seen.insert(id);bool found=false;for(int k=0;k<m.slots;++k)if(m.offsets[k]==0){assert(strlen(m.labels[k]));found=true;}assert(found);}}
 assert(seen.size()==(BPC_ENABLE_DIAGNOSTICS?24:23));
 settingsGroup=0;settingsWheel.reset(2);SystemSettings::c.hapticLevel=5;drawSettings();assert(strstr(WheelMenu::lastFrame.detail,"5 / 5"));
 settingsGroup=1;settingsWheel.reset(4);SystemSettings::c.ledLevel=1;drawSettings();assert(strstr(WheelMenu::lastFrame.detail,"1%"));
 settingsGroup=0;settingsWheel.reset();SystemSettings::c.energySaving=1;drawSettings();assert(strstr(WheelMenu::lastFrame.detail,"suspended"));
 // Same event count, wrap, spring and rail displacement in every shell selector.
 for(Screen target:{Screen::Home,Screen::Settings,Screen::Files}){screen=target;auto& list=target==Screen::Home?homeWheel:target==Screen::Files?filesWheel:settingsWheel;list.reset(0);navigate(KEY_X);assert(list.cursor==1&&list.railTarget==1);for(int n=0;n<70;++n)list.animate();assert(list.position==1&&!list.moving());navigate(KEY_S);assert(list.cursor==0);navigate(KEY_S);int count=target==Screen::Home?MENU_COUNT:target==Screen::Files?fileCount:preferenceCount();assert(list.cursor==count-1&&list.railTarget==-1);}
 puts("PASS production shell selectors: every Preference setting/value, category/back compatible IDs, diagnostic visibility, one event/one item, circular wrap and identical spring/rail in root/settings/files");
}
'''
with tempfile.TemporaryDirectory(prefix='wheel-shell-') as d:
 p=Path(d)/'test.cpp';p.write_text('#include <set>\n'+fixture+function('preferenceCount','int')+function('drawSettings')+function('navigate')+checks)
 env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0'
 for diag in [0,1]:
  exe=Path(d)/('test'+str(diag));subprocess.run(['g++','-std=c++17','-g','-fsanitize=address,undefined','-DCONFIG_IDF_TARGET_ESP32S3=1','-DBPC_ENABLE_DIAGNOSTICS='+str(diag),'-I'+str(r/'tests/shared/mocks'),'-I'+str(r/'tests/hardware_test'),'-I'+str(r/'include'),str(p),'-o',str(exe)],check=True);subprocess.run([str(exe)],check=True,env=env)
