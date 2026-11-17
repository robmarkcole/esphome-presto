#include "components/presto_voice_ui/model.h"
#include <cassert>
#include <iostream>
#include <limits>
using namespace esphome::presto_voice_ui;
int main() {
  Model m;
  assert(m.view()==State::OFFLINE);
  m.imported("responding"); assert(m.imports==0);
  m.connection(true); assert(m.view()==State::WAITING);
  m.imported("idle"); assert(m.view()==State::READY);
  m.imported("idle"); assert(m.transitions==1); // unchanged idle stays valid
  m.imported("listening"); assert(m.view()==State::LISTENING);
  m.imported("processing"); assert(m.view()==State::THINKING);
  m.imported("responding"); assert(m.view()==State::SPEAKING && m.seen_mask==15);
  m.connection(false); assert(m.view()==State::OFFLINE);
  m.connection(true); assert(m.view()==State::WAITING); // no cached speaking after reconnect
  m.imported("unavailable"); assert(m.view()==State::UNAVAILABLE);
  m.imported("unexpected"); assert(m.view()==State::UNKNOWN);
  m.imported("idle"); assert(m.view()==State::READY);
  Navigation n;
  n.down(120,210,1,true,1000); assert(n.armed); assert(!n.details); // hold cannot navigate
  assert(n.up(true,4000) && n.details && n.count==1);
  assert(!n.up(true,4001));
  n.down(120,210,1,true,4100); assert(!n.up(true,4101)); // debounce
  n.down(120,180,1,true,5000); n.move(120,210,1); assert(!n.up(true,5001));
  n.down(120,210,1,true,6000); n.move(120,180,1); n.move(120,210,1); assert(!n.up(true,6001));
  n.down(120,210,2,true,7000); assert(!n.up(true,7001));
  n.down(120,210,1,true,8000); n.move(120,210,2); assert(!n.up(true,8001));
  n.down(120,210,1,true,9000); n.cancel(); assert(!n.up(true,9001)); // maintenance/disconnect
  n.down(120,210,1,false,10000); assert(!n.up(true,10001));
  n.down(120,210,1,true,11000); assert(!n.up(false,11001));
  n.down(120,210,1,true,12000); assert(n.up(true,12001) && !n.details && n.count==2);
  Navigation wrap;
  wrap.down(120,210,1,true,0xfffffff0u); assert(wrap.up(true,0xfffffff0u));
  wrap.down(120,210,1,true,0x20u); assert(!wrap.up(true,0x20u));
  wrap.down(120,210,1,true,0x200u); assert(wrap.up(true,0x200u));
  std::cout<<"Voice model/navigation tests passed\n";
}
