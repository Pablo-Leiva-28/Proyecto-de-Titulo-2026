package cl.titulo.bancoacuatico

import android.content.Context
import android.net.ConnectivityManager
import android.net.Network
import android.net.NetworkCapabilities
import android.net.NetworkRequest
import android.net.nsd.NsdManager
import android.net.nsd.NsdServiceInfo
import android.net.wifi.WifiManager
import android.os.Handler
import android.os.Looper
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import org.json.JSONArray
import org.json.JSONObject
import java.net.DatagramPacket
import java.net.DatagramSocket
import java.net.HttpURLConnection
import java.net.Inet4Address
import java.net.InetSocketAddress
import java.net.URI
import java.net.URLEncoder
import java.util.Locale
import java.util.concurrent.CountDownLatch
import java.util.concurrent.Executors
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.atomic.AtomicInteger
import kotlin.math.round

data class Fila(
    val epochMs: Long,
    val tAgua: Double?,
    val nivelMm: Double?,
    val turb: Double?,
    val tAire: Double?,
    val hPct: Double?,
    val co2Ppm: Double?,
    val tExt: Double? = null,
)

sealed class Enlace {
    data object Buscando : Enlace()
    data class EnVivo(val fila: Fila) : Enlace()
    data class SinRespuesta(val ultima: Fila?, val mensaje: String) : Enlace()
}

enum class ClaveInterruptor {
    BombaFiltro,
    BombaLlenado,
    BombaVaciado,
    Humidificador,
    VentiladorEntrada,
    VentiladorExtraccion,
    Calentador,
}

data class Consignas(
    val aireC: Double? = null,
    val humPct: Double? = null,
    val manual: Boolean = false,
    val humidEn: Boolean = false,
)

data class RolesBombas(
    val filtro: Int = 1,
    val llenado: Int = 2,
    val vaciado: Int = 3,
)

data class Interruptores(
    val bombaFiltro: Boolean = false,
    val bombaLlenado: Boolean = false,
    val bombaVaciado: Boolean = false,
    val humidificador: Boolean = false,
    val ventiladorEntrada: Boolean = false,
    val ventiladorExtraccion: Boolean = false,
    val calentador: Boolean = false,
)

class Modelo(private val app: Context, private val almacen: Almacen) {
    var enlace by mutableStateOf<Enlace>(Enlace.Buscando)
        private set
    var historial by mutableStateOf<List<Evento>>(emptyList())
        private set
    var total by mutableStateOf(0)
        private set
    var notaHistorial by mutableStateOf("")
        private set
    var interruptores by mutableStateOf(Interruptores())
        private set
    var consignas by mutableStateOf(Consignas())
        private set

    @Volatile
    private var roles = RolesBombas()

    private val vivo = AtomicBoolean(false)
    private val nsdActivo = AtomicBoolean(false)
    private val comandos = AtomicInteger(0)
    private val main = Handler(Looper.getMainLooper())
    private val ejecutor = Executors.newSingleThreadExecutor()
    private val redLista = CountDownLatch(1)
    private val socketLock = Any()
    private var hilo: Thread? = null
    private var hiloAnuncio: Thread? = null
    private var socket: DatagramSocket? = null
    private var nsd: NsdManager? = null
    private var descubrimiento: NsdManager.DiscoveryListener? = null
    private var conectividad: ConnectivityManager? = null
    private var pedidoRed: ConnectivityManager.NetworkCallback? = null
    private var candado: WifiManager.MulticastLock? = null

    @Volatile
    private var redWifi: Network? = null

    @Volatile
    private var baseUrl: String? = null

    @Volatile
    private var candidato: String? = null

