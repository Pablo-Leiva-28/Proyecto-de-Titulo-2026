#!/usr/bin/env python3
"""Esquemas IEC 60617 del nodo acuático (V2 = baseline Proteus + TECH-001)."""

from __future__ import annotations

from pathlib import Path

import schemdraw
from schemdraw import elements as elm

OUT = Path(__file__).resolve().parent
REV = "V2.1"
FECHA = "2026-08-21"


def cfg(d: schemdraw.Drawing) -> None:
    elm.style(elm.STYLE_IEC)
    d.config(fontsize=10, lw=1.2, font="sans-serif", color="#111111")


def titulo(d: schemdraw.Drawing, x: float, y: float, hoja: str, nombre: str) -> None:
    d.add(elm.Label().at((x, y)).label(
        f"Plataforma modular de recintos  |  Nodo acuático  |  {hoja}",
        fontsize=13,
        halign="left",
    ))
    d.add(elm.Label().at((x, y - 0.55)).label(
        f"{nombre}    IEC 60617    Rev. {REV}    {FECHA}    GND ESTRELLA",
        fontsize=9,
        halign="left",
    ))


def hoja_alimentacion() -> schemdraw.Drawing:
    d = schemdraw.Drawing(unit=2.4, inches_per_unit=0.42, show=False)
    cfg(d)
    titulo(d, 0, 9.2, "Hoja 1/4", "Alimentación 12 V → 6 V / 5 V")

    d.add(elm.Dot().at((0, 5.5)))
    d.add(elm.SourceV().down().reverse().label("12 V DC", loc="left"))
    d.add(elm.Ground())

    d.add(elm.Line().at((0, 5.5)).right(0.8).label("J1 FUENTE", loc="top", ofst=0.15))
    f1 = d.add(elm.FuseIEC().right().label("F1\n5 A T", loc="top"))
    d.add(elm.Schottky().right().label("Drev\nSS54", loc="top"))
    n12 = d.add(elm.Dot())
    d.add(elm.Label().at(n12.center).label("VCC 12 V", loc="top", ofst=0.35))

    d.add(elm.Capacitor().at(n12.center).down().label("C1\n2200 µF/25 V", loc="left"))
    d.add(elm.Ground())

    d.add(elm.Line().at(n12.center).right(1.35))
    n12p = d.add(elm.Dot())
    tvs = d.add(elm.DiodeTVS().down().label("D1\nSMAJ15A", loc="right"))
    d.add(elm.Ground().at(tvs.end))

    d.add(elm.Line().at(n12p.center).right(1.5))
    c2 = d.add(elm.Capacitor().down().label("C2 100 µF", loc="left"))
    d.add(elm.Ground())
    d.add(elm.Line().at(c2.start).right(0.6))
    u6 = d.add(elm.VoltageRegulator().label("LM2\nLM2596\n6 V", loc="center", fontsize=9))
    d.add(elm.Line().at(u6.gnd).down(0.4))
    d.add(elm.Ground())
    d.add(elm.Line().at(u6.out).right(0.5))
    n6 = d.add(elm.Dot())
    d.add(elm.Label().at((n6.center[0], n6.center[1] + 0.45)).label("VCC 6 V"))
    d.add(elm.Capacitor().at(n6.center).down().label("C3\n100 nF", loc="right"))
    d.add(elm.Ground())
    d.add(elm.Line().at(n6.center).right(1.1))
    n6b = d.add(elm.Dot())
    d.add(elm.Capacitor().down().label("C4 100 µF", loc="right"))
    d.add(elm.Ground())
    d.add(elm.Line().at(n6b.center).right(1.1))
    n6c = d.add(elm.Dot())
    d.add(elm.Capacitor().down().label("C5 470 µF", loc="right"))
    d.add(elm.Ground())

    d.add(elm.Line().at(n12.center).to((n12.center[0], 2.2)))
    d.add(elm.Dot().at((n12.center[0], 2.2)))
    d.add(elm.Capacitor().at((n12.center[0] + 2.2, 2.2)).down().label("C6 100 µF", loc="left"))
    d.add(elm.Line().at((n12.center[0], 2.2)).to((n12.center[0] + 2.2, 2.2)))
    d.add(elm.Dot().at((n12.center[0] + 2.2, 2.2)))
    d.add(elm.Ground().at((n12.center[0] + 2.2, 2.2 - 2.4)))
    d.add(elm.Line().at((n12.center[0] + 2.2, 2.2)).right(0.6))
    u5 = d.add(elm.VoltageRegulator().label("LM3\nLM2596\n5 V", loc="center", fontsize=9))
    d.add(elm.Line().at(u5.gnd).down(0.4))
    d.add(elm.Ground())
    d.add(elm.Line().at(u5.out).right(0.5))
    n5 = d.add(elm.Dot())
    d.add(elm.Label().at((n5.center[0], n5.center[1] + 0.45)).label("VCC 5 V"))
    d.add(elm.Capacitor().at(n5.center).down().label("C7 100 nF", loc="right"))
    d.add(elm.Ground())
    d.add(elm.Line().at(n5.center).right(1.1))
    n5b = d.add(elm.Dot())
    d.add(elm.Capacitor().down().label("C8 100 µF", loc="right"))
    d.add(elm.Ground())

    d.add(elm.Label().at((0, 0.15)).label(
        "V2.1: F1 5 A T (inrush; no 10 A ni 3 A); Drev polaridad inversa; "
        "D1 SMAJ15A; C1 25 V. Máx. 2 bombas ON. Prohibido 78xx en riel de bombas.",
        fontsize=8,
        halign="left",
    ))
    return d


