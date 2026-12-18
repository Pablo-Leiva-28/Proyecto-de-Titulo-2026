#!/usr/bin/env python3
"""Esquemas IEC 60617 del nodo ambiental AMB-V1 (TECH-005). No es el acuático."""

from __future__ import annotations

from pathlib import Path

import schemdraw
from schemdraw import elements as elm

OUT = Path(__file__).resolve().parent
REV = "AMB-V1"
FECHA = "2026-08-24"


def cfg(d: schemdraw.Drawing) -> None:
    elm.style(elm.STYLE_IEC)
    d.config(fontsize=10, lw=1.2, font="sans-serif", color="#111111")


def titulo(d: schemdraw.Drawing, x: float, y: float, hoja: str, nombre: str) -> None:
    d.add(elm.Label().at((x, y)).label(
        f"Plataforma modular de recintos  |  Nodo ambiental  |  {hoja}",
        fontsize=13,
        halign="left",
    ))
    d.add(elm.Label().at((x, y - 0.55)).label(
        f"{nombre}    IEC 60617    Rev. {REV}    {FECHA}    GND ESTRELLA",
        fontsize=9,
        halign="left",
    ))


def hoja_leyenda() -> schemdraw.Drawing:
    d = schemdraw.Drawing(unit=2.0, inches_per_unit=0.45, show=False)
    cfg(d)
    titulo(d, 0, 8.4, "Simbología", "IEC 60617 — leyenda usada en las hojas 1–4")

    items = [
        ((0.5, 6.6), elm.ResistorIEC(), "Resistencia (rectángulo IEC)"),
        ((0.5, 5.2), elm.Capacitor(), "Condensador"),
        ((0.5, 3.8), elm.FuseIEC(), "Fusible"),
        ((0.5, 2.4), elm.Schottky(), "Diodo Schottky (polaridad inversa)"),
        ((8.5, 6.6), elm.DiodeTVS(), "TVS (supresor de transitorios)"),
        ((8.5, 5.2), elm.Diode(), "Diodo rectificador (rueda libre)"),
        ((8.5, 3.6), elm.NMos(), "MOSFET canal N (IRLZ44N)"),
        ((8.5, 1.8), elm.Motor(), "Ventilador 12 V DC"),
        ((16.5, 6.6), elm.VoltageRegulator(), "Buck LM2596 / LDO 3,3 V"),
        ((16.5, 5.2), elm.Ground(), "Tierra / GND ESTRELLA"),
        ((16.5, 3.4), elm.Vdd(), "Alimentación (VCC / 3,3 V)"),
    ]
    for (x, y), symbol, text in items:
        d.add(symbol.at((x, y)))
        d.add(elm.Label().at((x + 2.3, y)).label(text, fontsize=9, halign="left"))

    d.add(elm.Label().at((0.3, 0.35)).label(
        "Cajas con pines = módulos (ESP32, SHT30, SCD41). "
        "No es diagrama de bloques: cada pasivo está instanciado. Baseline acuático intacto.",
        fontsize=8,
        halign="left",
    ))
    return d