    fun iniciar() {
        if (!vivo.compareAndSet(false, true)) return
        System.setProperty("http.keepAlive", "false")
        abrirRed()
        val worker = Thread {
            var ultimaLocal: Fila? = null
            var historiaLista = false
            var avisos = almacen.cargarAvisos()
            var fallos = 0
            var redEsperada = false
            val arranque = System.currentTimeMillis()
            while (vivo.get() && !Thread.currentThread().isInterrupted) {
                val inicio = System.currentTimeMillis()
                if (!redEsperada) {
                    redEsperada = true
                    try {
                        redLista.await(2000, TimeUnit.MILLISECONDS)
                    } catch (_: InterruptedException) {
                        break
                    }
                    if (!vivo.get()) break
                }
                var leido: LecturaOk? = null
                var base = baseUrl
                if (base == null) {
                    leido = intentar(NODO_SOFTAP, 800)
                    if (leido != null) {
                        base = NODO_SOFTAP
                        baseUrl = base
                    } else {
                        val oido = candidato
                        if (oido != null && hostDeUrl(oido) != HOST_SOFTAP) {
                            leido = intentar(oido, 800)
                            if (leido != null) {
                                base = oido
                                baseUrl = base
                            }
                        }
                    }
                }
                if (!vivo.get()) break
                if (!historiaLista) {
                    val carga = almacen.cargar()
                    historiaLista = true
                    main.post {
                        if (!vivo.get()) return@post
                        historial = carga.recientes
                        total = carga.total
                    }
                }
                if (base != null && leido == null) {
                    when (val resultado = pedirLectura(base, redWifi, 1200)) {
                        is LecturaOk -> leido = resultado
                        is LecturaFallo -> {
                            fallos += 1
                            if (fallos >= 2) baseUrl = null
                            val mensaje = resultado.mensaje
                            val ultima = ultimaLocal
                            main.post {
                                if (!vivo.get()) return@post
                                enlace = Enlace.SinRespuesta(ultima, mensaje)
                            }
                        }
                    }
                }
                val lectura = leido
                if (lectura != null) {
                    fallos = 0
                    ultimaLocal = lectura.fila
                    val atencion = atender(avisos, lectura.senal, lectura.fila.epochMs)
                    if (atencion.first != avisos) almacen.guardarAvisos(atencion.first)
                    avisos = atencion.first
                    val guardado = if (atencion.second.isEmpty()) null else almacen.agregar(atencion.second)
                    val mandos = comandos.get()
                    main.post {
                        if (!vivo.get()) return@post
                        enlace = Enlace.EnVivo(lectura.fila)
                        if (guardado != null) {
                            historial = guardado.recientes
                            total = guardado.total
                        }
                        if (mandos == 0) {
                            interruptores = lectura.interruptores
                            consignas = lectura.consignas
                            roles = lectura.roles
                        }
                    }
                } else if (base == null) {
                    val mensaje = if (ultimaLocal == null && System.currentTimeMillis() - arranque < 4000) {
                        MENSAJE_BUSCANDO
                    } else {
                        MENSAJE_NO_ENCUENTRO
                    }
                    val ultima = ultimaLocal
                    main.post {
                        if (!vivo.get()) return@post
                        enlace = if (mensaje == MENSAJE_BUSCANDO) {
                            Enlace.Buscando
                        } else {
                            Enlace.SinRespuesta(ultima, mensaje)
                        }
                    }
                }
                val queda = INTERVALO_MS - (System.currentTimeMillis() - inicio)
                if (queda > 0 && vivo.get()) {
                    try {
                        Thread.sleep(queda)
                    } catch (_: InterruptedException) {
                        break
                    }
                }
            }
        }
        worker.name = "lectura-pt-acuatico"
        worker.isDaemon = true
        hilo = worker
        worker.start()
    }

    fun detener() {
        vivo.set(false)
        try {
            socket?.close()
        } catch (_: Exception) {
        }
        val nsdLocal = nsd
        val listener = descubrimiento
        if (nsdLocal != null && listener != null && nsdActivo.get()) {
            try {
                nsdLocal.stopServiceDiscovery(listener)
            } catch (_: Exception) {
            }
        }
        val cm = conectividad
        val cb = pedidoRed
        if (cm != null && cb != null) {
            try {
                cm.unregisterNetworkCallback(cb)
            } catch (_: Exception) {
            }
            try {
                cm.bindProcessToNetwork(null)
            } catch (_: Exception) {
            }
        }
        try {
            if (candado?.isHeld == true) candado?.release()
        } catch (_: Exception) {
        }
        ejecutor.shutdownNow()
        hilo?.interrupt()
        hiloAnuncio?.interrupt()
    }