def hoja_leyenda() -> schemdraw.Drawing:
    d = schemdraw.Drawing(unit=2.0, inches_per_unit=0.45, show=False)
    cfg(d)
    titulo(d, 0, 8.4, "Simbología", "IEC 60617 — leyenda usada en las hojas 1–4")

    items = [
        ((0.5, 6.6), elm.ResistorIEC(), "Resistencia (rectángulo IEC, no zigzag IEEE)"),
        ((0.5, 5.2), elm.Capacitor(), "Condensador"),
        ((0.5, 3.8), elm.FuseIEC(), "Fusible"),
        ((0.5, 2.4), elm.Schottky(), "Diodo Schottky (polaridad inversa)"),
        ((8.5, 6.6), elm.DiodeTVS(), "TVS (supresor de transitorios)"),
        ((8.5, 5.2), elm.Diode(), "Diodo rectificador (rueda libre)"),
        ((8.5, 3.6), elm.NMos(), "MOSFET canal N (IRLZ44N)"),
        ((8.5, 1.8), elm.Motor(), "Bomba (motor DC)"),
        ((16.5, 6.6), elm.Inductor(), "Válvula (carga inductiva)"),
        ((16.5, 5.2), elm.VoltageRegulator(), "Regulador / módulo buck"),
        ((16.5, 3.4), elm.Ground(), "Tierra / GND ESTRELLA"),
        ((16.5, 2.2), elm.Vdd(), "Alimentación (VCC / 3.3 V)"),
    ]
    for (x, y), symbol, text in items:
        d.add(symbol.at((x, y)))
        d.add(elm.Label().at((x + 2.3, y)).label(text, fontsize=9, halign="left"))

    d.add(elm.Label().at((0.3, 0.35)).label(
        "Cajas con pines = módulos (ESP32, HC-SR04, DS18B20, turbidez). "
        "No es diagrama de bloques: cada componente pasivo está instanciado.",
        fontsize=8,
        halign="left",
    ))
    return d


