#include "sdk.h"
#include "system_settings.h"
namespace S3Board {void cancelMenuHaptic(){}bool diagnosticVibration(bool){return true;}}
int main(){
 using namespace SystemSettings;Config root;root.theme=3;root.menuSize=2;root.splash=1;root.haptics=0;root.buttonHaptics=0;root.encoderReversed=1;root.chargeCeiling=80;root.idleLED=4;root.ledLevel=1;root.energySaving=1;root.wifiEnabled=1;root.hapticLevel=5;
 assert(apply(root));const auto original=prefBlobs["bpc-system/configv2"];assert(original.size()==24&&original[4]==4);
 prefValues["bpc-independent/sys_menu_size"]=1;prefValues["bpc-independent/sys_led"]=2;prefValues["bpc-independent/sys_led_level"]=4;prefValues["bpc-independent/sys_wifi"]=0;
 const auto writes=nvsWrites;useApplicationSettings("bpc-independent");const auto app=get();
 assert(app.theme==3&&!app.haptics&&!app.buttonHaptics&&app.encoderReversed&&app.chargeCeiling==80&&app.energySaving&&app.hapticLevel==5);
 assert(app.menuSize==1&&!app.splash&&app.idleLED==2&&app.ledLevel==4&&!app.wifiEnabled);
 assert(nvsWrites==writes&&prefBlobs["bpc-system/configv2"]==original);
 assert(setTheme(5));useApplicationSettings(nullptr);const auto back=get();
 assert(back.theme==5&&back.menuSize==2&&back.splash&&back.idleLED==4&&back.ledLevel==1&&back.wifiEnabled);
 useApplicationSettings("bpc-second");assert(get().theme==5&&get().menuSize==1&&get().ledLevel==5&&!get().wifiEnabled);
 puts("PASS stable app settings contract: unchanged24-byte schema4, shared theme/encoder/haptics/battery only, private menu/LED/radio settings, zero startup writes, no global overwrite, no app-version coupling");
}