    fun reintentarDescubrimiento() {
        if (!vivo.get() || !nsdActivo.compareAndSet(false, true)) return
        val gestor = nsd ?: return
        val listener = descubrimiento ?: run {
            nsdActivo.set(false)
            return
        }
        try {
            gestor.discoverServices(TIPO_NSD, NsdManager.PROTOCOL_DNS_SD, listener)
        } catch (_: Exception) {
            nsdActivo.set(false)
        }
    }

    fun alternar(clave: ClaveInterruptor) {
        if (!consignas.manual) return
        val nuevo = !valorDe(interruptores, clave)
        val orden = ordenActuador(clave, nuevo, roles) ?: return
        enviar(rutaDe(clave), orden, MENSAJE_ACTUADOR) {
            interruptores = poner(interruptores, clave, nuevo)
        }
    }

    fun fijarManual(encendido: Boolean) {
        val orden = if (encendido) "AUTO 0" else "AUTO 1"
        val base = baseLista() ?: return
        val red = redWifi
        comandos.incrementAndGet()
        Thread {
            val agua = enviarOrden(base, "/api/cmd", orden, red)
            val aire = enviarOrden(base, "/api/amb/cmd", orden, red)
            main.post {
                comandos.decrementAndGet()
                if (!vivo.get()) return@post
                if (agua) {
                    consignas = consignas.copy(manual = encendido)
                }
                if (!agua || !aire) {
                    enlace = Enlace.SinRespuesta(ultimaDe(enlace), MENSAJE_ACTUADOR)
                }
            }
        }.apply {
            name = "modo-pt"
            isDaemon = true
            start()
        }
    }

    fun moverAire(delta: Double) {
        val nueva = paso(consignas.aireC ?: 27.0, delta)
        enviar("/api/amb/cmd", ordenTemp(nueva), MENSAJE_ACTUADOR) {
            consignas = consignas.copy(aireC = nueva)
        }
    }

    fun descargarHistorial() {
        try {
            compartirHistorial(app, almacen.completos())
            notaHistorial = ""
        } catch (_: Exception) {
            notaHistorial = "No pude preparar el archivo."
        }
    }

    fun fijarHumidificador(encendido: Boolean) {
        val orden = if (encendido) "HUMIDEN 1" else "HUMIDEN 0"
        enviar("/api/cmd", orden, MENSAJE_ACTUADOR) {
            consignas = consignas.copy(humidEn = encendido)
        }
    }

    fun moverHumedad(delta: Double) {
        val nueva = pasoHumedad(consignas.humPct ?: 40.0, delta)
        enviar("/api/amb/cmd", ordenHumedad(nueva), MENSAJE_ACTUADOR) {
            consignas = consignas.copy(humPct = nueva)
        }
    }

    private fun intentar(base: String, esperaMs: Int): LecturaOk? {
        return when (val resultado = pedirLectura(base, redWifi, esperaMs)) {
            is LecturaOk -> resultado
            is LecturaFallo -> null
        }
    }

    private fun enviar(ruta: String, orden: String, fallo: String, alOk: () -> Unit) {
        val base = baseLista() ?: return
        val red = redWifi
        comandos.incrementAndGet()
        Thread {
            val ok = enviarOrden(base, ruta, orden, red)
            main.post {
                comandos.decrementAndGet()
                if (!vivo.get()) return@post
                if (ok) alOk() else enlace = Enlace.SinRespuesta(ultimaDe(enlace), fallo)
            }
        }.apply {
            name = "orden-pt"
            isDaemon = true
            start()
        }
    }

