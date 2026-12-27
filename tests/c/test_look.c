#include <assert.h>
#include <stdio.h>
#include "../../src/c/td_logic.h"
#include "../../src/c/td_look.h"
static void raise_arm(void) {
  for (int i=0;i<6;i++) assert(!td_feed(900,300,0,false));
  assert(!td_feed(0,0,1000,false));
  assert(look_near);
  assert(!td_feed(0,0,1000,true));
  assert(td_feed(0,0,1000,false));
  assert(!look_near && !td_feed(0,0,1000,false));
}
static void exercise(void) {
  TdSettings s;
  int old[TD_SETTING_COUNT]={0};
  td_settings_load(&s,old,(1u<<11)-1,6);
  assert(s.v[TD_SET_LOOK]==0 && td_setting_clamp(TD_SET_LOOK,3)==0);
  assert(td_setting_clamp(TD_SET_LOOK,2)==2);
  raise_arm();
  look_reset();
  for(int i=0;i<10;i++) assert(!td_feed(0,0,1000,false));
  raise_arm();
  assert(!td_look_allowed(0,false,false,false,false));
  for(int i=0;i<4;i++) assert(!td_look_allowed(2,i==0,i==1,i==2,i==3));
  assert(td_look_allowed(1,false,false,false,false));
  assert(td_look_due(1000,0) && !td_look_due(8000,1000) && td_look_due(9000,1000));
  assert(td_sweep(0)==0 && td_sweep(510)==17 && td_sweep(540)==-1);
}
int main(void) {
  exercise();
  puts("Look tests passed");
}
