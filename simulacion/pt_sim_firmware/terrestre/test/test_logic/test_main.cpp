#include <unity.h>
#include "env_hal.h"
#include "env_logic.h"

using namespace env;

/* Registra cada escritura y verifica en todo instante el enclavamiento físico. */
struct FakeHal : Hal {
    bool fan = true, fan2 = true, heater = true;
    int violations = 0;
    void write(Act a, bool on) override {
        if (a == Act::Fan) fan = on; else if (a == Act::Fan2) fan2 = on; else heater = on;
        if (heater && !fan) ++violations;
    }
};

static AirSample air(float t) { return AirSample{ModState::Ok, true, t, 50.0f}; }
static const AirSample kBad{ModState::Error, false, 0, 0};
static const Co2Sample kCo2Ok{ModState::Ok, true, 800, 20, 50};
static const Co2Sample kCo2Off{ModState::Offline, false, 0, 0, 0};
static void cmd(Controller &c, const char *l, const char *expect) {
    char r[48]; c.on_line(l, r, sizeof r); TEST_ASSERT_EQUAL_STRING(expect, r);
}

static Co2Sample co2(uint16_t p) { return Co2Sample{ModState::Ok, true, p, 20, 50}; }

void test_co2_hysteresis_defaults() {
    Controller c;
    TEST_ASSERT_FALSE(c.step(air(22), co2(1199), 0).fan2);
    TEST_ASSERT_TRUE(c.step(air(22), co2(1200), 1000).fan2);
    TEST_ASSERT_TRUE(c.step(air(22), co2(1001), 2000).fan2);   // dentro de la banda: se mantiene
    TEST_ASSERT_FALSE(c.step(air(22), co2(1000), 3000).fan2);
    TEST_ASSERT_FALSE(c.step(air(22), co2(1100), 4000).fan2);  // dentro de la banda: sigue apagado
}

void test_co2_command_and_validation() {
    Controller c;
    cmd(c, "SET CO2 1000 1200", "rechazo co2");
    cmd(c, "SET CO2 900 900", "rechazo co2");
    cmd(c, "SET CO2 abc", "rechazo co2");
    cmd(c, "SET CO2 1500 1300", "co2 ok");
    TEST_ASSERT_FALSE(c.step(air(22), co2(1400), 0).fan2);
    TEST_ASSERT_TRUE(c.step(air(22), co2(1500), 1000).fan2);
    TEST_ASSERT_TRUE(c.step(air(22), co2(1301), 2000).fan2);
    TEST_ASSERT_FALSE(c.step(air(22), co2(1300), 3000).fan2);
}

void test_co2_fault_and_failsafe_turn_off() {
    Controller c; FakeHal h;
    Outputs o = c.step(air(22), co2(2000), 0); apply(h, o);
    TEST_ASSERT_TRUE(h.fan2);
    o = c.step(air(22), kCo2Off, 1000); apply(h, o);
    TEST_ASSERT_FALSE(h.fan2);
    o = c.step(air(22), co2(2000), 2000); TEST_ASSERT_TRUE(o.fan2);
    o = c.step(kBad, co2(2000), 3000); apply(h, o);
    TEST_ASSERT_EQUAL(NodeRun::FailSafe, o.run);
    TEST_ASSERT_FALSE(h.fan2);
}

void setUp() {}
void tearDown() {}

void test_safe_startup() {
    FakeHal h; h.heater = false; all_off(h);
    TEST_ASSERT_FALSE(h.fan); TEST_ASSERT_FALSE(h.fan2); TEST_ASSERT_FALSE(h.heater);
    Controller c;
    cmd(c, "SET FAN 30 28", "fan ok");
    cmd(c, "SET HEAT 10 12", "heat ok");
    AirSample offline{ModState::Offline, false, 0, 0};
    Outputs o = c.step(offline, kCo2Off, 0);
    TEST_ASSERT_EQUAL(NodeRun::SelfTest, o.run);
    TEST_ASSERT_FALSE(o.fan); TEST_ASSERT_FALSE(o.heater);
    TEST_ASSERT_EQUAL(NodeRun::Run, c.step(air(20), kCo2Ok, 1000).run);
}