    private fun baseLista(): String? {
        val base = baseUrl
        if (base != null && base.startsWith("http://")) return base
        enlace = Enlace.SinRespuesta(ultimaDe(enlace), MENSAJE_NO_ENCUENTRO)
        return null
    }

    private fun abrirRed() {
        val wifi = app.getSystemService(WifiManager::class.java)
        candado = wifi?.createMulticastLock("pt-acuatico")?.apply {
            setReferenceCounted(false)
            acquire()
        }
        val cm = app.getSystemService(ConnectivityManager::class.java)
        conectividad = cm
        if (cm != null) {
            val pedido = NetworkRequest.Builder()
                .addTransportType(NetworkCapabilities.TRANSPORT_WIFI)
                .removeCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET)
                .build()
            val cb = object : ConnectivityManager.NetworkCallback() {
                override fun onAvailable(network: Network) {
                    fijarRed(network)
                }

                override fun onLost(network: Network) {
                    if (redWifi == network) {
                        redWifi = null
                        baseUrl = null
                        try {
                            cm.bindProcessToNetwork(null)
                        } catch (_: Exception) {
                        }
                    }
                }
            }
            pedidoRed = cb
            try {
                cm.requestNetwork(pedido, cb)
            } catch (_: Exception) {
            }
            val ya = cm.allNetworks.firstOrNull { red ->
                cm.getNetworkCapabilities(red)?.hasTransport(NetworkCapabilities.TRANSPORT_WIFI) == true
            }
            if (ya != null) fijarRed(ya)
        } else {
            redLista.countDown()
            reabrirSocket(null)
        }
        escucharAnuncio()
        val gestor = app.getSystemService(NsdManager::class.java) ?: return
        nsd = gestor
        descubrimiento = object : NsdManager.DiscoveryListener {
            override fun onDiscoveryStarted(serviceType: String) = Unit
            override fun onDiscoveryStopped(serviceType: String) = Unit
            override fun onStartDiscoveryFailed(serviceType: String, errorCode: Int) {
                nsdActivo.set(false)
            }
            override fun onStopDiscoveryFailed(serviceType: String, errorCode: Int) = Unit
            override fun onServiceLost(serviceInfo: NsdServiceInfo) = Unit

            override fun onServiceFound(serviceInfo: NsdServiceInfo) {
                val nombre = serviceInfo.serviceName ?: return
                if (!nombre.contains("pt-acuatico", ignoreCase = true)) return
                resolver(gestor, serviceInfo)
            }
        }
        reintentarDescubrimiento()
    }

    private fun fijarRed(network: Network) {
        redWifi = network
        try {
            conectividad?.bindProcessToNetwork(network)
        } catch (_: Exception) {
        }
        reabrirSocket(network)
        redLista.countDown()
    }

    private fun reabrirSocket(red: Network?) {
        synchronized(socketLock) {
            try {
                socket?.close()
            } catch (_: Exception) {
            }
            socket = try {
                val udp = DatagramSocket(null)
                udp.reuseAddress = true
                udp.broadcast = true
                if (red != null) {
                    try {
                        red.bindSocket(udp)
                    } catch (_: Exception) {
                    }
                }
                udp.bind(InetSocketAddress(PUERTO_ANUNCIO))
                udp
            } catch (_: Exception) {
                null
            }
        }
    }

    private fun escucharAnuncio() {
        val worker = Thread {
            val buffer = ByteArray(32)
            while (vivo.get() && !Thread.currentThread().isInterrupted) {
                val udp = socket
                if (udp == null) {
                    try {
                        Thread.sleep(200)
                    } catch (_: InterruptedException) {
                        break
                    }
                    continue
                }
                try {
                    udp.soTimeout = 1000
                    val paquete = DatagramPacket(buffer, buffer.size)
                    udp.receive(paquete)
                    val texto = String(buffer, 0, paquete.length, Charsets.US_ASCII).trim()
                    if (texto != "PT-ACUATICO") continue
                    val host = paquete.address?.hostAddress ?: continue
                    if (!ipv4Lan(host)) continue
                    if (baseUrl == null) candidato = "http://$host"
                } catch (_: Exception) {
                }
            }
        }
        worker.name = "anuncio-pt-acuatico"
        worker.isDaemon = true
        hiloAnuncio = worker
        worker.start()
    }

    private fun resolver(gestor: NsdManager, info: NsdServiceInfo) {
        val resolve = object : NsdManager.ResolveListener {
            override fun onResolveFailed(serviceInfo: NsdServiceInfo, errorCode: Int) = Unit
            override fun onServiceResolved(serviceInfo: NsdServiceInfo) {
                val host = hostDe(serviceInfo) ?: return
                if (!ipv4Lan(host)) return
                val puerto = if (serviceInfo.port > 0) serviceInfo.port else 80
                if (baseUrl == null) candidato = "http://$host:$puerto"
            }
        }
        try {
            if (android.os.Build.VERSION.SDK_INT >= 34) {
                gestor.resolveService(info, ejecutor, resolve)
            } else {
                @Suppress("DEPRECATION")
                gestor.resolveService(info, resolve)
            }
        } catch (_: Exception) {
        }
    }

    private companion object {
        const val INTERVALO_MS = 1000L
        const val PUERTO_ANUNCIO = 42100
        const val TIPO_NSD = "_http._tcp."
        const val HOST_SOFTAP = "192.168.4.1"
        const val NODO_SOFTAP = "http://192.168.4.1"
    }
}

