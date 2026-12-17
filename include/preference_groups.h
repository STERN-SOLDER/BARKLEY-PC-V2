#pragma once
namespace PreferenceGroups {
constexpr int COUNT=6;
inline const char* name(int group){static const char* names[]={"Controls","Personalization","Battery & Power","Connections","Hardware","Sound"};return group>=0&&group<COUNT?names[group]:"Preference";}
inline int count(int group,bool diagnostics){static const int counts[]={6,5,5,1,4,3};return group<0?COUNT:group>=COUNT?0:group==4&&!diagnostics?3:counts[group];}
inline bool enter(int& group,int& index){if(group>=0||index<0||index>=COUNT)return false;group=index;index=0;return true;}
inline bool back(int& group,int& index){if(group<0)return false;index=group;group=-1;return true;}
inline int item(int group,int index){static const int items[COUNT][6]={{4,14,11,5,13,23},{0,1,2,6,12},{3,20,21,22,7},{8,-1,-1,-1,-1},{9,17,18,10,-1},{15,16,19,-1,-1}};return group>=0&&group<COUNT&&index>=0&&index<6?items[group][index]:-1;}
}
