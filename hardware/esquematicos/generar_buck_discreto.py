#!/usr/bin/env python3
"""Un convertidor LM2596-ADJ discreto (V2.2). El otro riel es idéntico con otro divisor."""

from __future__ import annotations

from pathlib import Path

import schemdraw
from schemdraw import elements as elm

OUT = Path(__file__).resolve().parent


def cfg(d: schemdraw.Drawing) -> None:
    elm.style(elm.STYLE_IEC)
    d.config(fontsize=10, lw=1.2, font="sans-serif", color="#111111")


def main() -> None:
    d = schemdraw.Drawing(unit=2.2, inches_per_unit=0.42, show=False)
    cfg(d)
    d.add(elm.Label().at((0, 11.2)).label(
        "Nodo acuático  |  LM2596 discreto (V2.2)  |  un riel; repetir para 5 V",
        fontsize=13,
        halign="left",
    ))
    d.add(elm.Label().at((0, 10.65)).label(
        "TI SNVS124G Fig. 9-13   GND estrella   ON/OFF a GND   FB después del inductor",
        fontsize=9,
        halign="left",
    ))

    ic = d.add(
        elm.Ic(
            pins=[
                elm.IcPin(name="VIN", side="left", pin="1"),
                elm.IcPin(name="ONOFF", side="left", pin="5"),
                elm.IcPin(name="GND", side="bot", pin="3"),
                elm.IcPin(name="SW", side="right", pin="2"),
                elm.IcPin(name="FB", side="right", pin="4"),
            ],
            size=[3.2, 3.4],
        ).at((5.2, 6.2)).label("U2  LM2596T-ADJ\nTO-220", loc="center", fontsize=9)
    )

    d.add(elm.Vdd().at(ic.VIN).label("VCC_12V"))
    d.add(elm.Line().at(ic.VIN).left(0.4))
    nvin = d.add(elm.Dot())
    d.add(elm.Capacitor().at(nvin.center).down().label("Cin\n470 µF/25 V", loc="left"))
    d.add(elm.Ground())
    d.add(elm.Line().at(nvin.center).left(1.1))
    nvin2 = d.add(elm.Dot())
    d.add(elm.Capacitor().down().label("100 nF", loc="left"))
    d.add(elm.Ground())

    d.add(elm.Line().at(ic.ONOFF).left(0.9))
    d.add(elm.Ground().label("ON/OFF=GND", loc="left"))

    d.add(elm.Line().at(ic.GND).down(0.35))
    d.add(elm.Ground())

    d.add(elm.Line().at(ic.SW).right(0.7))
    nsw = d.add(elm.Dot())
    d.add(elm.Schottky().at(nsw.center).down().reverse().label("Dcatch\n1N5822/25", loc="left"))
    d.add(elm.Ground())
    d.add(elm.Inductor().at(nsw.center).right().label("L 33 µH\n≥ 3,5 A", loc="top"))
    nout = d.add(elm.Dot())
    d.add(elm.Label().at((nout.center[0], nout.center[1] + 0.45)).label("VCC_6V (o VCC_5V)"))

    d.add(elm.Capacitor().at(nout.center).down().label("100 nF", loc="right"))
    d.add(elm.Ground())
    d.add(elm.Line().at(nout.center).right(1.2))
    nout2 = d.add(elm.Dot())
    d.add(elm.Capacitor().down().label("Cout\n470 µF/25 V", loc="right"))
    d.add(elm.Ground())

    d.add(elm.Line().at(nout.center).to((nout.center[0], 3.5)))
    d.add(elm.Dot().at((nout.center[0], 3.5)))
    d.add(elm.ResistorIEC().right().label("R16 3,92 kΩ 1 %\n// C10 3,3 nF", loc="bot"))
    nfb = d.add(elm.Dot())
    d.add(elm.ResistorIEC().right().label("R15 1,00 kΩ 1 %", loc="bot"))
    d.add(elm.Ground())
    d.add(elm.Line().at(nfb.center).to(ic.FB))

    d.add(elm.Label().at((0, 0.6)).label(
        "Riel 5 V: mismo dibujo (U3, L3, D9); R18 = 3,09 kΩ; R17 = 1,00 kΩ; C8 220 µF/16 V; C6 220 µF/25 V; C11 4,7 nF.",
        fontsize=9,
        halign="left",
    ))
    d.add(elm.Label().at((0, 0.1)).label(
        "Error típico: FB al pin SW. El tap va DESPUÉS del inductor. Catch D8 ≠ flyback 1N5408 de las bombas.",
        fontsize=9,
        halign="left",
    ))

    png = OUT / "05-lm2596-discreto.png"
    svg = OUT / "05-lm2596-discreto.svg"
    d.save(str(svg))
    d.save(str(png))
    print(png)


if __name__ == "__main__":
    main()
