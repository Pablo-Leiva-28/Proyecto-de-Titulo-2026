#include <unity.h>
#include <string.h>
#include "aqua_hal.h"
#include "aqua_logic.h"

using namespace aqua;

struct FakeHal : Hal {
    bool st[4] = {true, true, true, true};   // arranca en "basura" para probar all_off
    void write(Act a, bool on) override { st[static_cast<int>(a)] = on; }
};

static unsigned long g_now = 0;
static Inputs ok_in(int mm, float tc = 20.0f, int adc = 3700) {
    Inputs in{};
    in.level_valid = true; in.level_state = ModState::Ok; in.level_mm = mm;
    in.temp_valid = true; in.temp_state = ModState::Ok; in.temp_c = tc;
    in.turb_counts = adc; in.turb_state = ModState::Ok; in.now_ms = g_now;
    return in;
}
static void cmd(Controller &c, const char *l, const char *expect = nullptr) {
    char r[48]; c.on_line(l, r, sizeof r);
    if (expect) TEST_ASSERT_EQUAL_STRING(expect, r);
}
static void feed_frame(A02Parser &p, int mm, unsigned long t, bool bad_sum = false) {
    uint8_t h = mm >> 8, l = mm & 0xFF, s = (0xFF + h + l) & 0xFF;
    if (bad_sum) s ^= 1;
    p.feed(0xFF, t); p.feed(h, t); p.feed(l, t); p.feed(s, t);
}

void setUp() {}
void tearDown() {}

void test_safe_startup_all_off() {
    FakeHal hal; all_off(hal);
    for (bool b : hal.st) TEST_ASSERT_FALSE(b);
    Controller c;
    cmd(c, "PUMP 1 1"); cmd(c, "VALVE 1");
    Inputs in{}; in.turb_counts = 3700;   // sin lecturas: OFFLINE
    in.level_state = ModState::Offline; in.temp_state = ModState::Offline;
    Outputs o = c.step(in);
    TEST_ASSERT_EQUAL(NodeRun::SelfTest, o.run);
    TEST_ASSERT_FALSE(o.pump[0]); TEST_ASSERT_FALSE(o.valve);
    o = c.step(ok_in(500));          // primera lectura válida: recién ahí obedece
    TEST_ASSERT_EQUAL(NodeRun::Run, o.run);
    TEST_ASSERT_TRUE(o.pump[0]); TEST_ASSERT_TRUE(o.valve);
}

void test_no_default_setpoint() {
    Controller c; cmd(c, "ROLE FILL 2");
    Outputs o = c.step(ok_in(9000));
    TEST_ASSERT_FALSE(o.pump[1]);    // sin SET LEVEL no llena
}

void test_level_hysteresis() {
    Controller c;
    cmd(c, "ROLE FILL 1", "role ok");
    cmd(c, "SET LEVEL 300 100", "level ok");   // valores de prueba, no consignas reales
    TEST_ASSERT_FALSE(c.step(ok_in(299)).pump[0]);
    TEST_ASSERT_TRUE(c.step(ok_in(300)).pump[0]);
    TEST_ASSERT_TRUE(c.step(ok_in(200)).pump[0]);   // dentro de la banda: mantiene
    TEST_ASSERT_TRUE(c.step(ok_in(101)).pump[0]);
    TEST_ASSERT_FALSE(c.step(ok_in(100)).pump[0]);
    TEST_ASSERT_FALSE(c.step(ok_in(250)).pump[0]);  // banda: sigue apagada
}

void test_reject_bad_commands() {
    Controller c;
    cmd(c, "SET LEVEL 100 300", "rechazo level");
    cmd(c, "SET LEVEL 300 0", "rechazo level");
    cmd(c, "ROLE FILL 4", "rechazo role");
    cmd(c, "PUMP 1 2", "rechazo pump");
    cmd(c, "VALVE x", "rechazo valve");
}

void test_manual_single_pump() {
    Controller c;
    cmd(c, "PUMP 1 1", "pump ok");
    cmd(c, "PUMP 2 1", "rechazo pump ocupado");
    Outputs o = c.step(ok_in(500));
    TEST_ASSERT_TRUE(o.pump[0]); TEST_ASSERT_FALSE(o.pump[1]); TEST_ASSERT_FALSE(o.pump[2]);
}

static int count_on(const Outputs &o) { int n = 0; for (bool p : o.pump) n += p; return n; }
/* Planta simple: nivel (mm, mayor = menos agua) con la bomba activa. */
struct Sim {
    Controller c; int mm = 80; int adc = 3700; int max_on = 0;
    Outputs run(unsigned long ms, int dmm_drain = 5, int dmm_fill = 5) {
        Outputs o{};
        for (unsigned long t = 0; t < ms; t += 1000) {
            g_now += 1000;
            o = c.step(ok_in(mm, 20.0f, adc));
            if (count_on(o) > max_on) max_on = count_on(o);
            if (o.pump[c.drain_pump()]) mm += dmm_drain;
            if (o.pump[c.fill_pump()]) mm -= dmm_fill;
            if (mm < 40) mm = 40;
        }
        return o;
    }
    Sim() { g_now = 0; cmd(c, "SET LEVEL 150 60"); cmd(c, "SET FILTER 60"); cmd(c, "SET DRAIN 400 300"); }
};

