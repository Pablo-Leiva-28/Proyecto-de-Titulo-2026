package cl.titulo.bancoacuatico

import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import kotlin.math.abs

data class Evento(
    val epochMs: Long,
    val nodo: String,
    val que: String,
    val valor: String,
)

data class Senal(
    val aguaC: Double?,
    val nivelMm: Double?,
    val turbCuentas: Double?,
    val cycleFault: Boolean,
    val enlaceAmbiental: Boolean,
    val aireC: Double?,
    val consignaAireC: Double,
    val humPct: Double?,
    val co2Ppm: Double?,
)

data class NivelTurbidez(
    val nivel: String,
    val banda: String,
    val rango: String,
)

enum class ClaveAtencion {
    AguaBaja,
    AguaAlta,
    TurbBaja,
    TurbMedia,
    TurbAlta,
    Co2,
    Capsula,
    Humedad,
    SinNivel,
    SinDs18,
    SinEnlace,
    Ciclo,
}

/** Cortes de Gregor. Más cuentas es más limpio.
 *  Más de 2190: agua limpia. 1450 a 2190: turbidez baja.
 *  765 a 1449: moderada (1450 ya es baja). Menos de 765: alta. */
fun nivelTurbidez(cuentas: Double): NivelTurbidez {
    return when {
        cuentas >= TURB_LIMPIA -> NivelTurbidez("Limpia", "limpia", "más de 2190")
        cuentas >= TURB_BAJA -> NivelTurbidez("Baja", "baja", "1450 a 2190")
        cuentas >= TURB_MEDIA -> NivelTurbidez("Moderada", "media", "765 a 1449")
        else -> NivelTurbidez("Alta", "turbia", "menos de 765")
    }
}

/**
 * Devuelve el conjunto que queda activo y los eventos nuevos.
 * Un aviso que sigue igual no genera otro evento.
 * Sin enlace al ambiental se conservan sus avisos: no hay lectura nueva que confirmar.
 */
fun atender(antes: Set<ClaveAtencion>, senal: Senal, epochMs: Long): Pair<Set<ClaveAtencion>, List<Evento>> {
    val ahora = LinkedHashSet<ClaveAtencion>()
    val agua = senal.aguaC
    if (agua == null) {
        ahora.add(ClaveAtencion.SinDs18)
    } else if (agua < AGUA_MIN_C) {
        ahora.add(ClaveAtencion.AguaBaja)
    } else if (agua > AGUA_MAX_C) {
        ahora.add(ClaveAtencion.AguaAlta)
    }
    val turb = senal.turbCuentas
    if (turb != null && turb < TURB_LIMPIA) {
        ahora.add(
            when {
                turb >= TURB_BAJA -> ClaveAtencion.TurbBaja
                turb >= TURB_MEDIA -> ClaveAtencion.TurbMedia
                else -> ClaveAtencion.TurbAlta
            },
        )
    }
    if (senal.nivelMm == null) ahora.add(ClaveAtencion.SinNivel)
    if (senal.cycleFault) ahora.add(ClaveAtencion.Ciclo)
    if (!senal.enlaceAmbiental) {
        ahora.add(ClaveAtencion.SinEnlace)
        antes.filter {
            it == ClaveAtencion.Co2 || it == ClaveAtencion.Capsula || it == ClaveAtencion.Humedad
        }.forEach { ahora.add(it) }
    } else {
        val co2 = senal.co2Ppm
        if (co2 != null && co2 > CO2_TOPE_PPM) ahora.add(ClaveAtencion.Co2)
        val aire = senal.aireC
        if (aire != null && abs(aire - senal.consignaAireC) > BANDA_CAPSULA_C) ahora.add(ClaveAtencion.Capsula)
        val hum = senal.humPct
        if (hum != null && hum < HUM_MIN_PCT) ahora.add(ClaveAtencion.Humedad)
    }
    val nuevos = enumValues<ClaveAtencion>().filter { it in ahora && it !in antes }
    return ahora to nuevos.map { eventoDe(it, senal, epochMs) }
}

