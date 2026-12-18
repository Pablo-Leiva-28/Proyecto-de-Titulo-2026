package cl.titulo.bancoacuatico

import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.util.TimeZone

const val CONSIGNA_AIRE_DEFAULT_C = 27.0

data class Evento(
    val epochMs: Long,
    val nodo: String,
    val que: String,
    val valor: String,
) {
    fun aJson(): String {
        return org.json.JSONObject()
            .put("epochMs", epochMs)
            .put("nodo", nodo)
            .put("que", que)
            .put("valor", valor)
            .toString()
    }

    companion object {
        fun desdeJson(linea: String): Evento? {
            if (linea.isBlank()) return null
            return try {
                val o = org.json.JSONObject(linea)
                Evento(
                    epochMs = o.getLong("epochMs"),
                    nodo = o.optString("nodo"),
                    que = o.optString("que"),
                    valor = o.optString("valor"),
                )
            } catch (_: Exception) {
                null
            }
        }
    }
}

data class Senal(
    val aguaC: Double?,
    val nivelMm: Double?,
    val turbCuentas: Double?,
    val cycleFault: Boolean,
    val enlaceAmbiental: Boolean,
    val aireC: Double?,
    val consignaAireC: Double?,
    val humPct: Double?,
    val co2Ppm: Double?,
)

data class Avisos(
    val estados: Map<String, Boolean> = emptyMap(),
    val rachas: Map<String, Int> = emptyMap(),
)

private const val RACHA_CAMBIO = 2

fun fechaHoraLocal(epochMs: Long): String {
    val fmt = SimpleDateFormat("dd-MM-yyyy HH:mm:ss", Locale("es", "CL"))
    fmt.timeZone = TimeZone.getDefault()
    return fmt.format(Date(epochMs))
}

fun atender(avisos: Avisos, senal: Senal, epochMs: Long): Pair<Avisos, List<Evento>> {
    val estados = avisos.estados.toMutableMap()
    val rachas = avisos.rachas.toMutableMap()
    val eventos = mutableListOf<Evento>()

    fun marcar(clave: String, activo: Boolean, nodo: String, entra: String, sale: String, valor: String) {
        val antes = estados[clave] ?: false
        if (activo == antes) {
            rachas[clave] = 0
            return
        }
        val n = (rachas[clave] ?: 0) + 1
        if (n < RACHA_CAMBIO) {
            rachas[clave] = n
            return
        }
        rachas[clave] = 0
        estados[clave] = activo
        eventos += Evento(epochMs, nodo, if (activo) entra else sale, valor)
    }

    if (senal.aguaC != null) {
        marcar(
            "agua_fria", senal.aguaC < 24.0, "Nodo acuático",
            "Agua fría", "Agua sobre 24 °C", String.format(Locale.US, "%.1f °C", senal.aguaC),
        )
        marcar(
            "agua_caliente", senal.aguaC > 26.0, "Nodo acuático",
            "Agua caliente", "Agua bajo 26 °C", String.format(Locale.US, "%.1f °C", senal.aguaC),
        )
    }
    if (senal.nivelMm != null) {
        marcar(
            "nivel_bajo", senal.nivelMm >= 130.0, "Nodo acuático",
            "Estanque vacío", "Nivel recuperado", String.format(Locale.US, "%.0f mm", senal.nivelMm),
        )
    }
    if (senal.turbCuentas != null) {
        val cuentas = senal.turbCuentas
        marcar(
            "turb_media", cuentas >= 765.0 && cuentas < 1415.0, "Nodo acuático",
            "Turbidez media", "Turbidez ya no está en media", String.format(Locale.US, "%.0f cuentas", cuentas),
        )
        marcar(
            "turb_alta", cuentas < 765.0, "Nodo acuático",
            "Turbidez alta", "Turbidez ya no está alta", String.format(Locale.US, "%.0f cuentas", cuentas),
        )
    }
    marcar(
        "ciclo_falla", senal.cycleFault, "Nodo acuático",
        "Falla de ciclo", "Ciclo recuperado", if (senal.cycleFault) "falla" else "ok",
    )
    marcar(
        "amb_enlace", !senal.enlaceAmbiental, "Nodo ambiental",
        "Sin enlace con el ambiental", "Enlace del ambiental recuperado",
        if (senal.enlaceAmbiental) "ok" else "sin_enlace",
    )
    if (senal.enlaceAmbiental) {
        if (senal.co2Ppm != null) {
            marcar(
                "co2_alto", senal.co2Ppm > 1000.0, "Nodo ambiental",
                "CO₂ alto", "CO₂ normal", String.format(Locale.US, "%.0f ppm", senal.co2Ppm),
            )
        }
        if (senal.humPct != null) {
            marcar(
                "hum_baja", senal.humPct < 40.0, "Nodo ambiental",
                "Humedad baja", "Humedad sobre 40 %", String.format(Locale.US, "%.0f %%", senal.humPct),
            )
        }
        if (senal.aireC != null && senal.consignaAireC != null) {
            val desvio = kotlin.math.abs(senal.aireC - senal.consignaAireC) > 0.3
            marcar(
                "aire_fuera", desvio, "Nodo ambiental",
                "Cápsula fuera de rango", "Cápsula en rango",
                String.format(Locale.US, "%.1f °C (consigna %.1f)", senal.aireC, senal.consignaAireC),
            )
        }
    }
    return Avisos(estados, rachas) to eventos
}
