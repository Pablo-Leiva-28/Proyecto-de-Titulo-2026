package cl.titulo.bancoacuatico

import android.content.Context
import org.json.JSONObject
import java.io.File

data class Carga(
    val recientes: List<Evento>,
    val total: Int,
)

class Almacen(contexto: Context) {
    private val prefs = contexto.getSharedPreferences("banco_acuatico", Context.MODE_PRIVATE)
    private val archivo = File(contexto.filesDir, "historial.jsonl")
    private val lock = Any()

    fun cargarAvisos(): Avisos {
        val crudo = prefs.getString("avisos", "") ?: return Avisos()
        if (crudo.isEmpty()) return Avisos()
        return try {
            val objeto = JSONObject(crudo)
            val estados = mutableMapOf<String, Boolean>()
            val rachas = mutableMapOf<String, Int>()
            objeto.optJSONObject("estados")?.let { bloque ->
                bloque.keys().forEach { estados[it] = bloque.optBoolean(it) }
            }
            objeto.optJSONObject("rachas")?.let { bloque ->
                bloque.keys().forEach { rachas[it] = bloque.optInt(it) }
            }
            Avisos(estados, rachas)
        } catch (_: Exception) {
            Avisos()
        }
    }

    fun guardarAvisos(avisos: Avisos) {
        val estados = JSONObject()
        avisos.estados.forEach { (k, v) -> estados.put(k, v) }
        val rachas = JSONObject()
        avisos.rachas.forEach { (k, v) -> rachas.put(k, v) }
        prefs.edit().putString("avisos", JSONObject().put("estados", estados).put("rachas", rachas).toString()).apply()
    }

    fun cargar(): Carga {
        val todos = completos()
        return Carga(todos.takeLast(40).reversed(), todos.size)
    }

    fun agregar(nuevos: List<Evento>): Carga {
        if (nuevos.isEmpty()) return cargar()
        synchronized(lock) {
            archivo.appendText(nuevos.joinToString("") { it.aJson() + "\n" }, Charsets.UTF_8)
        }
        return cargar()
    }

    fun completos(): List<Evento> {
        if (!archivo.exists()) return emptyList()
        return synchronized(lock) {
            archivo.readLines().mapNotNull { Evento.desdeJson(it) }
        }
    }
}