fun fechaHoraLocal(epochMs: Long): String {
    return SimpleDateFormat("dd-MM-yyyy HH:mm:ss", Locale.forLanguageTag("es-CL")).format(Date(epochMs))
}

private fun eventoDe(aviso: ClaveAtencion, senal: Senal, epochMs: Long): Evento {
    return when (aviso) {
        ClaveAtencion.AguaBaja -> Evento(epochMs, NODO_ACUATICO, "Agua bajo 24 °C", grados(senal.aguaC))
        ClaveAtencion.AguaAlta -> Evento(epochMs, NODO_ACUATICO, "Agua sobre 26 °C", grados(senal.aguaC))
        ClaveAtencion.TurbBaja -> Evento(epochMs, NODO_ACUATICO, "Turbidez baja", cuentas(senal.turbCuentas))
        ClaveAtencion.TurbMedia -> Evento(epochMs, NODO_ACUATICO, "Turbidez moderada", cuentas(senal.turbCuentas))
        ClaveAtencion.TurbAlta -> Evento(epochMs, NODO_ACUATICO, "Turbidez alta", cuentas(senal.turbCuentas))
        ClaveAtencion.Co2 -> Evento(epochMs, NODO_AMBIENTAL, "CO₂ sobre 1000 ppm", ppm(senal.co2Ppm))
        ClaveAtencion.Capsula -> Evento(
            epochMs,
            NODO_AMBIENTAL,
            "Cápsula fuera de su consigna",
            "${grados(senal.aireC)} · consigna ${grados(senal.consignaAireC)}",
        )
        ClaveAtencion.Humedad -> Evento(epochMs, NODO_AMBIENTAL, "Humedad bajo 40 %", porciento(senal.humPct))
        ClaveAtencion.SinNivel -> Evento(epochMs, NODO_ACUATICO, "Sin nivel", "sin lectura")
        ClaveAtencion.SinDs18 -> Evento(epochMs, NODO_ACUATICO, "Sin DS18", "sin lectura")
        ClaveAtencion.SinEnlace -> Evento(epochMs, NODO_ACUATICO, "Sin enlace al nodo ambiental", "sin enlace")
        ClaveAtencion.Ciclo -> Evento(
            epochMs,
            NODO_ACUATICO,
            "Ciclo de bomba cortado sin llegar a la cota",
            senal.nivelMm?.let { "${entero(it)} mm" } ?: "sin cota",
        )
    }
}

private fun grados(valor: Double?): String {
    return if (valor == null) "sin lectura" else "${decimal(valor)} °C"
}

private fun cuentas(valor: Double?): String {
    return if (valor == null) "sin lectura" else "${entero(valor)} cuentas"
}

private fun ppm(valor: Double?): String {
    return if (valor == null) "sin lectura" else "${entero(valor)} ppm"
}

private fun porciento(valor: Double?): String {
    return if (valor == null) "sin lectura" else "${decimal(valor)} %"
}

private fun decimal(valor: Double): String {
    return String.format(Locale.forLanguageTag("es-CL"), "%.1f", valor)
}

private fun entero(valor: Double): String {
    return String.format(Locale.forLanguageTag("es-CL"), "%.0f", valor)
}

private const val NODO_ACUATICO = "Acuático"
private const val NODO_AMBIENTAL = "Ambiental"
private const val AGUA_MIN_C = 24.0
private const val AGUA_MAX_C = 26.0
private const val TURB_LIMPIA = 2191.0
private const val TURB_BAJA = 1450.0
private const val TURB_MEDIA = 765.0
private const val CO2_TOPE_PPM = 1000.0
private const val HUM_MIN_PCT = 40.0
const val CONSIGNA_AIRE_DEFAULT_C = 27.0

/** La misma banda con la que el nodo evita parpadear el calefactor. No es una cota de especie. */
private const val BANDA_CAPSULA_C = 0.3