def canal_actuador(
    d: schemdraw.Drawing,
    x: float,
    y: float,
    *,
    gpio: str,
    qref: str,
    rg: str,
    rpd: str,
    dref: str,
    load: str,
    vcc: str,
    motor: bool,
) -> None:
    d.add(elm.Label().at((x - 0.2, y + 1.35)).label(gpio, fontsize=9, halign="left"))
    r_g = d.add(elm.ResistorIEC().at((x, y)).right().label(f"{rg}\n100 Ω", loc="top", fontsize=8))
    gdot = d.add(elm.Dot().at(r_g.end))
    r_pd = d.add(elm.ResistorIEC().at(gdot.center).down().label(f"{rpd}\n100 kΩ", loc="left", fontsize=8))
    d.add(elm.Ground().at(r_pd.end))

    q = d.add(elm.NMos().anchor("gate").at(gdot.center).label(f"{qref}\nIRLZ44N", loc="right", fontsize=8, ofst=(0.55, 0)))
    d.add(elm.Ground().at(q.source))

    d.add(elm.Line().at(q.drain).up(0.55))
    drain = d.add(elm.Dot())
    fly = d.add(elm.Diode().at(drain.center).up().label(f"{dref}\n1N5408", loc="right", fontsize=8))
    d.add(elm.Dot().at(fly.end))
    d.add(elm.Label().at((fly.end[0] + 0.15, fly.end[1] + 0.35)).label(vcc, fontsize=8, halign="left"))

    if motor:
        load_el = d.add(elm.Motor().at((drain.center[0] - 2.15, drain.center[1])).up().label(load, loc="left", fontsize=8))
    else:
        load_el = d.add(elm.Inductor().at((drain.center[0] - 2.15, drain.center[1])).up().label(load, loc="left", fontsize=8))
    d.add(elm.Line().at(load_el.end).to(fly.end))
    d.add(elm.Line().at(load_el.start).to(drain.center))


def hoja_actuadores() -> schemdraw.Drawing:
    d = schemdraw.Drawing(unit=2.3, inches_per_unit=0.36, show=False)
    cfg(d)
    titulo(d, 0, 8.6, "Hoja 2/4", "Actuadores — low-side MOSFET (IEC)")

    d.add(elm.Label().at((0, 7.7)).label(
        "Q: canal N logic-level    Rg limita Ig del GPIO    Rpd apaga en reset    D: rueda libre (carga inductiva)",
        fontsize=8,
        halign="left",
    ))

    canal_actuador(d, 0.2, 4.8, gpio="GPIO25", qref="Q1", rg="R1", rpd="R2", dref="D2", load="PUMP1", vcc="VCC 6 V", motor=True)
    canal_actuador(d, 8.4, 4.8, gpio="GPIO26", qref="Q2", rg="R3", rpd="R4", dref="D3", load="PUMP2", vcc="VCC 6 V", motor=True)
    canal_actuador(d, 16.6, 4.8, gpio="GPIO27", qref="Q3", rg="R5", rpd="R6", dref="D4", load="PUMP3", vcc="VCC 6 V", motor=True)
    canal_actuador(d, 24.8, 4.8, gpio="GPIO14", qref="Q4", rg="R7", rpd="R8", dref="D5", load="VALVE", vcc="VCC 12 V", motor=False)

    d.add(elm.Label().at((0, 0.2)).label(
        "Topología idéntica al Proteus. Válvula en 12 V; bombas en 6 V. PWM no previsto hasta medir 1N5408 (lento).",
        fontsize=8,
        halign="left",
    ))
    return d


