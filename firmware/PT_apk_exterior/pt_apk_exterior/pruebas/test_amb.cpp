#include "env_logic.h"
#include <cstdio>
#include <cstring>
using namespace env;
static int fails=0;
#define CHECK(c) do{ if(!(c)){ printf("FALLA %s:%d %s\n",__FILE__,__LINE__,#c); ++fails;} }while(0)
int main(){
  Controller c; char r[480]; char w[480];
  AirSample air{ModState::Ok,true,22.0f,50.0f};
  Co2Sample co2{ModState::Ok,true,1500,22,50};   // CO2 alto: en auto pide los 2 ventiladores
  ExtSample ext{false,false,0,0};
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
  c.status_json(r,sizeof r); printf("STATUS (%zu B): %s\n",strlen(r),r);
  CHECK(strlen(r)<400);
  CHECK(strstr(r,"\"t_ext_c\":")!=nullptr);
  CHECK(strstr(r,"\"t_ext_prev_c\":")!=nullptr);
  CHECK(strstr(r,"\"t_ext_hat_c\":")!=nullptr);
  CHECK(strstr(r,"\"t_hat_c\":")!=nullptr);
  c.status_json_wire(w,sizeof w); printf("WIRE (%zu B): %s\n",strlen(w),w);
  CHECK(strlen(w)<=240);
  CHECK(strstr(w,"\"t_ext_prev_c\":")==nullptr);
  CHECK(strstr(w,"\"t_ext_hat_c\":")==nullptr);
  CHECK(strstr(w,"\"t_hat_c\":")!=nullptr);

  /* Lectura fresca sin par de 1 h: t_ext_c se publica; el pronóstico queda null. */
  ExtSample solo_fresh{false,true,18.50f,0};
  o=c.step(air,low,solo_fresh,24000);
  c.status_json(r,sizeof r); printf("STATUS fresh (%zu B): %s\n",strlen(r),r);
  CHECK(strstr(r,"\"t_ext_c\":18.50")!=nullptr);
  CHECK(strstr(r,"\"t_ext_prev_c\":null")!=nullptr);
  CHECK(strstr(r,"\"t_hat_c\":null")!=nullptr);

  /* Pronóstico en MANUAL: se publica, no enciende el calefactor. */
  Controller m;
  char reply[80];
  m.on_line("AUTO 0",reply,sizeof reply);
  ExtSample ex{true, true, 10.0f, 10.0f};          // par válido: hay t_ext_hat y t_hat
  AirSample cool{ModState::Ok,true,15.0f,40.0f};
  Co2Sample okco2{ModState::Ok,true,400,15,40};
  o=m.step(cool,okco2,ex,1000);
  CHECK(!m.auto_on());
  CHECK(!o.heater && !o.fan && !o.fan2);     // actuadores solo por orden manual
  m.status_json(r,sizeof r);
  printf("MANUAL+ext STATUS: %s\n",r);
  CHECK(strstr(r,"\"t_ext_c\":10.00")!=nullptr);
  CHECK(strstr(r,"\"t_ext_prev_c\":10.00")!=nullptr);
  CHECK(strstr(r,"\"t_ext_hat_c\":null")==nullptr);  // hay número
  CHECK(strstr(r,"\"t_hat_c\":null")==nullptr);
  char extra[96];
  m.forecast_extra_json(extra,sizeof extra);
  printf("PTF1: %s (%zu B)\n",extra,strlen(extra));
  CHECK(strncmp(extra,"{\"t_ext_prev_c\":",16)==0);
  CHECK(strlen(extra)<=96);
  char csv[160];
  m.csv_line(csv,sizeof csv,123456);
  printf("CSV: %s\n",csv);
  CHECK(strncmp(csv,"csv,123456,",11)==0);
  CHECK(strstr(csv,",0")!=nullptr);  // auto=0 al final

  /* En AUTO el mismo par sí puede pedir calor (t_hat < consigna 27 °C). */
  Controller a;
  o=a.step(cool,okco2,ex,1000);
  CHECK(a.auto_on());
  CHECK(o.heat_demand);                    // pronóstico manda en automático
  CHECK(o.fan);                            // HEAT exige FAN1

  printf(fails?"AMBIENTAL: %d fallas\n":"AMBIENTAL: todo ok\n",fails); return fails;
}
