#include "components/presto_test_ui/gesture.h"
#include <cassert>
#include <iostream>
using esphome::presto_test_ui::Gesture;
using R=Gesture::Request;
static Gesture ready() { Gesture g; g.connection(true); g.imported(true,false,1000); return g; }
int main() {
  Gesture g;
  g.down(120,140,1,1000); assert(g.up(1100)==R::NONE);
  g.connection(true); g.down(120,140,1,1200); assert(g.up(1300)==R::NONE);
  g.imported(true,false,1400); assert(g.ready());
  g.down(120,140,1,2000); g.tick(7000); assert(g.requests==0 && g.armed);
  assert(g.up(7100)==R::TURN_ON); assert(g.pending && !g.state && !g.ready());
  assert(g.up(7110)==R::NONE); g.down(120,140,1,7120); assert(g.up(7130)==R::NONE);
  g.imported(true,true,7150); assert(g.acknowledgements==1 && g.last_ack_ms==50 && g.state);
  g.down(120,140,1,7200); assert(g.up(7250)==R::NONE); // contact debounce
  g.down(120,140,1,7500); assert(g.up(7600)==R::TURN_OFF);
  g.imported(true,false,7650); assert(g.acknowledgements==2);

  g=ready(); g.down(120,140,1,2000); g.move(216,140,1); g.move(120,140,1);
  assert(g.up(2300)==R::NONE && g.cancellations==1); // dragging back cannot re-arm
  g.down(23,140,1,2500); g.move(120,140,1); assert(g.up(2700)==R::NONE);
  g.down(120,140,1,3000); g.move(120,140,2); assert(g.up(3300)==R::NONE);
  assert(Gesture::inside(24,108) && Gesture::inside(215,175));
  assert(!Gesture::inside(216,175) && !Gesture::inside(24,176));

  g=ready(); g.down(120,140,1,2000); g.imported(true,true,2100); assert(g.up(2200)==R::NONE);
  g.down(120,140,1,2500); g.health(false); assert(g.up(2600)==R::NONE && !g.ready());
  g=ready(); g.down(120,140,1,2000); g.health(false); g.health(true);
  assert(g.up(2300)==R::NONE); // maintenance cancels a held contact even after health returns
  g=ready(); g.down(120,140,1,2000); assert(g.up(2100)==R::TURN_ON);
  g.tick(5099); assert(g.pending); g.tick(5100); assert(!g.pending && g.timed_out && g.timeouts==1);
  g.imported(true,true,5200); assert(g.state && !g.timed_out && g.acknowledgements==0);

  g=ready(); g.down(120,140,1,2000); assert(g.up(2100)==R::TURN_ON);
  g.connection(false); assert(!g.known && !g.pending); g.connection(true); assert(!g.ready());
  g.imported(true,false,4000); assert(g.ready());
  g.imported(false,false,4100); assert(!g.ready());

  g=ready(); g.down(120,140,1,0xfffffff0u); assert(g.up(0xfffffffau)==R::TURN_ON);
  g.tick(2993); assert(g.pending); g.tick(2994); assert(g.timeouts==1 && !g.pending);
  std::cout << "UI gesture tests passed: release-only action, no optimistic state, cancellation, debounce, timeout, reconnect, timer wrap.\n";
}