void test_mild_filter_only() {
    Sim s; s.adc = 2500;                      // leve
    Outputs o = s.run(5000);
    TEST_ASSERT_EQUAL(Cycle::Idle, o.cycle);  // aún sin persistencia
    o = s.run(7000);
    TEST_ASSERT_EQUAL(Cycle::Filtering, o.cycle);
    TEST_ASSERT_TRUE(o.pump[1]); TEST_ASSERT_FALSE(o.pump[0]); TEST_ASSERT_FALSE(o.pump[2]);
    s.adc = 3700;                             // se aclara a mitad: el ciclo NO se corta
    o = s.run(30000);
    TEST_ASSERT_EQUAL(Cycle::Filtering, o.cycle);
    o = s.run(40000);
    TEST_ASSERT_EQUAL(Cycle::Idle, o.cycle);
    TEST_ASSERT_EQUAL(0, count_on(o));
    TEST_ASSERT_EQUAL(1, s.max_on);
}

void test_high_drain_then_refill() {
    Sim s; s.adc = 1500;
    Outputs o = s.run(12000);
    TEST_ASSERT_EQUAL(Cycle::Draining, o.cycle);
    TEST_ASSERT_TRUE(o.pump[2]);
    s.adc = 3700;                             // se aclara: vaciado sigue hasta vacío
    bool saw_refill = false; int prev_mm = 0;
    for (int i = 0; i < 300 && o.cycle != Cycle::Idle; ++i) {
        o = s.run(1000);
        if (o.cycle == Cycle::Refilling) { saw_refill = true; TEST_ASSERT_TRUE(o.pump[0]); TEST_ASSERT_TRUE(prev_mm >= 395); }
        if (o.cycle == Cycle::Draining) prev_mm = s.mm;
    }
    TEST_ASSERT_TRUE(saw_refill);
    TEST_ASSERT_EQUAL(Cycle::Idle, o.cycle);
    TEST_ASSERT_TRUE(s.mm <= 60);
    TEST_ASSERT_EQUAL(1, s.max_on);
}

void test_filter_then_still_high_drains() {
    Sim s; s.adc = 2500;
    s.run(12000);
    TEST_ASSERT_EQUAL(Cycle::Filtering, s.c.cycle());
    s.adc = 1500;                             // empeora a mitad: igual termina el filtro
    Outputs o = s.run(30000);
    TEST_ASSERT_EQUAL(Cycle::Filtering, o.cycle);
    o = s.run(35000);
    TEST_ASSERT_EQUAL(Cycle::Draining, o.cycle);
    TEST_ASSERT_EQUAL(1, s.max_on);
}

void test_drain_timeout() {
    Sim s; s.adc = 1500;
    Outputs o = s.run(400000, 0, 5);          // bomba de vaciado no baja el nivel
    TEST_ASSERT_TRUE(o.cycle_fault);
    TEST_ASSERT_EQUAL(NodeRun::FailSafe, o.run);
    TEST_ASSERT_EQUAL(0, count_on(o));
    cmd(s.c, "CLEAR", "clear ok");
    s.adc = 3700;
    o = s.run(2000);
    TEST_ASSERT_EQUAL(NodeRun::Run, o.run);
}

void test_fault_aborts_cycle() {
    Sim s; s.adc = 1500;
    s.run(15000);
    TEST_ASSERT_EQUAL(Cycle::Draining, s.c.cycle());
    Inputs bad = ok_in(s.mm, 20.0f, 1500); bad.level_valid = false; bad.level_state = ModState::Error;
    Outputs o = s.c.step(bad);
    TEST_ASSERT_EQUAL(NodeRun::FailSafe, o.run);
    TEST_ASSERT_EQUAL(Cycle::Idle, o.cycle);
    TEST_ASSERT_EQUAL(0, count_on(o));
}

void test_turb_invalid_no_cycle() {
    Sim s; s.adc = 0;
    Outputs o = s.run(30000);
    TEST_ASSERT_EQUAL(Cycle::Idle, o.cycle);
    TEST_ASSERT_EQUAL(NodeHealth::Degradado, o.health);
}

void test_manual_rejected_during_cycle() {
    Sim s; s.adc = 2500; s.run(12000);
    char r[48]; s.c.on_line("PUMP 1 1", r, sizeof r);
    TEST_ASSERT_EQUAL_STRING("rechazo pump ocupado", r);
}