def hoja_alimentacion() -> schemdraw.Drawing:
    d = schemdraw.Drawing(unit=2.4, inches_per_unit=0.42, show=False)
    cfg(d)
    titulo(d, 0, 9.4, "Hoja 1/4", "Alimentación 12 V → 5 V → 3,3 V sensores")

    d.add(elm.Dot().at((0, 6.2)))
    d.add(elm.SourceV().down().reverse().label("12 V DC", loc="left"))
    d.add(elm.Ground())

    d.add(elm.Line().at((0, 6.2)).right(0.8).label("J1 FUENTE", loc="top", ofst=0.15))
    d.add(elm.FuseIEC().right().label("F1\n3 A T", loc="top"))
    d.add(elm.Schottky().right().label("Drev\nSS54", loc="top"))
    n12 = d.add(elm.Dot())
    d.add(elm.Label().at(n12.center).label("VCC 12 V", loc="top", ofst=0.35))

    d.add(elm.Capacitor().at(n12.center).down().label("C1\n2200 µF/25 V", loc="left"))
    d.add(elm.Ground())

    d.add(elm.Line().at(n12.center).right(1.35))
    n12p = d.add(elm.Dot())
    tvs = d.add(elm.DiodeTVS().down().label("D1\nSMAJ15A", loc="right"))
    d.add(elm.Ground().at(tvs.end))

    d.add(elm.Line().at(n12p.center).right(1.6))
    d.add(elm.Label().at((n12p.center[0] + 2.4, n12p.center[1] + 0.55)).label(
        "→ FAN / EXT / PTC", fontsize=8,
    ))

    d.add(elm.Line().at(n12.center).to((n12.center[0], 2.5)))
    d.add(elm.Dot().at((n12.center[0], 2.5)))
    d.add(elm.Capacitor().at((n12.center[0] + 2.2, 2.5)).down().label("C6 100 µF/25 V", loc="left"))
    d.add(elm.Line().at((n12.center[0], 2.5)).to((n12.center[0] + 2.2, 2.5)))
    d.add(elm.Dot().at((n12.center[0] + 2.2, 2.5)))
    d.add(elm.Ground().at((n12.center[0] + 2.2, 2.5 - 2.4)))
    d.add(elm.Line().at((n12.center[0] + 2.2, 2.5)).right(0.6))
    u5 = d.add(elm.VoltageRegulator().label("LM3\nLM2596\n5 V", loc="center", fontsize=9))
    d.add(elm.Line().at(u5.gnd).down(0.4))
    d.add(elm.Ground())
    d.add(elm.Line().at(u5.out).right(0.5))
    n5 = d.add(elm.Dot())
    d.add(elm.Label().at((n5.center[0], n5.center[1] + 0.45)).label("VCC 5 V"))
    d.add(elm.Capacitor().at(n5.center).down().label("C7\n100 nF", loc="right"))
    d.add(elm.Ground())
    d.add(elm.Line().at(n5.center).right(1.1))
    n5b = d.add(elm.Dot())
    d.add(elm.Capacitor().down().label("C8 100 µF", loc="right"))
    d.add(elm.Ground())

    d.add(elm.Line().at(n5b.center).right(1.0))
    n5c = d.add(elm.Dot())
    d.add(elm.Line().at(n5c.center).right(0.55))
    u33 = d.add(elm.VoltageRegulator().label("U4\nAMS1117\n3.3 V", loc="center", fontsize=8))
    d.add(elm.Line().at(u33.gnd).down(0.4))
    d.add(elm.Ground())
    d.add(elm.Line().at(u33.out).right(0.45))
    n33 = d.add(elm.Dot())
    d.add(elm.Label().at((n33.center[0], n33.center[1] + 0.45)).label("VCC SENS 3.3 V", fontsize=8))
    d.add(elm.Capacitor().at(n33.center).down().label("C11\n22 µF", loc="right", fontsize=8))
    d.add(elm.Ground())
    d.add(elm.Line().at(n33.center).right(1.05))
    n33b = d.add(elm.Dot())
    d.add(elm.Capacitor().down().label("C12 100 nF", loc="right", fontsize=8))
    d.add(elm.Ground())

    d.add(elm.Label().at((0, 0.15)).label(
        "AMB-V1: F1 3 A T (no 5 A acuático). Sin riel 6 V. U4 LDO dedicado al bus de sensores "
        "(SCD41: 205 mA pico, ripple ≤ 30 mV; no usar 3V3 del DevKit).",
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
) -> None:
    d.add(elm.Label().at((x - 0.2, y + 1.35)).label(gpio, fontsize=9, halign="left"))
    r_g = d.add(elm.ResistorIEC().at((x, y)).right().label(f"{rg}\n100 Ω", loc="top", fontsize=8))
    gdot = d.add(elm.Dot().at(r_g.end))
    r_pd = d.add(elm.ResistorIEC().at(gdot.center).down().label(f"{rpd}\n100 kΩ", loc="left", fontsize=8))
    d.add(elm.Ground().at(r_pd.end))

    q = d.add(elm.NMos().anchor("gate").at(gdot.center).label(
        f"{qref}\nIRLZ44N", loc="right", fontsize=8, ofst=(0.55, 0),
    ))
    d.add(elm.Ground().at(q.source))

    d.add(elm.Line().at(q.drain).up(0.55))
    drain = d.add(elm.Dot())
    fly = d.add(elm.Diode().at(drain.center).up().label(f"{dref}\n1N5408", loc="right", fontsize=8))
    d.add(elm.Dot().at(fly.end))
    d.add(elm.Label().at((fly.end[0] + 0.15, fly.end[1] + 0.35)).label("VCC 12 V", fontsize=8, halign="left"))

    load_el = d.add(elm.Motor().at((drain.center[0] - 2.15, drain.center[1])).up().label(
        load, loc="left", fontsize=8,
    ))
    d.add(elm.Line().at(load_el.end).to(fly.end))
    d.add(elm.Line().at(load_el.start).to(drain.center))


def hoja_actuadores() -> schemdraw.Drawing:
    d = schemdraw.Drawing(unit=2.3, inches_per_unit=0.38, show=False)
    cfg(d)
    titulo(d, 0, 8.6, "Hoja 2/4", "Actuadores 12 V — low-side MOSFET (IEC)")

    d.add(elm.Label().at((0, 7.7)).label(
        "Misma topología que PUMP/VALVE acuático. Riel 12 V. Máx. 2 ON. Sin PWM (1N5408 lento).",
        fontsize=8,
        halign="left",
    ))

    canal_actuador(
        d, 0.2, 4.8,
        gpio="GPIO25 (propuesto)", qref="Q1", rg="R1", rpd="R2", dref="D2", load="FAN1 vent.",
    )
    canal_actuador(
        d, 10.2, 4.8,
        gpio="GPIO26 (propuesto)", qref="Q2", rg="R3", rpd="R4", dref="D3", load="FAN2 extr.",
    )
    canal_actuador(
        d, 20.2, 4.8,
        gpio="GPIO27 (propuesto)", qref="Q3", rg="R5", rpd="R6", dref="D4", load="HEAT PTC P2",
    )

    d.add(elm.Label().at((0, 0.25)).label(
        "GPIO PENDIENTE_VERIFICACION hasta silkscreen del DevKit. Q3 no se monta si no hay PTC. "
        "I ventilador diseño ≤ 0,50 A/ud (etiqueta al comprar).",
        fontsize=8,
        halign="left",
    ))
    return d


def hoja_sensores() -> schemdraw.Drawing:
    d = schemdraw.Drawing(unit=2.2, inches_per_unit=0.38, show=False)
    cfg(d)
    titulo(d, 0, 10.8, "Hoja 3/4", "Bus I²C 3,3 V — SHT30 + SCD41 (+ P2)")

    d.add(elm.Label().at((0.2, 9.85)).label(
        "Un solo bus. Pull-ups Rpu 4,7 kΩ a VCC_SENS_3V3 (nunca a 5 V). GPIO21/22 = propuesta.",
        fontsize=8,
        halign="left",
    ))

    n_sda = d.add(elm.Dot().at((10.8, 9.15)))
    d.add(elm.Label().at((11.15, 9.15)).label("SDA", loc="right", fontsize=8))
    d.add(elm.ResistorIEC().at(n_sda.center).up().label("Rpu1 4.7 kΩ", loc="left", fontsize=8))
    d.add(elm.Vdd().label("3.3 V SENS", loc="right", fontsize=8))
    n_scl = d.add(elm.Dot().at((13.4, 9.15)))
    d.add(elm.Label().at((13.75, 9.15)).label("SCL", loc="right", fontsize=8))
    d.add(elm.ResistorIEC().at(n_scl.center).up().label("Rpu2 4.7 kΩ", loc="right", fontsize=8))
    d.add(elm.Vdd().label("3.3 V SENS", loc="right", fontsize=8))
    d.add(elm.Line().at(n_sda.center).to(n_scl.center))

    sht = d.add(elm.Ic(size=[3.3, 2.7], pins=[
        elm.IcPin(name="VDD", side="L", pin="5", slot="1/3"),
        elm.IcPin(name="VSS", side="L", pin="8", slot="2/3"),
        elm.IcPin(name="ADDR", side="L", pin="2", slot="3/3"),
        elm.IcPin(name="SDA", side="R", pin="1", slot="1/2"),
        elm.IcPin(name="SCL", side="R", pin="4", slot="2/2"),
    ]).at((2.4, 6.2)).label("U_SHT\nSHT30  0x44", fontsize=9))
    d.add(elm.Vdd().at(sht.VDD).label("3.3 V", loc="left", fontsize=8))
    d.add(elm.Ground().at(sht.VSS))
    d.add(elm.Ground().at(sht.ADDR))
    d.add(elm.Label().at((0.05, 4.85)).label("ADDR=GND · C15 100 nF en VDD", fontsize=7, halign="left"))
    d.add(elm.Line().at(sht.SDA).right(0.55))
    d.add(elm.Dot().label("SDA", loc="right", fontsize=8))
    d.add(elm.Line().at(sht.SCL).right(0.55))
    d.add(elm.Dot().label("SCL", loc="right", fontsize=8))

    scd = d.add(elm.Ic(size=[3.5, 2.7], pins=[
        elm.IcPin(name="VDD", side="L", pin="", slot="1/3"),
        elm.IcPin(name="VDDH", side="L", pin="", slot="2/3"),
        elm.IcPin(name="GND", side="L", pin="", slot="3/3"),
        elm.IcPin(name="SDA", side="R", pin="", slot="1/2"),
        elm.IcPin(name="SCL", side="R", pin="", slot="2/2"),
    ]).at((11.6, 6.2)).label("U_SCD\nSCD41  0x62", fontsize=9))
    d.add(elm.Vdd().at(scd.VDD).label("3.3 V", loc="left", fontsize=8))
    d.add(elm.Vdd().at(scd.VDDH).label("=VDD", loc="left", fontsize=7))
    d.add(elm.Ground().at(scd.GND))
    d.add(elm.Label().at((9.3, 4.85)).label("C13 10 µF + C14 100 nF en VDD", fontsize=7, halign="left"))
    d.add(elm.Line().at(scd.SDA).right(0.55))
    d.add(elm.Dot().label("SDA", loc="right", fontsize=8))
    d.add(elm.Line().at(scd.SCL).right(0.55))
    d.add(elm.Dot().label("SCL", loc="right", fontsize=8))

    bme = d.add(elm.Ic(size=[3.1, 2.3], pins=[
        elm.IcPin(name="VDD", side="L", pin="", slot="1/3"),
        elm.IcPin(name="GND", side="L", pin="", slot="2/3"),
        elm.IcPin(name="SDO", side="L", pin="", slot="3/3"),
        elm.IcPin(name="SDA", side="R", pin="", slot="1/2"),
        elm.IcPin(name="SCL", side="R", pin="", slot="2/2"),
    ]).at((2.3, 1.85)).label("U_BME P2\nBME680  0x76", fontsize=8))
    d.add(elm.Vdd().at(bme.VDD).label("3.3 V", loc="left", fontsize=7))
    d.add(elm.Ground().at(bme.GND))
    d.add(elm.Ground().at(bme.SDO))
    d.add(elm.Line().at(bme.SDA).right(0.5))
    d.add(elm.Dot().label("SDA", loc="right", fontsize=8))
    d.add(elm.Line().at(bme.SCL).right(0.5))
    d.add(elm.Dot().label("SCL", loc="right", fontsize=8))

    bh = d.add(elm.Ic(size=[3.1, 2.3], pins=[
        elm.IcPin(name="VCC", side="L", pin="", slot="1/3"),
        elm.IcPin(name="GND", side="L", pin="", slot="2/3"),
        elm.IcPin(name="ADDR", side="L", pin="", slot="3/3"),
        elm.IcPin(name="SDA", side="R", pin="", slot="1/2"),
        elm.IcPin(name="SCL", side="R", pin="", slot="2/2"),
    ]).at((11.5, 1.85)).label("U_BH P2\nBH1750  0x23", fontsize=8))
    d.add(elm.Vdd().at(bh.VCC).label("3.3 V", loc="left", fontsize=7))
    d.add(elm.Ground().at(bh.GND))
    d.add(elm.Ground().at(bh.ADDR))
    d.add(elm.Line().at(bh.SDA).right(0.5))
    d.add(elm.Dot().label("SDA", loc="right", fontsize=8))
    d.add(elm.Line().at(bh.SCL).right(0.5))
    d.add(elm.Dot().label("SCL", loc="right", fontsize=8))

    d.add(elm.Label().at((0.2, -0.05)).label(
        "BME280 plan B: sustituye SHT30, no convive con BME680 (ambos 0x76/0x77). "
        "P2 DNP si no hay presupuesto. nRST SHT30: flotar. VDD máx. BME/BH = 3,6 V.",
        fontsize=8,
        halign="left",
    ))
    return d


def hoja_esp32() -> schemdraw.Drawing:
    d = schemdraw.Drawing(unit=2.2, inches_per_unit=0.40, show=False)
    cfg(d)
    titulo(d, 0, 10.6, "Hoja 4/4", "Controlador ESP32 DevKit — interconexión")

    esp = d.add(elm.Ic(size=[5.6, 7.0], pins=[
        elm.IcPin(name="VIN", side="L", pin="", slot="1/5"),
        elm.IcPin(name="GND", side="L", pin="", slot="2/5"),
        elm.IcPin(name="EN", side="L", pin="", slot="3/5"),
        elm.IcPin(name="3V3", side="L", pin="", slot="4/5"),
        elm.IcPin(name="5Vusb", side="L", pin="", slot="5/5"),
        elm.IcPin(name="GPIO21", side="R", pin="", slot="1/6"),
        elm.IcPin(name="GPIO22", side="R", pin="", slot="2/6"),
        elm.IcPin(name="GPIO25", side="R", pin="", slot="3/6"),
        elm.IcPin(name="GPIO26", side="R", pin="", slot="4/6"),
        elm.IcPin(name="GPIO27", side="R", pin="", slot="5/6"),
        elm.IcPin(name="GPIO14", side="R", pin="", slot="6/6"),
    ]).at((5.8, 5.2)).label("ESP1\nESP32 DevKit\n3.3 V CMOS", fontsize=10))

    d.add(elm.Vdd().at(esp.VIN).label("VCC 5 V", loc="left"))
    d.add(elm.Ground().at(esp.GND))
    d.add(elm.Line().at(esp.EN).left(0.4))
    d.add(elm.Dot())
    d.add(elm.ResistorIEC().up().label("R_EN 10 kΩ", loc="left", fontsize=8))
    d.add(elm.Vdd().label("3.3 V MCU", loc="left", fontsize=8))
    d.add(elm.Label().at(esp["3V3"]).label("  3V3 MCU\n  NO sensores", loc="left", fontsize=8, ofst=(-2.6, 0)))
    d.add(elm.Label().at(esp["5Vusb"]).label("  NC (USB)", loc="left", fontsize=8, ofst=(-2.15, 0)))

    d.add(elm.Line().at(esp.GPIO21).right(1.15).label("↔ SDA I²C", loc="right", fontsize=8))
    d.add(elm.Line().at(esp.GPIO22).right(1.15).label("↔ SCL I²C", loc="right", fontsize=8))
    d.add(elm.Line().at(esp.GPIO25).right(1.15).label("→ Q1 FAN1", loc="right", fontsize=8))
    d.add(elm.Line().at(esp.GPIO26).right(1.15).label("→ Q2 FAN2", loc="right", fontsize=8))
    d.add(elm.Line().at(esp.GPIO27).right(1.15).label("→ Q3 HEAT", loc="right", fontsize=8))
    d.add(elm.Line().at(esp.GPIO14).right(1.15).label("spare", loc="right", fontsize=8))

    d.add(elm.Label().at((0.2, 0.4)).label(
        "AMB-V1: VIN=VCC 5 V; pin 5V USB = NC. Sensores en U4, no en 3V3 del DevKit. "
        "GPIO 21/22/25/26/27 = propuesta (PENDIENTE_VERIFICACION). NFC no dibujado.",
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
