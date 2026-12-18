package cl.titulo.bancoacuatico

import android.content.Context
import org.json.JSONObject
import java.io.File

data class Carga(
    val total: Int,
    val recientes: List<Evento>,
)

enum class ModoEnlace { Descubrir, Casa, Ap }

data class Preferencias(
    val modo: ModoEnlace,
    val ip: String,
    val claro: Boolean,
)

/** Eventos de atención. No guarda la lectura de cada segundo. Las curvas van en otro archivo. */
class Almacen(context: Context) {
    private val prefs = context.applicationContext.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
    private val archivo = File(context.filesDir, "eventos-banco.jsonl")
    private val avisos = File(context.filesDir, "avisos-banco.txt")
    private val series = File(context.filesDir, "series-banco.jsonl")
    private val recientes = ArrayDeque<Evento>()
    private var totalGuardado = 0

    @Synchronized
    fun cargar(): Carga {
        recientes.clear()
        totalGuardado = 0
        if (!archivo.exists()) return Carga(0, emptyList())
        archivo.bufferedReader(Charsets.UTF_8).useLines { lineas ->
            lineas.forEach { linea ->
                val evento = parsearLinea(linea) ?: return@forEach
                totalGuardado += 1
                recientes.addLast(evento)
                if (recientes.size > RECIENTES) recientes.removeFirst()
            }
        }
        return Carga(totalGuardado, recientes.reversed())
    }

    @Synchronized
    fun agregar(eventos: List<Evento>): Carga {
        if (eventos.isNotEmpty()) {
            val texto = buildString {
                eventos.forEach { append(serializar(it)).append('\n') }
            }
            archivo.appendText(texto, Charsets.UTF_8)
            eventos.forEach { evento ->
                totalGuardado += 1
                recientes.addLast(evento)
                if (recientes.size > RECIENTES) recientes.removeFirst()
            }
        }
        return Carga(totalGuardado, recientes.reversed())
    }

    @Synchronized
    fun completos(): List<Evento> {
        if (!archivo.exists()) return emptyList()
        val todos = ArrayList<Evento>()
        archivo.bufferedReader(Charsets.UTF_8).useLines { lineas ->
            lineas.forEach { linea -> parsearLinea(linea)?.let { todos.add(it) } }
        }
        return todos
    }

    @Synchronized
    fun cargarAvisos(): Set<ClaveAtencion> {
        if (!avisos.exists()) return emptySet()
        val activos = LinkedHashSet<ClaveAtencion>()
        avisos.bufferedReader(Charsets.UTF_8).useLines { lineas ->
            lineas.forEach { linea ->
                val nombre = linea.trim()
                if (nombre.isEmpty()) return@forEach
                val aviso = enumValues<ClaveAtencion>().firstOrNull { it.name == nombre } ?: return@forEach
                activos.add(aviso)
            }
        }
        return activos
    }

    @Synchronized
    fun guardarAvisos(activos: Set<ClaveAtencion>) {
        val texto = activos.joinToString("\n") { it.name }
        val temporal = File(avisos.parentFile, avisos.name + ".tmp")
        temporal.writeText(texto, Charsets.UTF_8)
        if (avisos.exists() && !avisos.delete()) {
            avisos.writeText(texto, Charsets.UTF_8)
            temporal.delete()
            return
        }
        if (!temporal.renameTo(avisos)) {
            avisos.writeText(texto, Charsets.UTF_8)
            temporal.delete()
        }
    }

    fun leerPreferencias(): Preferencias {
        val modo = when (prefs.getString("enlace", "descubrir")) {
            "casa" -> ModoEnlace.Casa
            "ap" -> ModoEnlace.Ap
            else -> ModoEnlace.Descubrir
        }
        return Preferencias(
            modo = modo,
            ip = prefs.getString("ip", "").orEmpty(),
            claro = prefs.getBoolean("claro", false),
        )
    }