void test_no_setpoint_no_action() {
    Controller c;
    Outputs o = c.step(air(60), kCo2Ok, 0);
    TEST_ASSERT_FALSE(o.fan);
    o = c.step(air(-20), kCo2Ok, 1000);
    TEST_ASSERT_FALSE(o.heater);
}

void test_fan_hysteresis() {
    Controller c; cmd(c, "SET FAN 30 28", "fan ok");   // valores de prueba
    TEST_ASSERT_FALSE(c.step(air(29.9f), kCo2Ok, 0).fan);
    TEST_ASSERT_TRUE(c.step(air(30.0f), kCo2Ok, 1000).fan);
    TEST_ASSERT_TRUE(c.step(air(28.1f), kCo2Ok, 2000).fan);
    TEST_ASSERT_FALSE(c.step(air(28.0f), kCo2Ok, 3000).fan);
    TEST_ASSERT_FALSE(c.step(air(29.0f), kCo2Ok, 4000).fan);
    TEST_ASSERT_FALSE(c.step(air(29.0f), kCo2Ok, 4000).fan2);   // extracción queda LOW
}

void test_reject_commands() {
    Controller c;
    cmd(c, "SET FAN 28 30", "rechazo fan");
    cmd(c, "SET HEAT 12 10", "rechazo heat");
    cmd(c, "SET FAN 30 28", "fan ok");
    cmd(c, "SET HEAT 10 28", "rechazo heat");   // se cruza con la banda del ventilador
    cmd(c, "SET HEAT 10 12", "heat ok");
    cmd(c, "SET FAN 15 11", "rechazo fan");
}

void test_heater_requires_fan_lead() {
    Controller c; FakeHal h; cmd(c, "SET HEAT 10 12", "heat ok");
    Outputs o = c.step(air(9), kCo2Ok, 10000);
    apply(h, o);
    TEST_ASSERT_TRUE(o.fan);          // la demanda de calor enciende P0
    TEST_ASSERT_FALSE(o.heater);      // pero el PTC espera kHeatFanLeadMs
    o = c.step(air(9), kCo2Ok, 10000 + kHeatFanLeadMs - 1); apply(h, o);
    TEST_ASSERT_FALSE(o.heater);
    o = c.step(air(9), kCo2Ok, 10000 + kHeatFanLeadMs); apply(h, o);
    TEST_ASSERT_TRUE(o.heater); TEST_ASSERT_TRUE(h.heater);
    TEST_ASSERT_EQUAL(0, h.violations);
}

void test_heater_hysteresis_and_post_run() {
    Controller c; FakeHal h; cmd(c, "SET HEAT 10 12", "heat ok");
    unsigned long t = 0;
    c.step(air(9), kCo2Ok, t);
    t += kHeatFanLeadMs;
    TEST_ASSERT_TRUE(c.step(air(11), kCo2Ok, t).heater);   // dentro de banda: sigue
    t += 1000;
    Outputs o = c.step(air(12), kCo2Ok, t); apply(h, o);
    TEST_ASSERT_FALSE(o.heater);
    TEST_ASSERT_TRUE(o.fan);          // post-ventilación
    o = c.step(air(12), kCo2Ok, t + kHeatFanPostMs - 1);
    TEST_ASSERT_TRUE(o.fan);
    o = c.step(air(12), kCo2Ok, t + kHeatFanPostMs); apply(h, o);
    TEST_ASSERT_FALSE(o.fan); TEST_ASSERT_FALSE(o.heater);
    TEST_ASSERT_EQUAL(0, h.violations);
}

void test_apply_enforces_interlock() {
    FakeHal h; h.heater = false; h.fan = false;
    Outputs bogus{}; bogus.heater = true; bogus.fan = false;   // Outputs inválido armado a mano
    apply(h, bogus);
    TEST_ASSERT_FALSE(h.heater);
    TEST_ASSERT_EQUAL(0, h.violations);
    Outputs on{}; on.fan = true; on.heater = true; apply(h, on);
    Outputs off{}; apply(h, off);     // apagar: PTC antes que el ventilador
    TEST_ASSERT_EQUAL(0, h.violations);
}