private const val MENSAJE_BUSCANDO = "Buscando el nodo acuático…"
private const val MENSAJE_NO_ENCUENTRO = "No encuentro el nodo acuático. Únete a la red PT-ACUATICO."
private const val MENSAJE_LECTURA = "El nodo acuático no responde."
private const val MENSAJE_INVALIDA = "El nodo respondió, pero la lectura no se pudo leer."
private const val MENSAJE_ACTUADOR = "El nodo no aceptó la orden."

private sealed class ResultadoLectura {
    data class Ok(
        val fila: Fila,
        val senal: Senal,
        val interruptores: Interruptores,
        val consignas: Consignas,
        val roles: RolesBombas,
    ) : ResultadoLectura()
    data class Fallo(val mensaje: String) : ResultadoLectura()
}

private typealias LecturaOk = ResultadoLectura.Ok
private typealias LecturaFallo = ResultadoLectura.Fallo

private fun pedirLectura(base: String, red: Network?, esperaMs: Int): ResultadoLectura {
    val destino = uriLocal(base, "/api/state") ?: return ResultadoLectura.Fallo(MENSAJE_NO_ENCUENTRO)
    val conexion = abrirConexion(red, destino)
    return try {
        conexion.connectTimeout = esperaMs
        conexion.readTimeout = esperaMs
        conexion.requestMethod = "GET"
        conexion.instanceFollowRedirects = false
        conexion.useCaches = false
        conexion.setRequestProperty("Accept", "application/json")
        conexion.setRequestProperty("Connection", "close")
        if (conexion.responseCode != 200) return ResultadoLectura.Fallo(MENSAJE_LECTURA)
        val texto = conexion.inputStream.use { entrada ->
            val bytes = entrada.readBytes()
            val tope = bytes.size.coerceAtMost(8192)
            String(bytes, 0, tope, Charsets.UTF_8)
        }
        parsearLectura(texto)
    } catch (_: Exception) {
        ResultadoLectura.Fallo(MENSAJE_LECTURA)
    } finally {
        conexion.disconnect()
    }
}

private fun enviarOrden(base: String, ruta: String, orden: String, red: Network?): Boolean {
    val consulta = "c=" + URLEncoder.encode(orden, "UTF-8")
    val destino = uriLocal(base, "$ruta?$consulta") ?: return false
    val conexion = abrirConexion(red, destino)
    return try {
        conexion.connectTimeout = 1500
        conexion.readTimeout = 1500
        conexion.requestMethod = "POST"
        conexion.doOutput = true
        conexion.instanceFollowRedirects = false
        conexion.useCaches = false
        conexion.setRequestProperty("Content-Length", "0")
        conexion.setRequestProperty("Connection", "close")
        conexion.outputStream.use { }
        if (conexion.responseCode != 200) return false
        val texto = conexion.inputStream.bufferedReader().use { it.readText() }
        texto.contains("\"ok\":true")
    } catch (_: Exception) {
        false
    } finally {
        conexion.disconnect()
    }
}