    fun guardarEnlace(modo: ModoEnlace, ip: String) {
        val nombre = when (modo) {
            ModoEnlace.Descubrir -> "descubrir"
            ModoEnlace.Casa -> "casa"
            ModoEnlace.Ap -> "ap"
        }
        prefs.edit().putString("enlace", nombre).putString("ip", ip).apply()
    }

    fun guardarTema(claro: Boolean) {
        prefs.edit().putBoolean("claro", claro).apply()
    }

    @Synchronized
    fun cargarMuestras(): List<Muestra> {
        if (!series.exists()) return emptyList()
        val ahora = System.currentTimeMillis()
        val todas = ArrayList<Muestra>()
        series.bufferedReader(Charsets.UTF_8).useLines { lineas ->
            lineas.forEach { linea ->
                val muestra = parsearMuestra(linea) ?: return@forEach
                if (ahora - muestra.epochMs <= RETENCION_MS) todas.add(muestra)
            }
        }
        return todas
    }

    @Synchronized
    fun agregarMuestra(muestra: Muestra): List<Muestra> {
        val vivas = cargarMuestras().filter { muestra.epochMs - it.epochMs <= RETENCION_MS }.toMutableList()
        vivas.add(muestra)
        val texto = vivas.joinToString("\n") { serializarMuestra(it) }
        series.writeText(if (texto.isEmpty()) "" else texto + "\n", Charsets.UTF_8)
        return vivas
    }

    private fun serializar(evento: Evento): String {
        return JSONObject()
            .put("t", evento.epochMs)
            .put("nodo", evento.nodo)
            .put("que", evento.que)
            .put("valor", evento.valor)
            .toString()
    }

    private fun parsearLinea(linea: String): Evento? {
        val texto = linea.trim()
        if (texto.isEmpty()) return null
        return try {
            val objeto = JSONObject(texto)
            if (!objeto.has("que")) return null
            Evento(
                epochMs = objeto.getLong("t"),
                nodo = objeto.optString("nodo"),
                que = objeto.getString("que"),
                valor = objeto.optString("valor"),
            )
        } catch (_: Exception) {
            null
        }
    }

    private fun serializarMuestra(muestra: Muestra): String {
        val objeto = JSONObject().put("t", muestra.epochMs)
        poner(objeto, "ta", muestra.tAgua)
        poner(objeto, "nv", muestra.nivelMm)
        poner(objeto, "tai", muestra.tAire)
        poner(objeto, "h", muestra.hPct)
        poner(objeto, "co2", muestra.co2Ppm)
        poner(objeto, "te", muestra.tExt)
        poner(objeto, "th", muestra.tHat)
        poner(objeto, "ths", muestra.tHatSet)
        poner(objeto, "teh", muestra.tExtHat)
        return objeto.toString()
    }

    private fun poner(objeto: JSONObject, clave: String, valor: Double?) {
        if (valor != null) objeto.put(clave, valor)
    }

    private fun parsearMuestra(linea: String): Muestra? {
        val texto = linea.trim()
        if (texto.isEmpty()) return null
        return try {
            val objeto = JSONObject(texto)
            if (!objeto.has("t")) return null
            Muestra(
                epochMs = objeto.getLong("t"),
                tAgua = opcional(objeto, "ta"),
                nivelMm = opcional(objeto, "nv"),
                tAire = opcional(objeto, "tai"),
                hPct = opcional(objeto, "h"),
                co2Ppm = opcional(objeto, "co2"),
                tExt = opcional(objeto, "te"),
                tHat = opcional(objeto, "th"),
                tExtHat = opcional(objeto, "teh"),
                tHatSet = opcional(objeto, "ths"),
            )
        } catch (_: Exception) {
            null
        }
    }

    private fun opcional(objeto: JSONObject, clave: String): Double? {
        if (!objeto.has(clave) || objeto.isNull(clave)) return null
        val valor = objeto.optDouble(clave)
        return if (valor.isFinite()) valor else null
    }

    private companion object {
        const val RECIENTES = 40
        const val PREFS = "bara-ajustes"
        const val RETENCION_MS = 48L * 60L * 60L * 1000L
    }
}