void test_sensor_fault_all_off() {
    Controller c; FakeHal h; cmd(c, "SET HEAT 10 12", "heat ok"); cmd(c, "SET FAN 30 28", "fan ok");
    c.step(air(5), kCo2Ok, 0);
    Outputs o = c.step(air(5), kCo2Ok, kHeatFanLeadMs); apply(h, o);
    TEST_ASSERT_TRUE(h.heater);
    o = c.step(kBad, kCo2Ok, kHeatFanLeadMs + 1000); apply(h, o);
    TEST_ASSERT_EQUAL(NodeRun::FailSafe, o.run);
    TEST_ASSERT_EQUAL(NodeHealth::Critico, o.health);
    TEST_ASSERT_FALSE(h.heater); TEST_ASSERT_FALSE(h.fan); TEST_ASSERT_FALSE(h.fan2);
    // al volver, el PTC vuelve a esperar el adelanto del ventilador
    o = c.step(air(5), kCo2Ok, kHeatFanLeadMs + 2000);
    TEST_ASSERT_TRUE(o.fan); TEST_ASSERT_FALSE(o.heater);
    TEST_ASSERT_EQUAL(0, h.violations);
}

void test_co2_fault_only_degrades() {
    Controller c; cmd(c, "SET FAN 30 28", "fan ok");
    Outputs o = c.step(air(31), kCo2Off, 0);
    TEST_ASSERT_EQUAL(NodeHealth::Degradado, o.health);
    TEST_ASSERT_TRUE(o.fan);
}

void test_sht30_decode() {
    uint8_t raw[6] = {0x66, 0x66, 0, 0x80, 0x00, 0};  // ~25 °C, ~50 %HR
    raw[2] = sensirion_crc8(raw, 2); raw[5] = sensirion_crc8(raw + 3, 2);
    AirSample s{};
    TEST_ASSERT_TRUE(sht30_decode(raw, &s));
    TEST_ASSERT_FLOAT_WITHIN(0.05, 25.0, s.temperature_c);
    TEST_ASSERT_FLOAT_WITHIN(0.05, 50.0, s.humidity_pct);
    raw[5] ^= 1;
    TEST_ASSERT_FALSE(sht30_decode(raw, &s));
    const uint8_t beef[2] = {0xBE, 0xEF};
    TEST_ASSERT_EQUAL_HEX8(0x92, sensirion_crc8(beef, 2));  // ejemplo del datasheet Sensirion
}

void test_scd41_decode() {
    uint8_t raw[9] = {0x01, 0xF4, 0, 0x66, 0x66, 0, 0x80, 0x00, 0};  // 500 ppm
    for (int w = 0; w < 3; ++w) raw[3 * w + 2] = sensirion_crc8(raw + 3 * w, 2);
    Co2Sample s{};
    TEST_ASSERT_TRUE(scd41_decode(raw, &s));
    TEST_ASSERT_EQUAL_UINT16(500, s.ppm);
    raw[2] ^= 1;
    TEST_ASSERT_FALSE(scd41_decode(raw, &s));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_safe_startup);
    RUN_TEST(test_no_setpoint_no_action);
    RUN_TEST(test_fan_hysteresis);
    RUN_TEST(test_reject_commands);
    RUN_TEST(test_heater_requires_fan_lead);
    RUN_TEST(test_heater_hysteresis_and_post_run);
    RUN_TEST(test_apply_enforces_interlock);
    RUN_TEST(test_sensor_fault_all_off);
    RUN_TEST(test_co2_fault_only_degrades);
    RUN_TEST(test_sht30_decode);
    RUN_TEST(test_scd41_decode);
    RUN_TEST(test_co2_hysteresis_defaults);
    RUN_TEST(test_co2_command_and_validation);
    RUN_TEST(test_co2_fault_and_failsafe_turn_off);
    return UNITY_END();
}