private fun abrirConexion(red: Network?, destino: URI): HttpURLConnection {
    val url = destino.toURL()
    val cruda = if (red != null) red.openConnection(url) else url.openConnection()
    return cruda as HttpURLConnection
}

private fun parsearLectura(texto: String): ResultadoLectura {
    return try {
        val objeto = JSONObject(texto)
        if (objeto.optString("node") != "acuatico") return ResultadoLectura.Fallo(MENSAJE_INVALIDA)
        val amb = objeto.optJSONObject("amb")
        val pumps = objeto.optJSONArray("pumps")
        val rolesJson = objeto.optJSONObject("roles")
        val roles = RolesBombas(
            filtro = rolesJson?.optInt("filter", 1)?.coerceIn(1, 3) ?: 1,
            llenado = rolesJson?.optInt("fill", 2)?.coerceIn(1, 3) ?: 2,
            vaciado = rolesJson?.optInt("drain", 3)?.coerceIn(1, 3) ?: 3,
        )
        val aguaC = if (sensorPresente(objeto.optString("temp"))) numeroNodo(objeto, "temp_c") else null
        val nivelMm = if (sensorPresente(objeto.optString("level"))) {
            numeroNodo(objeto, "level_mm")?.takeIf { it >= 0 }
        } else {
            null
        }
        val tAire = amb?.let { temperaturaAmb(it) }
        val hPct = amb?.let { humedadAmb(it) }
        val co2Ppm = amb?.let { co2Amb(it) }
        val ambOk = enlaceAmbiental(amb)
        val tExt = temperaturaExterior(objeto, amb, ambOk)
        val consignaAire = amb?.let { numeroNodo(it, "set_c") }?.takeIf { it in 10.0..40.0 }
            ?: CONSIGNA_AIRE_DEFAULT_C
        ResultadoLectura.Ok(
            Fila(
                epochMs = System.currentTimeMillis(),
                tAgua = aguaC,
                nivelMm = nivelMm,
                turb = numeroNodo(objeto, "turb_counts"),
                tAire = tAire,
                hPct = hPct,
                co2Ppm = co2Ppm,
                tExt = tExt,
            ),
            Senal(
                aguaC = aguaC,
                nivelMm = nivelMm,
                turbCuentas = numeroNodo(objeto, "turb_counts"),
                cycleFault = objeto.optInt("cycle_fault") == 1,
                enlaceAmbiental = enlaceAmbiental(amb),
                aireC = tAire,
                consignaAireC = consignaAire,
                humPct = hPct,
                co2Ppm = co2Ppm,
            ),
            Interruptores(
                bombaFiltro = bombaEncendida(pumps, roles.filtro),
                bombaLlenado = bombaEncendida(pumps, roles.llenado),
                bombaVaciado = bombaEncendida(pumps, roles.vaciado),
                humidificador = objeto.optInt("valve") == 1,
                ventiladorEntrada = amb?.optInt("fan") == 1,
                ventiladorExtraccion = amb?.optInt("fan2") == 1,
                calentador = amb?.optInt("heater") == 1,
            ),
            Consignas(
                aireC = amb?.let { numeroNodo(it, "set_c") },
                humPct = amb?.let { numeroNodo(it, "hum_set") },
                manual = objeto.optInt("auto", 1) == 0 || amb?.optInt("auto", 1) == 0,
                humidEn = objeto.optInt("humid_en") == 1,
            ),
            roles,
        )
    } catch (_: Exception) {
        ResultadoLectura.Fallo(MENSAJE_INVALIDA)
    }
}

