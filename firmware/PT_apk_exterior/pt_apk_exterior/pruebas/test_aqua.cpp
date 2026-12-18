#include "aqua_logic.h"
#include <cstdio>
#include <cstring>
using namespace aqua;
static int fails=0;
#define CHECK(c) do{ if(!(c)){ printf("FALLA %s:%d %s\n",__FILE__,__LINE__,#c); ++fails;} }while(0)
int main(){
  Controller c; char r[600];
  Inputs in{}; in.level_valid=true; in.level_state=ModState::Ok; in.level_mm=90; in.temp_valid=true; in.temp_state=ModState::Ok; in.temp_c=25; in.turb_counts=2000; in.turb_state=ModState::Ok; in.amb_hum_valid=true; in.amb_hum_pct=80; in.amb_hum_set=40;
  in.now_ms=1000; Outputs o=c.step(in);
  CHECK(!c.auto_on());                     // arranca en MANUAL (como antes)
  c.on_line("AUTO 1",r,sizeof r); CHECK(c.auto_on());
  c.on_line("PUMP 2 1",r,sizeof r); printf("PUMP 2 1 en auto -> %s\n",r);
  CHECK(strncmp(r,"rechazo",7)!=0); CHECK(!c.auto_on());
  in.now_ms=2000; o=c.step(in); CHECK(o.pump[1] && !o.pump[0] && !o.pump[2]);
  c.on_line("AUTO 0",r,sizeof r); in.now_ms=3000; o=c.step(in); CHECK(o.pump[1]); // idempotente
  c.on_line("PUMP 1 1",r,sizeof r); in.now_ms=4000; o=c.step(in); CHECK(o.pump[0] && !o.pump[1]); // una a la vez
  c.on_line("HUMID 1",r,sizeof r); in.now_ms=5000; o=c.step(in);
  CHECK(o.valve);                          // humidificador directo, aunque HUMIDEN=0 y humedad 80 %
  in.level_valid=false; in.level_state=ModState::Error; in.temp_valid=false; in.now_ms=6000; o=c.step(in);
  CHECK(o.pump[0] && o.valve);             // manual sin fail-safe de sensor
  c.on_line("AUTO 1",r,sizeof r); in.now_ms=7000; o=c.step(in);
  CHECK(c.auto_on() && !o.pump[0] && !o.valve);
  c.on_line("HUMID 1",r,sizeof r); printf("HUMID 1 en auto -> %s\n",r); CHECK(!c.auto_on());
  printf(fails?"ACUATICO: %d fallas\n":"ACUATICO: todo ok\n",fails); return fails;
}