void test_roles_distinct_and_cmds() {
    Controller c;
    cmd(c, "ROLE DRAIN 1", "role ok");
    TEST_ASSERT_EQUAL(0, c.drain_pump()); TEST_ASSERT_EQUAL(2, c.fill_pump()); TEST_ASSERT_EQUAL(1, c.filter_pump());
    cmd(c, "SET TURB 2000 3000", "rechazo turb");
    cmd(c, "SET TURB 3100 2100", "turb ok");
    cmd(c, "SET LEVEL 150 60", "level ok");
    cmd(c, "SET DRAIN 100", "rechazo drain");   // debe ser > inicio de llenado
    cmd(c, "SET DRAIN 450 900", "drain ok");
    cmd(c, "SET FILTER 0", "rechazo filter");
}

void test_blind_zone_invalid() {
    A02Parser p; feed_frame(p, 0, 10);
    TEST_ASSERT_FALSE(p.valid()); TEST_ASSERT_EQUAL(ModState::Error, p.state());
    feed_frame(p, 29, 20); TEST_ASSERT_FALSE(p.valid());
    feed_frame(p, 30, 30); TEST_ASSERT_TRUE(p.valid());
}

void test_sensor_fault_failsafe() {
    Controller c; cmd(c, "VALVE 1");
    cmd(c, "ROLE FILL 2"); cmd(c, "SET LEVEL 300 100");
    TEST_ASSERT_TRUE(c.step(ok_in(400)).pump[1]);
    Inputs bad = ok_in(400); bad.temp_valid = false; bad.temp_state = ModState::Error;
    Outputs o = c.step(bad);
    TEST_ASSERT_EQUAL(NodeRun::FailSafe, o.run);
    TEST_ASSERT_EQUAL(NodeHealth::Critico, o.health);
    for (bool p : o.pump) TEST_ASSERT_FALSE(p);
    TEST_ASSERT_FALSE(o.valve);
    // al volver, el llenado se reevalúa desde cero (no se "recuerda")
    o = c.step(ok_in(200));
    TEST_ASSERT_FALSE(o.pump[1]);
}

void test_turbidity_degraded() {
    Controller c; Inputs in = ok_in(500); in.turb_state = ModState::Error;
    TEST_ASSERT_EQUAL(NodeHealth::Degradado, c.step(in).health);
}

void test_a02_parser_and_timeout() {
    A02Parser p;
    p.age(0);
    TEST_ASSERT_FALSE(p.valid()); TEST_ASSERT_EQUAL(ModState::Offline, p.state());
    p.feed(0x12, 0);                 // basura antes del encabezado
    feed_frame(p, 1234, 100);
    TEST_ASSERT_TRUE(p.valid()); TEST_ASSERT_EQUAL(1234, p.mm());
    feed_frame(p, 999, 200, true);   // checksum malo: se ignora
    TEST_ASSERT_EQUAL(1234, p.mm());
    p.age(100 + kLevelTimeoutMs);    // justo en el límite: aún válido
    TEST_ASSERT_TRUE(p.valid());
    p.age(101 + kLevelTimeoutMs);
    TEST_ASSERT_FALSE(p.valid()); TEST_ASSERT_EQUAL(ModState::Error, p.state());
}

void test_ds18_decode() {
    // 25.0625 °C = 0x0191 (ejemplo del datasheet DS18B20)
    uint8_t pad[9] = {0x91, 0x01, 0x4B, 0x46, 0x7F, 0xFF, 0x0F, 0x10, 0};
    pad[8] = dallas_crc(pad, 8);
    float c = 0;
    TEST_ASSERT_TRUE(ds18_decode(pad, &c));
    TEST_ASSERT_FLOAT_WITHIN(0.001, 25.0625, c);
    pad[8] ^= 0xFF;
    TEST_ASSERT_FALSE(ds18_decode(pad, &c));
    uint8_t zeros[9] = {0};   // bus en 0: CRC 0 coincide -> 0 °C. Igual que el original.
    TEST_ASSERT_TRUE(ds18_decode(zeros, &c));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_safe_startup_all_off);
    RUN_TEST(test_no_default_setpoint);
    RUN_TEST(test_level_hysteresis);
    RUN_TEST(test_reject_bad_commands);
    RUN_TEST(test_manual_single_pump);
    RUN_TEST(test_mild_filter_only);
    RUN_TEST(test_high_drain_then_refill);
    RUN_TEST(test_filter_then_still_high_drains);
    RUN_TEST(test_drain_timeout);
    RUN_TEST(test_fault_aborts_cycle);
    RUN_TEST(test_turb_invalid_no_cycle);
    RUN_TEST(test_manual_rejected_during_cycle);
    RUN_TEST(test_roles_distinct_and_cmds);
    RUN_TEST(test_blind_zone_invalid);
    RUN_TEST(test_sensor_fault_failsafe);
    RUN_TEST(test_turbidity_degraded);
    RUN_TEST(test_a02_parser_and_timeout);
    RUN_TEST(test_ds18_decode);
    return UNITY_END();
}