private fun sensorPresente(estado: String): Boolean {
    return estado != "ERROR" && estado != "OFFLINE"
}

private fun temperaturaAmb(amb: JSONObject): Double? {
    if (!sensorPresente(amb.optString("air"))) return null
    return numeroNodo(amb, "temp_c")
}

/* Firmware actual (ESP-NOW): amb.t_ext_c (número o null).
   Copia HTTP anterior: ext.temp_c con ext.link y ext.temp. */
private fun temperaturaExterior(objeto: JSONObject, amb: JSONObject?, ambOk: Boolean): Double? {
    val ext = objeto.optJSONObject("ext")
    if (ext != null) {
        val link = ext.optString("link")
        if (link == "sin_enlace") return null
        if (link == "ok" || link.isEmpty()) {
            if (sensorPresente(ext.optString("temp"))) {
                val valor = numeroNodo(ext, "temp_c")
                if (valor != null) return valor
            }
        }
    }
    if (!ambOk || amb == null) return null
    return numeroNodo(amb, "t_ext_c")
}

private fun humedadAmb(amb: JSONObject): Double? {
    if (!sensorPresente(amb.optString("air"))) return null
    val valor = numeroNodo(amb, "hum_pct") ?: return null
    return valor.takeIf { it in 0.0..100.0 }
}

private fun co2Amb(amb: JSONObject): Double? {
    if (!sensorPresente(amb.optString("co2"))) return null
    val valor = numeroNodo(amb, "co2_ppm") ?: return null
    return valor.takeIf { it >= 0.0 }
}

private fun enlaceAmbiental(amb: JSONObject?): Boolean {
    if (amb == null) return false
    return when (amb.optString("link")) {
        "ok" -> true
        "sin_enlace" -> false
        "" -> amb.has("temp_c") || amb.has("hum_pct") || amb.has("co2_ppm")
        else -> false
    }
}

private fun uriLocal(base: String, ruta: String): URI? {
    return try {
        val raiz = URI(base)
        val host = raiz.host ?: return null
        if (raiz.scheme != "http" || !ipv4Lan(host)) return null
        URI(raiz.scheme, null, host, if (raiz.port > 0) raiz.port else 80, null, null, null).resolve(ruta)
    } catch (_: Exception) {
        null
    }
}

private fun hostDeUrl(base: String): String? {
    return try {
        URI(base).host
    } catch (_: Exception) {
        null
    }
}

private fun ipv4Lan(host: String): Boolean {
    val partes = host.split('.')
    if (partes.size != 4) return false
    val numeros = partes.map { it.toIntOrNull() ?: return false }
    if (numeros.any { it !in 0..255 }) return false
    return numeros[0] == 10 ||
        (numeros[0] == 192 && numeros[1] == 168) ||
        (numeros[0] == 172 && numeros[1] in 16..31)
}

private fun hostDe(info: NsdServiceInfo): String? {
    if (android.os.Build.VERSION.SDK_INT >= 34) {
        val direcciones = info.hostAddresses
        val ipv4 = direcciones.filterIsInstance<Inet4Address>().firstOrNull()
        return (ipv4 ?: direcciones.firstOrNull())?.hostAddress
    }
    @Suppress("DEPRECATION")
    return info.host?.hostAddress
}

private fun numeroNodo(objeto: JSONObject, clave: String): Double? {
    if (!objeto.has(clave) || objeto.isNull(clave)) return null
    val valor = objeto.optDouble(clave)
    return if (valor.isFinite() && valor > -900.0) valor else null
}

private fun bombaEncendida(pumps: JSONArray?, indice: Int): Boolean {
    if (pumps == null || indice < 1 || indice > pumps.length()) return false
    return pumps.optInt(indice - 1) == 1
}

private fun rutaDe(clave: ClaveInterruptor): String {
    return when (clave) {
        ClaveInterruptor.VentiladorEntrada,
        ClaveInterruptor.VentiladorExtraccion,
        ClaveInterruptor.Calentador,
        -> "/api/amb/cmd"
        ClaveInterruptor.BombaFiltro,
        ClaveInterruptor.BombaLlenado,
        ClaveInterruptor.BombaVaciado,
        ClaveInterruptor.Humidificador,
        -> "/api/cmd"
    }
}