def hoja_sensores() -> schemdraw.Drawing:
    d = schemdraw.Drawing(unit=2.2, inches_per_unit=0.40, show=False)
    cfg(d)
    titulo(d, 0, 10.4, "Hoja 3/4", "Sensores y acondicionamiento")

    us = d.add(elm.Ic(size=[3.2, 2.6], pins=[
        elm.IcPin(name="VCC", side="L", pin="1", slot="1/3"),
        elm.IcPin(name="GND", side="L", pin="4", slot="3/3"),
        elm.IcPin(name="TRIG", side="R", pin="2", slot="1/2"),
        elm.IcPin(name="ECHO", side="R", pin="3", slot="2/2"),
    ]).at((2.2, 7.4)).label("U_US\nHC-SR04", fontsize=9))
    d.add(elm.Vdd().at(us.VCC).label("VCC 5 V", loc="top", fontsize=8))
    d.add(elm.Ground().at(us.GND))
    d.add(elm.Line().at(us.TRIG).right(0.8))
    d.add(elm.Dot().label("GPIO5", loc="right", fontsize=8))

    d.add(elm.Line().at(us.ECHO).right(0.7))
    r9 = d.add(elm.ResistorIEC().right().label("R9 10 kΩ", loc="top", fontsize=8))
    n_echo = d.add(elm.Dot())
    r10 = d.add(elm.ResistorIEC().at(n_echo.center).down().label("R10 20 kΩ", loc="right", fontsize=8))
    d.add(elm.Ground().at(r10.end))
    d.add(elm.Line().at(n_echo.center).right(0.9))
    d.add(elm.Dot().label("GPIO18", loc="right", fontsize=8))
    d.add(elm.Label().at((8.2, 8.55)).label("5 V → 3.33 V  (baseline tenía 20k/10k = 1.67 V)", fontsize=8, halign="left"))

    ds = d.add(elm.Ic(size=[2.8, 2.2], pins=[
        elm.IcPin(name="GND", side="L", pin="1", slot="1/3"),
        elm.IcPin(name="DQ", side="R", pin="2", slot="2/3"),
        elm.IcPin(name="VDD", side="L", pin="3", slot="3/3"),
    ]).at((2.0, 3.3)).label("U_TEMP\nDS18B20", fontsize=9))
    d.add(elm.Ground().at(ds.GND))
    d.add(elm.Vdd().at(ds.VDD).label("3.3 V", loc="left", fontsize=8))
    d.add(elm.Line().at(ds.DQ).right(0.5))
    n_dq = d.add(elm.Dot())
    d.add(elm.ResistorIEC().at(n_dq.center).up().label("R11 4.7 kΩ", loc="right", fontsize=8))
    d.add(elm.Vdd().label("3.3 V", loc="right", fontsize=8))
    d.add(elm.Line().at(n_dq.center).right(1.0))
    d.add(elm.Dot().label("GPIO4", loc="right", fontsize=8))

    turb = d.add(elm.Ic(size=[3.0, 2.2], pins=[
        elm.IcPin(name="VCC", side="L", pin="2", slot="1/3"),
        elm.IcPin(name="GND", side="L", pin="1", slot="3/3"),
        elm.IcPin(name="AOUT", side="R", pin="3", slot="2/3"),
    ]).at((12.2, 7.3)).label("U_TURB\nTurbidez", fontsize=9))
    d.add(elm.Vdd().at(turb.VCC).label("VCC 5 V", loc="top", fontsize=8))
    d.add(elm.Ground().at(turb.GND))
    d.add(elm.Line().at(turb.AOUT).right(0.6))
    ra = d.add(elm.ResistorIEC().right().label("R13 10 kΩ", loc="top", fontsize=8))
    n_t = d.add(elm.Dot())
    d.add(elm.ResistorIEC().at(n_t.center).down().label("R14 15 kΩ", loc="right", fontsize=8))
    d.add(elm.Ground())
    d.add(elm.Line().at(n_t.center).right(0.85))
    n_adc = d.add(elm.Dot())
    d.add(elm.Capacitor().at(n_adc.center).down().label("C9 10 µF", loc="right", fontsize=8))
    d.add(elm.Ground())
    d.add(elm.Line().at(n_adc.center).right(0.9))
    d.add(elm.Dot().label("GPIO36", loc="right", fontsize=8))
    d.add(elm.Label().at((12.0, 4.55)).label("Vmax = 3.00 V; fc ≈ 2.7 Hz  (baseline: 5 V directo + 100 µF)", fontsize=8, halign="left"))

    d.add(elm.Label().at((0, 0.35)).label(
        "HC-SR04 y turbidez a 5 V; DS18B20 a 3.3 V. GPIO36 es ADC de solo entrada.",
        fontsize=8,
        halign="left",
    ))
    return d


