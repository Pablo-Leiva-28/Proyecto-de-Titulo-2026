#include "env_logic.h"
#include <cstdio>
#include <cstring>
using namespace env;
static int fails=0;
#define CHECK(c) do{ if(!(c)){ printf("FALLA %s:%d %s\n",__FILE__,__LINE__,#c); ++fails;} }while(0)
int main(){
  Controller c; char r[400];
  AirSample air{ModState::Ok,true,22.0f,50.0f};
  Co2Sample co2{ModState::Ok,true,1500,22,50};   // CO2 alto: en auto pide los 2 ventiladores
  ExtSample ext{false,0,0};
  Outputs o=c.step(air,co2,ext,1000);
  CHECK(c.auto_on()); CHECK(o.fan && o.fan2);
  c.on_line("FAN 1 1",r,sizeof r); printf("FAN 1 1 en auto -> %s\n",r);
  CHECK(strncmp(r,"rechazo",7)!=0); CHECK(!c.auto_on());
  o=c.step(air,co2,ext,2000);
  CHECK(o.fan); CHECK(!o.fan2);           // CO2 ya no manda en manual
  c.on_line("AUTO 0",r,sizeof r); CHECK(strcmp(r,"auto ok 0")==0);
  o=c.step(air,co2,ext,3000); CHECK(o.fan); // AUTO 0 repetido no apaga lo manual
  c.on_line("HEAT 1",r,sizeof r); CHECK(strcmp(r,"heat ok")==0);
  o=c.step(air,co2,ext,10000); CHECK(o.fan && o.heater && o.heat_pwm_pct==70);
  o=c.step(air,co2,ext,18000); CHECK(o.fan && !o.heater);  // 70 % de 10 s
  c.on_line("FAN 1 0",r,sizeof r); o=c.step(air,co2,ext,20000);
  CHECK(!o.fan && !o.heater);              // sin FAN1 no hay HEAT
  AirSample bad{ModState::Error,false,0,0};
  c.on_line("FAN 2 1",r,sizeof r); o=c.step(bad,co2,ext,21000);
  CHECK(o.fan2 && o.run==NodeRun::Run);   // manual sin fail-safe de sensor
  c.on_line("AUTO 1",r,sizeof r); CHECK(c.auto_on());
  o=c.step(air,co2,ext,22000); CHECK(o.fan && o.fan2); // automático retoma (CO2)
  Co2Sample low{ModState::Ok,true,600,22,50};
  o=c.step(air,low,ext,23000); CHECK(!o.fan && !o.fan2);
  c.on_line("HEAT 1",r,sizeof r); printf("HEAT 1 en auto -> %s\n",r); CHECK(!c.auto_on());
  c.status_json(r,sizeof r); printf("STATUS (%zu B): %s\n",strlen(r),r); CHECK(strlen(r)<=240);
  printf(fails?"AMBIENTAL: %d fallas\n":"AMBIENTAL: todo ok\n",fails); return fails;
}