private fun ordenActuador(clave: ClaveInterruptor, encendido: Boolean, roles: RolesBombas): String? {
    val on = if (encendido) "1" else "0"
    return when (clave) {
        ClaveInterruptor.BombaFiltro -> "PUMP ${roles.filtro} $on"
        ClaveInterruptor.BombaLlenado -> "PUMP ${roles.llenado} $on"
        ClaveInterruptor.BombaVaciado -> "PUMP ${roles.vaciado} $on"
        ClaveInterruptor.Humidificador -> "HUMID $on"
        ClaveInterruptor.VentiladorEntrada -> "FAN 1 $on"
        ClaveInterruptor.VentiladorExtraccion -> "FAN 2 $on"
        ClaveInterruptor.Calentador -> "HEAT $on"
    }
}

private fun ordenTemp(celsius: Double): String {
    return "SET TEMP " + String.format(Locale.US, "%.1f", celsius)
}

private fun ordenHumedad(pct: Double): String {
    return "SET HUM " + String.format(Locale.US, "%.0f", pct)
}

private fun pasoHumedad(actual: Double, delta: Double): Double {
    return round(actual + delta).coerceIn(0.0, 100.0)
}

private fun paso(actual: Double, delta: Double): Double {
    return (round((actual + delta) * 2.0) / 2.0).coerceIn(10.0, 40.0)
}

private fun valorDe(estado: Interruptores, clave: ClaveInterruptor): Boolean {
    return when (clave) {
        ClaveInterruptor.BombaFiltro -> estado.bombaFiltro
        ClaveInterruptor.BombaLlenado -> estado.bombaLlenado
        ClaveInterruptor.BombaVaciado -> estado.bombaVaciado
        ClaveInterruptor.Humidificador -> estado.humidificador
        ClaveInterruptor.VentiladorEntrada -> estado.ventiladorEntrada
        ClaveInterruptor.VentiladorExtraccion -> estado.ventiladorExtraccion
        ClaveInterruptor.Calentador -> estado.calentador
    }
}

private fun poner(estado: Interruptores, clave: ClaveInterruptor, valor: Boolean): Interruptores {
    return when (clave) {
        ClaveInterruptor.BombaFiltro -> estado.copy(bombaFiltro = valor)
        ClaveInterruptor.BombaLlenado -> estado.copy(bombaLlenado = valor)
        ClaveInterruptor.BombaVaciado -> estado.copy(bombaVaciado = valor)
        ClaveInterruptor.Humidificador -> estado.copy(humidificador = valor)
        ClaveInterruptor.VentiladorEntrada -> estado.copy(ventiladorEntrada = valor)
        ClaveInterruptor.VentiladorExtraccion -> estado.copy(ventiladorExtraccion = valor)
        ClaveInterruptor.Calentador -> estado.copy(calentador = valor)
    }
}

private fun ultimaDe(enlace: Enlace): Fila? {
    return when (enlace) {
        is Enlace.EnVivo -> enlace.fila
        is Enlace.SinRespuesta -> enlace.ultima
        is Enlace.Buscando -> null
    }
}

/** 130 mm es vacío y 50 mm es lleno. Menos milímetros, más lleno. */
fun fraccionDeNivel(mm: Float): Float = ((130f - mm) / 80f).coerceIn(0f, 1f)

data class NivelTurbidez(
    val nivel: String,
    val banda: String,
    val rango: String,
)

fun nivelTurbidez(cuentas: Double): NivelTurbidez {
    return when {
        cuentas >= 1415.0 -> NivelTurbidez("Bajo", "limpia", "1415 o más")
        cuentas >= 765.0 -> NivelTurbidez("Moderado", "media", "765 a 1414")
        else -> NivelTurbidez("Alto", "turbia", "764 o menos")
    }
}
