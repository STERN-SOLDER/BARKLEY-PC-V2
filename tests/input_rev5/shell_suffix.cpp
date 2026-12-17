void tick(){clockMs+=10;pollKeys(true);}
void enter(){keyEvents.push_back(0x90);keyEvents.push_back(0x10);tick();}
int main(){
 BackendPrefs::mode()=2;
 assert(Keypad.begin());enter();assert(actions.size()==1&&actions.back()==KEY_ENTER&&hapticRequests==0);
 encoderEvents.push_back(1);encoderEvents.push_back(-1);tick();
 assert(actions.size()==3&&actions[1]==KEY_X&&actions[2]==KEY_S&&hapticRequests==2);
 screen=Screen::Terminal;encoderEvents.push_back(1);tick();assert(actions.back()==KEY_RIGHT&&hapticRequests==3);
 screen=Screen::Commands;BoardDiagnostics::test=true;encoderEvents.push_back(1);tick();assert(actions.back()==KEY_X&&hapticRequests==4);
 BoardDiagnostics::test=false;BoardDiagnostics::capture=true;auto size=actions.size();encoderEvents.push_back(1);enter();assert(actions.size()==size&&hapticRequests==5);
 BoardDiagnostics::capture=false;screen=Screen::HardwareTest;enter();
 assert(actions.size()==size&&HardwareTest::events.size()==2&&HardwareTest::events[0].key==KEY_ENTER&&HardwareTest::events[0].sw==21);
 assert(HardwareTest::events[1].kind==BPCInput::Kind::Release&&hapticRequests==5&&BoardDiagnostics::matrixCount==6);
 for(auto target:{Screen::Settings,Screen::Network,Screen::Keyboard,Screen::HardwareTest,Screen::DeepSleep}){screen=target;auto before=hapticRequests;encoderEvents.push_back(1);tick();assert(hapticRequests==before+1);}
                                                                           
 screen=Screen::Commands;
 auto beforeHaptics=hapticRequests;
 auto beforeActions=actions.size();
 Keypad.setEncoderHaptics(false);
 for(int i=0;i<64;++i) encoderEvents.push_back(1);
 for(int i=0;i<4;++i) tick();
 assert(encoderEvents.empty() && actions.size()==beforeActions+64 && hapticRequests==beforeHaptics);
 Keypad.setEncoderHaptics(true);
                                                                                       
 assert(Keypad.prepareEnterWake());assert(Keypad.begin());screen=Screen::Commands;
 auto edge=[](unsigned sw){keyEvents.push_back(uint8_t(128+(sw%4)*10+sw/4+1));keyEvents.push_back(uint8_t((sw%4)*10+sw/4+1));tick();};
 for(unsigned mode=0;mode<3;++mode){edge(5);assert(actions.back()==KEY_S);edge(6);assert(actions.back()==KEY_X);edge(7);}
 screen=Screen::Terminal;edge(7);edge(7);edge(5);assert(actions.back()==KEY_CHAR);                                
 auto actionCount=actions.size();auto hapticCount=hapticRequests;MatrixProbe::running=true;encoderEvents.push_back(1);encoderEvents.push_back(-1);tick();assert(actions.size()==actionCount&&encoderEvents.empty()&&hapticRequests==hapticCount);MatrixProbe::running=false;
 puts("PASS actual shell pollKeys + Keypad: SW21 Enter in shell/test, one action per edge, central encoder haptics in all screens/capture exactly once, capture/test isolation, terminal caret");
}
