#pragma once
#include "../ui/Dialog.h"

// One modal layer. The underlying Screen remains the return destination.
namespace dialogs {
using lcd::DialogType;
lcd::Dialog state;
using ConfirmAction=void (*)();
using CancelAction=void (*)(bool exitToPlayer);
ConfirmAction accept=nullptr;
CancelAction cancel=nullptr;
unsigned epoch=0;
void (*turn)(int)=nullptr;

void closeDialog(){
  auto rollback=cancel;
  bool edit=turn!=nullptr;
  turn=nullptr;
  state.type=DialogType::Closed;
  accept=nullptr;cancel=nullptr;++epoch;
  if(edit && rollback)rollback(false);
}
void show(DialogType type,const char* title,const char* line="",const char* extra=""){
  closeDialog();
  state.open(type,millis(),title,line,extra);
}
void showConfirm(const char* title,const char* line,const char* extra,ConfirmAction action){
  show(DialogType::Confirm,title,line,extra);
  accept=action;
}
void showSuccess(const char* title,const char* line=""){show(DialogType::Success,title,line);}
void showInfo(const char* title,const char* line=""){show(DialogType::Info,title,line);}
void showError(const char* title,const char* line=""){show(DialogType::Error,title,line);}
void showProgress(const char* title,CancelAction action=nullptr){
  show(DialogType::Progress,title,"",action?"MENU to cancel":"");
  cancel=action;
}
void progress(unsigned position,unsigned total,const char* line){
  state.percent=total ? 100UL*position/total : 0;
  state.copy(state.message,line);
}
void tick(){
  if(state.expired(millis()))closeDialog();
}
bool handle(Ev event){
  if(!state.active())return false;
  bool exit=event==EV_ENC_LONG;
  bool back=event==EV_MENU || event==EV_MENU_LONG;
  if(state.type==DialogType::Progress){
    if((back || exit) && cancel)cancel(exit);
    return true;
  }
  if(turn && event==EV_ENC_SHORT){accept();return true;}
  if(back || exit || event==EV_ENC_SHORT){
    auto action=(state.yes && event==EV_ENC_SHORT)?accept:nullptr;
    closeDialog();
    if(exit)screen=clockMode?SCR_HOME:SCR_PLAYER;
    if(action)action();
  }
  return true;
}
void paint(const lcd::Dialog& model){
  if(!model.active())return;
  u8g2.setFont(u8g2_font_profont10_mf);
  lcd::drawDialog({u8g2.getBufferPtr()},model,[](lcd::Canvas,const char* s,int x,int y,bool on){
    u8g2.setDrawColor(on?1:0);
    u8g2.drawStr(x,y,s);
  });
  u8g2.setDrawColor(1);
}
void render(){paint(state);}
}