def hoja_esp32() -> schemdraw.Drawing:
    d = schemdraw.Drawing(unit=2.2, inches_per_unit=0.40, show=False)
    cfg(d)
    titulo(d, 0, 10.6, "Hoja 4/4", "Controlador ESP32 DevKit — interconexión")

    esp = d.add(elm.Ic(size=[5.4, 7.2], pins=[
        elm.IcPin(name="VIN", side="L", pin="19", slot="1/5"),
        elm.IcPin(name="GND", side="L", pin="14", slot="2/5"),
        elm.IcPin(name="EN", side="L", pin="3", slot="3/5"),
        elm.IcPin(name="3V3", side="L", pin="1", slot="4/5"),
        elm.IcPin(name="GPIO36", side="R", pin="3", slot="1/8"),
        elm.IcPin(name="GPIO25", side="R", pin="9", slot="2/8"),
        elm.IcPin(name="GPIO26", side="R", pin="10", slot="3/8"),
        elm.IcPin(name="GPIO27", side="R", pin="11", slot="4/8"),
        elm.IcPin(name="GPIO14", side="R", pin="12", slot="5/8"),
        elm.IcPin(name="GPIO4", side="R", pin="26", slot="6/8"),
        elm.IcPin(name="GPIO5", side="R", pin="29", slot="7/8"),
        elm.IcPin(name="GPIO18", side="R", pin="30", slot="8/8"),
    ]).at((5.6, 5.2)).label("ESP1\nESP32 DevKit\n3.3 V CMOS", fontsize=10))

    d.add(elm.Vdd().at(esp.VIN).label("VCC 5 V", loc="left"))
    d.add(elm.Ground().at(esp.GND))
    d.add(elm.Line().at(esp.EN).left(0.4))
    d.add(elm.Dot())
    d.add(elm.ResistorIEC().up().label("R_EN 10 kΩ", loc="left", fontsize=8))
    d.add(elm.Vdd().label("3.3 V", loc="left", fontsize=8))
    d.add(elm.Vdd().at(esp["3V3"]).label("3.3 V\n(a DS18B20 / R11)", loc="left", fontsize=8))

    d.add(elm.Line().at(esp.GPIO25).right(1.2).label("→ Q1 PUMP1", loc="right", fontsize=8))
    d.add(elm.Line().at(esp.GPIO26).right(1.2).label("→ Q2 PUMP2", loc="right", fontsize=8))
    d.add(elm.Line().at(esp.GPIO27).right(1.2).label("→ Q3 PUMP3", loc="right", fontsize=8))
    d.add(elm.Line().at(esp.GPIO14).right(1.2).label("→ Q4 VALVE", loc="right", fontsize=8))
    d.add(elm.Line().at(esp.GPIO4).right(1.2).label("↔ DS18B20 DQ", loc="right", fontsize=8))
    d.add(elm.Line().at(esp.GPIO5).right(1.2).label("→ HC-SR04 TRIG", loc="right", fontsize=8))
    d.add(elm.Line().at(esp.GPIO18).right(1.2).label("← divisor Echo", loc="right", fontsize=8))
    d.add(elm.Line().at(esp.GPIO36).right(1.2).label("← ADC turbidez", loc="right", fontsize=8))

    d.add(elm.Label().at((0.2, 0.45)).label(
        "V2.1: VIN=VCC 5 V; pin 5V USB = NC. EN: 10 kΩ solo si el modelo no lo trae. "
        "GPIO5 sin pull-down. BLE/Wi-Fi internos; NFC no dibujado.",
        fontsize=8,
        halign="left",
    ))
    return d


def guardar(d: schemdraw.Drawing, stem: str) -> None:
    svg = OUT / f"{stem}.svg"
    png = OUT / f"{stem}.png"
    d.save(str(svg))
    d.save(str(png))
    print("OK", svg.name, png.name)


def main() -> None:
    guardar(hoja_leyenda(), "00-leyenda-iec")
    guardar(hoja_alimentacion(), "01-alimentacion")
    guardar(hoja_actuadores(), "02-actuadores")
    guardar(hoja_sensores(), "03-sensores")
    guardar(hoja_esp32(), "04-esp32")


if __name__ == "__main__":
    main()
