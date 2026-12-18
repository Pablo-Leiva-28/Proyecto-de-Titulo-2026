package cl.titulo.bancoacuatico

import android.app.Activity
import android.content.Context
import android.content.ContextWrapper
import android.os.Build
import android.view.WindowInsetsController
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.systemBars
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.toggleable
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicText
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.SideEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.ColorFilter
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.PathEffect
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.toArgb
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.Font
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.TextUnit
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import java.util.Locale
import kotlin.math.abs

private val Sobre = Color.White
private val SobreTenue = Color(0xD1FFFFFF)
private val Forma = RoundedCornerShape(18.dp)
private val FondoEstanque = Brush.linearGradient(
    listOf(Color(0xC73EC6D0), Color(0xCC168496), Color(0xE00C6074)),
)
private val FondoAire = Brush.linearGradient(
    listOf(Color(0xCCE29E34), Color(0xD6945C1C), Color(0xE64E2E0E)),
)
private val FondoExterior = Brush.linearGradient(
    listOf(Color(0xCC6FA3B8), Color(0xD8487488), Color(0xE62B4C5C)),
)
private val Cian = Color(0xFF2EC6D6)
private val Naranja = Color(0xFFF08C18)
private val ExtLinea = Color(0xFF8EC5D4)
private val PerillaEstanque = Color(0xFF0B6774)
private val PerillaAire = Color(0xFF8D4F0C)
private val AguaClara = Color(0xFFDFF9FB)
private val AireClara = Color(0xFFFFE4B3)
private val ExtClara = Color(0xFFD7E8EE)
private val PronosticoAire = Color(0xFFFFD08A)
private val PronosticoConsigna = Color(0xFFB8F3FF)

private val FuenteMarca = FontFamily(Font(R.font.astris_sans_meicretouch))
private val FuenteUi = FontFamily(Font(R.font.inter_variable))

private enum class Lugar { Inicio, Control, Pronostico, Ajustes, Historial, Estanque, Capsula, Exterior }

private enum class Rango(val ms: Long, val etiqueta: String) {
    H1(3_600_000L, "1 h"),
    H6(6 * 3_600_000L, "6 h"),
    H24(24 * 3_600_000L, "24 h"),
}

private data class Paleta(val claro: Boolean) {
    val fondo = if (claro) Color(0xFFF4EFE6) else Color(0xFF0A1220)
    val lavado = if (claro) Color(0xFFEBE4D8) else Color(0xFF16243A)
    val tarjeta = if (claro) Color(0xFFFFFFFF) else Color(0xFF1A2438)
    val tarjeta2 = if (claro) Color(0xFFEBE6DC) else Color(0xFF1E2A42)
    val texto = if (claro) Color(0xFF0A1220) else Color(0xFFF5F7FB)
    val tenue = if (claro) Color(0xFF435B66) else Color(0xFFAAAEB5)
    val etiqueta = if (claro) Color(0xFF5D7077) else Color(0xFF80848E)
    val borde = if (claro) Color(0x240A1220) else Color(0xFF253142)
    val aviso = if (claro) Color(0xFF8A6A12) else Color(0xFFF3D48A)
    val ok = if (claro) Color(0xFF1F7A4D) else Color(0xFF9BE8A8)
    val acento = if (claro) Color(0xFF0B6774) else Color(0xFF2EC6D6)
}

private val LocalPaleta = staticCompositionLocalOf { Paleta(false) }

@Composable
fun Pantalla(modelo: Modelo) {
    val paleta = remember(modelo.temaClaro) { Paleta(modelo.temaClaro) }
    CompositionLocalProvider(LocalPaleta provides paleta) {
        BarrasSistema(paleta)
        var lugar by remember { mutableStateOf(Lugar.Inicio) }
        val scroll = rememberScrollState()
        LaunchedEffect(lugar) { scroll.scrollTo(0) }
        Column(
            Modifier
                .fillMaxSize()
                .background(Brush.verticalGradient(listOf(paleta.lavado, paleta.fondo)))
                .windowInsetsPadding(WindowInsets.systemBars),
        ) {
            Cabecera(lugar, modelo.enlace) { lugar = Lugar.Inicio }
            Column(
                Modifier
                    .weight(1f)
                    .verticalScroll(scroll)
                    .padding(horizontal = 16.dp),
            ) {
                when (lugar) {
                    Lugar.Inicio -> Inicio(modelo) { lugar = it }
                    Lugar.Control -> Control(modelo)
                    Lugar.Pronostico -> Pronostico(modelo)
                    Lugar.Ajustes -> Ajustes(modelo)
                    Lugar.Historial -> Historial(modelo)
                    Lugar.Estanque -> Estanque(modelo) { lugar = it }
                    Lugar.Capsula -> Capsula(modelo)
                    Lugar.Exterior -> Exterior(modelo)
                }
                Spacer(Modifier.height(12.dp))
            }
            Barra(pestana(lugar)) { lugar = it }
        }
    }
}

@Composable
private fun Inicio(modelo: Modelo, ir: (Lugar) -> Unit) {
    val enlace = modelo.enlace
    when {
        enlace is Enlace.Buscando -> EstadoIcono(
            R.drawable.ic_search,
            "Buscando el nodo acuático…",
            "Reintentar",
        ) { modelo.reintentarDescubrimiento() }
        enlace is Enlace.SinRespuesta && enlace.ultima == null -> EstadoIcono(
            R.drawable.ic_wifi_off,
            enlace.mensaje,
            "Ajustes",
        ) { ir(Lugar.Ajustes) }
        else -> InicioDatos(
            modelo,
            atenuado = enlace is Enlace.SinRespuesta,
            aviso = (enlace as? Enlace.SinRespuesta)?.mensaje,
            ir = ir,
        )
    }
}

@Composable
private fun InicioDatos(modelo: Modelo, atenuado: Boolean, aviso: String?, ir: (Lugar) -> Unit) {
    val fila = filaDe(modelo.enlace)
    val paleta = LocalPaleta.current
    if (modelo.consignas.runAcu == "FAIL_SAFE") {
        AvisoBanner(
            "Fail safe en el estanque",
            "Sin nivel válido. Las bombas quedaron apagadas.",
        ) { ir(Lugar.Historial) }
        Spacer(Modifier.height(8.dp))
    }
    if (modelo.consignas.runAmb == "FAIL_SAFE") {
        AvisoBanner("Fail safe en la cápsula", "Sin lectura de aire.") { ir(Lugar.Historial) }
        Spacer(Modifier.height(8.dp))
    }
    if (aviso != null) {
        AvisoBanner(aviso, horaDe(fila)) { ir(Lugar.Historial) }
        Spacer(Modifier.height(8.dp))
    }
    Column(Modifier.alpha(if (atenuado) 0.72f else 1f)) {
        val host = modelo.anfitrion
        if (host.isNotEmpty()) {
            val wifi = modelo.consignas.wifi
            val linea = if (wifi.isEmpty()) host else "$host · wifi $wifi"
            Chip(R.drawable.ic_wifi, linea, paleta.acento)
            Spacer(Modifier.height(8.dp))
        }
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Hero(
                "Exterior",
                R.drawable.ic_wb_sunny,
                gradosCorto(fila?.tExt),
                FondoExterior,
                ExtClara,
                modelo.muestras.mapNotNull { it.tExt },
                Modifier.weight(1f),
            ) { ir(Lugar.Exterior) }
            Hero(
                "Aire",
                R.drawable.ic_eco,
                gradosCorto(fila?.tAire),
                FondoAire,
                AireClara,
                modelo.muestras.mapNotNull { it.tAire },
                Modifier.weight(1f),
            ) { ir(Lugar.Capsula) }
            Hero(
                "Agua",
                R.drawable.ic_set_meal,
                if (modelo.consignas.runAcu == "FAIL_SAFE") "—" else gradosCorto(fila?.tAgua),
                FondoEstanque,
                AguaClara,
                modelo.muestras.mapNotNull { it.tAgua },
                Modifier.weight(1f),
            ) { ir(Lugar.Estanque) }
        }
        Spacer(Modifier.height(8.dp))
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            ModoTarjeta("Nodo acuático", R.drawable.ic_set_meal, modelo.consignas.manualAcu, FondoEstanque, Modifier.weight(1f)) {
                ir(Lugar.Control)
            }
            ModoTarjeta(
                "Nodo ambiental",
                R.drawable.ic_eco,
                modelo.consignas.manualAmb,
                FondoAire,
                Modifier.weight(1f),
            ) { ir(Lugar.Control) }
        }
        Spacer(Modifier.height(8.dp))
        Teaser(FondoEstanque, R.drawable.ic_set_meal, "Estanque", textoEstanque(modelo, fila)) { ir(Lugar.Estanque) }
        Spacer(Modifier.height(8.dp))
        Teaser(FondoAire, R.drawable.ic_eco, "Cápsula", textoCapsula(modelo)) { ir(Lugar.Capsula) }
        Spacer(Modifier.height(8.dp))
        Teaser(null, R.drawable.ic_trending_up, "Pronóstico a +1 h", textoPronostico(fila, modelo.consignas.aireC != null)) { ir(Lugar.Pronostico) }
        Spacer(Modifier.height(8.dp))
        Teaser(null, R.drawable.ic_notifications, "Avisos", textoAvisos(modelo)) { ir(Lugar.Historial) }
    }
}

@Composable
private fun Control(modelo: Modelo) {
    val c = modelo.consignas
    if (!c.modoPorNodo) {
        Carta(FondoEstanque) {
            Tinta("Modo", size = 20, marca = true, color = Sobre)
            Tinta("Los dos nodos se mueven juntos.", size = 13, color = SobreTenue)
            Spacer(Modifier.height(8.dp))
            SegmentoModo(!c.manual) { modelo.fijarAuto(NodoModo.Acuatico, it) }
        }
        Spacer(Modifier.height(8.dp))
    }
    Carta(FondoEstanque) {
        FilaTitulo(R.drawable.ic_set_meal, "Acuático", "Bombas y humidificador", c.manualAcu)
        if (c.modoPorNodo) {
            Spacer(Modifier.height(8.dp))
            SegmentoModo(!c.manualAcu) { modelo.fijarAuto(NodoModo.Acuatico, it) }
        }
        Spacer(Modifier.height(8.dp))
        Mandos(
            habilitado = c.manualAcu,
            perilla = PerillaEstanque,
            pares = listOf(
                Mando("Bomba de filtrado", R.drawable.ic_water_pump, modelo.interruptores.bombaFiltro, ClaveInterruptor.BombaFiltro),
                Mando("Bomba de llenado", R.drawable.ic_water_pump, modelo.interruptores.bombaLlenado, ClaveInterruptor.BombaLlenado),
                Mando("Bomba de vaciado", R.drawable.ic_water_pump, modelo.interruptores.bombaVaciado, ClaveInterruptor.BombaVaciado),
                Mando("Humidificador", R.drawable.ic_air_freshener, modelo.interruptores.humidificador, ClaveInterruptor.Humidificador),
            ),
            alternar = modelo::alternar,
        )
    }
    Spacer(Modifier.height(8.dp))
    Carta(FondoAire) {
        FilaTitulo(R.drawable.ic_eco, "Ambiental", "Ventiladores y calefactor", c.manualAmb)
        if (c.modoPorNodo) {
            Spacer(Modifier.height(8.dp))
            SegmentoModo(c.manualAmb?.let { !it }) { auto ->
                if (c.manualAmb != null) modelo.fijarAuto(NodoModo.Ambiental, auto)
            }
        }
        Spacer(Modifier.height(8.dp))
        Mandos(
            habilitado = c.manualAmb == true,
            perilla = PerillaAire,
            pares = listOf(
                Mando("Ventilador de entrada", R.drawable.ic_mode_fan, modelo.interruptores.ventiladorEntrada, ClaveInterruptor.VentiladorEntrada),
                Mando("Ventilador de extracción", R.drawable.ic_mode_fan, modelo.interruptores.ventiladorExtraccion, ClaveInterruptor.VentiladorExtraccion),
                Mando("Calefactor", R.drawable.ic_mode_heat, modelo.interruptores.calentador, ClaveInterruptor.Calentador),
            ),
            alternar = modelo::alternar,
        )
    }
}

@Composable
private fun Pronostico(modelo: Modelo) {
    val fila = filaDe(modelo.enlace)
    var rango by remember { mutableStateOf(Rango.H6) }
    val ahora = ahoraDe(modelo.enlace)
    val serie = enRango(modelo.muestras, rango, ahora)
    val error = errorUnaHora(modelo.muestras, fila?.tAire, ahora)
    val hayConsigna = modelo.consignas.aireC != null
    Carta(FondoAire) {
        Rotulo(R.drawable.ic_eco, "Aire interior a +1 h", Sobre, 20, 18, marca = true)
        Spacer(Modifier.height(8.dp))
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Dato("Ahora", R.drawable.ic_thermostat, gradosCorto(fila?.tAire), "°C", Modifier.weight(1f))
            Dato(
                if (hayConsigna) "Sin consigna" else "Pronóstico",
                R.drawable.ic_trending_up,
                gradosCorto(fila?.tHat),
                "°C",
                Modifier.weight(1f),
            )
            if (hayConsigna) {
                Dato("Con consigna", R.drawable.ic_thermostat, gradosCorto(fila?.tHatSet), "°C", Modifier.weight(1f))
            } else {
                Dato("Último error", R.drawable.ic_schedule, error?.let { formato(it, 1) } ?: "—", "°C", Modifier.weight(1f))
            }
        }
        Tinta(
            if (hayConsigna) {
                "Hace 1 h, real menos estimado ${error?.let { formato(it, 1) } ?: "—"} °C"
            } else {
                "Hace 1 h, real menos estimado"
            },
            size = 12,
            color = SobreTenue,
        )
        Spacer(Modifier.height(8.dp))
        SelectorRango(rango) { rango = it }
        Spacer(Modifier.height(8.dp))
        Curva(
            serie.map { it.tAire },
            Naranja,
            punteada = serie.map { it.tHat },
            colorPunteada = PronosticoAire,
            punteada2 = if (hayConsigna) serie.map { it.tHatSet } else null,
            colorPunteada2 = PronosticoConsigna,
        )
        if (hayConsigna) {
            Leyenda(Naranja, "Aire medido", PronosticoAire, "Sin consigna", PronosticoConsigna, "Con consigna")
        } else {
            Leyenda(Naranja, "Aire medido", PronosticoAire, "Pronóstico a +1 h")
        }
    }
    Spacer(Modifier.height(8.dp))
    Carta(FondoExterior) {
        Rotulo(R.drawable.ic_wb_sunny, "Exterior", Sobre, 20, 18, marca = true)
        Spacer(Modifier.height(8.dp))
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Dato("Ahora", R.drawable.ic_thermostat, gradosCorto(fila?.tExt), "°C", Modifier.weight(1f))
            Dato("Hace ~1 h", R.drawable.ic_schedule, gradosCorto(fila?.tExtPrev), "°C", Modifier.weight(1f))
            Dato("Pronóstico", R.drawable.ic_trending_up, gradosCorto(fila?.tExtHat), "°C", Modifier.weight(1f))
        }
        Spacer(Modifier.height(8.dp))
        Curva(
            serie.map { it.tExt },
            ExtLinea,
            punteada = serie.map { it.tExtHat },
            colorPunteada = ExtClara,
        )
        Leyenda(ExtLinea, "Exterior medido", ExtClara, "Pronóstico a +1 h")
    }
}

@Composable
private fun Ajustes(modelo: Modelo) {
    val paleta = LocalPaleta.current
    var ip by remember { mutableStateOf(modelo.ipCasa) }
    Carta(null) {
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween, verticalAlignment = Alignment.CenterVertically) {
            Rotulo(R.drawable.ic_wifi, "Conexión", paleta.texto, 18, 18, marca = true)
            ChipEstado(modelo.enlace)
        }
        Spacer(Modifier.height(8.dp))
        Eleccion("Descubrir sola", "Punto de acceso y búsqueda en la red", R.drawable.ic_search, modelo.modoEnlace == ModoEnlace.Descubrir) {
            modelo.elegirEnlace(ModoEnlace.Descubrir, ip)
        }
        Eleccion("IP de la red de casa", "El celular y el acuático en la misma Wi-Fi", R.drawable.ic_home, modelo.modoEnlace == ModoEnlace.Casa) {
            modelo.elegirEnlace(ModoEnlace.Casa, ip)
        }
        Eleccion("Punto de acceso PT-ACUATICO", "Fija 192.168.4.1", R.drawable.ic_router, modelo.modoEnlace == ModoEnlace.Ap) {
            modelo.elegirEnlace(ModoEnlace.Ap, ip)
        }
        Spacer(Modifier.height(8.dp))
        Tinta("Dirección IPv4", size = 12, color = paleta.etiqueta)
        Spacer(Modifier.height(4.dp))
        BasicTextField(
            value = ip,
            onValueChange = { nuevo -> ip = nuevo.filter { it.isDigit() || it == '.' }.take(15) },
            textStyle = TextStyle(color = paleta.texto, fontSize = 16.sp, fontFamily = FuenteUi, fontFeatureSettings = "tnum"),
            singleLine = true,
            cursorBrush = SolidColor(paleta.acento),
            keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Decimal),
            modifier = Modifier
                .fillMaxWidth()
                .clip(RoundedCornerShape(12.dp))
                .background(paleta.tarjeta2)
                .padding(12.dp),
        )
        Spacer(Modifier.height(8.dp))
        Boton("Usar esta IP") { modelo.elegirEnlace(ModoEnlace.Casa, ip) }
        if (modelo.notaEnlace.isNotEmpty()) {
            Spacer(Modifier.height(6.dp))
            Tinta(modelo.notaEnlace, size = 13, color = paleta.aviso)
        }
    }
    Spacer(Modifier.height(8.dp))
    Carta(null) {
        Rotulo(R.drawable.ic_contrast, "Apariencia y lectura", paleta.texto, 18, 18, marca = true)
        Spacer(Modifier.height(8.dp))
        SelectorTexto(listOf("Oscuro", "Claro"), if (modelo.temaClaro) 1 else 0, sobreNodo = false) { indice ->
            modelo.elegirTema(indice == 1)
        }
        Spacer(Modifier.height(8.dp))
        FilaNota(R.drawable.ic_schedule, "Lecturas", "cada 1 s")
        FilaNota(R.drawable.ic_trending_up, "Muestra del pronóstico", "cada 2 min")
    }
}

@Composable
private fun Historial(modelo: Modelo) {
    val paleta = LocalPaleta.current
    Carta(null) {
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween, verticalAlignment = Alignment.CenterVertically) {
            Rotulo(R.drawable.ic_warning, "Eventos recientes", paleta.texto, 18, 16, marca = true)
            Tinta(
                when (modelo.total) {
                    0 -> "0"
                    1 -> "1 en total"
                    else -> "${modelo.total} en total"
                },
                size = 12,
                color = paleta.etiqueta,
            )
        }
        Spacer(Modifier.height(8.dp))
        Boton("Descargar Excel") { modelo.descargarHistorial() }
        if (modelo.notaHistorial.isNotEmpty()) {
            Spacer(Modifier.height(6.dp))
            Tinta(modelo.notaHistorial, size = 13, color = paleta.aviso)
        }
        if (modelo.historial.isEmpty()) {
            Spacer(Modifier.height(8.dp))
            Tinta("Aún no hay eventos en el teléfono.", size = 14, color = paleta.tenue)
        } else {
            Spacer(Modifier.height(8.dp))
            modelo.historial.forEach { evento ->
                val color = when {
                    evento.nodo.contains("mbient", ignoreCase = true) -> Naranja
                    evento.nodo.contains("xter", ignoreCase = true) -> ExtLinea
                    else -> Cian
                }
                Row(Modifier.fillMaxWidth().padding(vertical = 4.dp), verticalAlignment = Alignment.CenterVertically) {
                    Box(Modifier.width(3.dp).height(36.dp).background(color, RoundedCornerShape(2.dp)))
                    Spacer(Modifier.width(8.dp))
                    Column {
                        Tinta("${fechaHoraLocal(evento.epochMs)} · ${evento.nodo}", size = 12, color = paleta.etiqueta)
                        Tinta("${evento.que} · ${evento.valor}", size = 14)
                    }
                }
            }
        }
    }
}

@Composable
private fun Estanque(modelo: Modelo, ir: (Lugar) -> Unit) {
    val fila = filaDe(modelo.enlace)
    var rango by remember { mutableStateOf(Rango.H6) }
    val serie = enRango(modelo.muestras, rango, ahoraDe(modelo.enlace))
    val turb = fila?.turb?.let(::nivelTurbidez)
    Carta(FondoEstanque) {
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Dato("Agua", R.drawable.ic_thermostat, gradosCorto(fila?.tAgua), "°C", Modifier.weight(1f), bandaAgua(fila?.tAgua))
            Dato("Nivel", R.drawable.ic_waves, fila?.nivelMm?.let { formato(it, 0) } ?: "—", "mm", Modifier.weight(1f), bandaNivel(fila?.nivelMm, modelo.llenoMm))
            Dato(
                "Turbidez",
                R.drawable.ic_opacity,
                fila?.turb?.let { formato(it, 0) } ?: "—",
                "cuentas",
                Modifier.weight(1f),
                turb?.nivel,
            )
        }
        Spacer(Modifier.height(8.dp))
        NivelEstanque(fila?.nivelMm?.toFloat(), modelo.llenoMm)
        Spacer(Modifier.height(8.dp))
        BotonEnCarta("Set lleno") { modelo.fijarLleno() }
        if (modelo.notaNivel.isNotEmpty()) {
            Spacer(Modifier.height(4.dp))
            Tinta(modelo.notaNivel, size = 12, color = Sobre)
        }
        Spacer(Modifier.height(8.dp))
        BarraTurbidez(turb?.banda)
        Spacer(Modifier.height(8.dp))
        Consigna(
            "Espera antes de vaciar",
            R.drawable.ic_opacity,
            modelo.consignas.turbDrainMin.toString(),
            "min",
            1.0,
        ) { modelo.moverEsperaVaciado(it) }
        Spacer(Modifier.height(8.dp))
        SelectorRango(rango) { rango = it }
        Spacer(Modifier.height(8.dp))
        Tinta("Temperatura del agua", size = 13, color = SobreTenue)
        Curva(serie.map { it.tAgua }, Cian)
        Tinta("Nivel · 45 mm lleno, 99 mm vacío", size = 13, color = SobreTenue)
        Curva(serie.map { it.nivelMm }, AguaClara, invertir = true, eje = modelo.llenoMm.toDouble() to 99.0)
    }
    Spacer(Modifier.height(8.dp))
    Carta(FondoEstanque) {
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween, verticalAlignment = Alignment.CenterVertically) {
            Tinta("Modo de este nodo", size = 14, peso = FontWeight.SemiBold, color = Sobre)
            Badge(modelo.consignas.manualAcu)
        }
        Spacer(Modifier.height(8.dp))
        SegmentoModo(!modelo.consignas.manualAcu) { modelo.fijarAuto(NodoModo.Acuatico, it) }
        Spacer(Modifier.height(8.dp))
        Interruptor("Permitir humidificador", R.drawable.ic_air_freshener, modelo.consignas.humidEn, PerillaEstanque, true) {
            modelo.fijarHumidificador(it)
        }
        Boton("Ir a los mandos") { ir(Lugar.Control) }
    }
}

@Composable
private fun Capsula(modelo: Modelo) {
    val fila = filaDe(modelo.enlace)
    var rango by remember { mutableStateOf(Rango.H6) }
    val serie = enRango(modelo.muestras, rango, ahoraDe(modelo.enlace))
    Carta(FondoAire) {
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Dato("Aire", R.drawable.ic_thermostat, gradosCorto(fila?.tAire), "°C", Modifier.weight(1f))
            Dato("Humedad", R.drawable.ic_humidity_percentage, fila?.hPct?.let { formato(it, 0) } ?: "—", "%", Modifier.weight(1f))
            Dato("CO₂", R.drawable.ic_co2, fila?.co2Ppm?.let { formato(it, 0) } ?: "—", "ppm", Modifier.weight(1f))
        }
        if (!modelo.consignas.enlaceAmb && fila?.tAire == null) {
            Spacer(Modifier.height(4.dp))
            Tinta("Sin enlace", size = 12, color = SobreTenue)
        }
        Spacer(Modifier.height(8.dp))
        SelectorRango(rango) { rango = it }
        Spacer(Modifier.height(8.dp))
        Tinta("Temperatura del aire", size = 13, color = SobreTenue)
        Curva(serie.map { it.tAire }, Naranja)
        Tinta("Humedad", size = 13, color = SobreTenue)
        Curva(serie.map { it.hPct }, Color(0xFFE29E34))
        Tinta("CO₂", size = 13, color = SobreTenue)
        Curva(serie.map { it.co2Ppm }, Color(0xFFFFE9B3))
        Spacer(Modifier.height(4.dp))
        val seguir = modelo.seguirExteriorVisible()
        Consigna(
            "Consigna de aire",
            R.drawable.ic_thermostat,
            modelo.consignas.aireC?.let { formato(it, 1) } ?: "—",
            "°C",
            tenue = seguir,
        ) { modelo.moverAire(it) }
        BotonExterior(seguir) { modelo.alternarSeguirExterior() }
        Consigna("Consigna de humedad", R.drawable.ic_humidity_percentage, formato(modelo.consignas.humPct ?: 40.0, 0), "%", 1.0) {
            modelo.moverHumedad(it)
        }
    }
}

@Composable
private fun Exterior(modelo: Modelo) {
    val fila = filaDe(modelo.enlace)
    var rango by remember { mutableStateOf(Rango.H6) }
    val serie = enRango(modelo.muestras, rango, ahoraDe(modelo.enlace))
    Carta(FondoExterior) {
        Dato("Temperatura", R.drawable.ic_thermostat, gradosCorto(fila?.tExt), "°C", Modifier.fillMaxWidth())
        Spacer(Modifier.height(8.dp))
        SelectorRango(rango) { rango = it }
        Spacer(Modifier.height(8.dp))
        Curva(serie.map { it.tExt }, ExtLinea)
    }
}

@Composable
private fun Cabecera(lugar: Lugar, enlace: Enlace, volver: () -> Unit) {
    val paleta = LocalPaleta.current
    Row(
        Modifier.fillMaxWidth().padding(start = 16.dp, end = 16.dp, top = 4.dp, bottom = 8.dp),
        horizontalArrangement = Arrangement.SpaceBetween,
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Column(Modifier.weight(1f)) {
            if (lugar == Lugar.Inicio) {
                Tinta("PROYECTO DE TÍTULO", size = 10, peso = FontWeight.SemiBold, color = paleta.etiqueta, espaciado = 1.4f)
                Tinta("Bará", size = 28, marca = true)
                Tinta("Banco acuático · estación ambiental", size = 13, color = paleta.tenue)
            } else {
                Row(Modifier.clickable(onClick = volver), verticalAlignment = Alignment.CenterVertically) {
                    Tinta("‹", size = 18, color = paleta.acento)
                    Spacer(Modifier.width(4.dp))
                    Tinta("Volver", size = 14, color = paleta.acento)
                }
                Tinta(tituloDe(lugar), size = 24, marca = true)
            }
        }
        if (lugar == Lugar.Inicio || lugar == Lugar.Ajustes) ChipEstado(enlace)
    }
}

@Composable
private fun Barra(activa: Lugar, ir: (Lugar) -> Unit) {
    val paleta = LocalPaleta.current
    Row(
        Modifier.fillMaxWidth().height(62.dp).background(paleta.fondo),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        ItemNav("Inicio", R.drawable.ic_home, R.drawable.ic_home_fill, activa == Lugar.Inicio, Modifier.weight(1f)) { ir(Lugar.Inicio) }
        ItemNav("Control", R.drawable.ic_grid_view, R.drawable.ic_grid_view_fill, activa == Lugar.Control, Modifier.weight(1f)) { ir(Lugar.Control) }
        ItemNav("Pronóstico", R.drawable.ic_trending_up, R.drawable.ic_trending_up_fill, activa == Lugar.Pronostico, Modifier.weight(1f)) { ir(Lugar.Pronostico) }
        ItemNav("Ajustes", R.drawable.ic_settings, R.drawable.ic_settings_fill, activa == Lugar.Ajustes, Modifier.weight(1f)) { ir(Lugar.Ajustes) }
    }
}

@Composable
private fun ItemNav(nombre: String, icono: Int, iconoActivo: Int, activo: Boolean, modifier: Modifier, onClick: () -> Unit) {
    val paleta = LocalPaleta.current
    val color = if (activo) paleta.acento else paleta.etiqueta
    Column(
        modifier.clickable(onClick = onClick).padding(vertical = 6.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Glifo(if (activo) iconoActivo else icono, color, 22)
        Tinta(nombre, size = 11, color = color)
    }
}

@Composable
private fun Hero(
    nombre: String,
    icono: Int,
    valor: String,
    fondo: Brush,
    linea: Color,
    puntos: List<Double>,
    modifier: Modifier,
    onClick: () -> Unit,
) {
    Column(
        modifier
            .clip(Forma)
            .background(fondo)
            .clickable(onClick = onClick)
            .padding(10.dp),
    ) {
        Rotulo(icono, nombre.uppercase(Locale.forLanguageTag("es-CL")), SobreTenue, 13, 10, FontWeight.SemiBold, espaciado = 0.8f)
        Row(verticalAlignment = Alignment.Bottom) {
            Tinta(valor, size = 22, peso = FontWeight.SemiBold, color = Sobre)
            if (valor != "—") Tinta("°C", size = 12, color = SobreTenue)
        }
        Chispa(puntos.takeLast(36), linea)
    }
}

@Composable
private fun ModoTarjeta(nombre: String, icono: Int, manual: Boolean?, fondo: Brush, modifier: Modifier, onClick: () -> Unit) {
    Column(
        modifier.clip(Forma).background(fondo).clickable(onClick = onClick).padding(10.dp),
    ) {
        Rotulo(icono, nombre, SobreTenue, 14, 11)
        Spacer(Modifier.height(6.dp))
        Badge(manual)
    }
}

@Composable
private fun Teaser(fondo: Brush?, icono: Int, titulo: String, nota: String, onClick: () -> Unit) {
    val paleta = LocalPaleta.current
    val sobre = fondo != null
    Row(
        Modifier
            .fillMaxWidth()
            .clip(Forma)
            .then(if (fondo != null) Modifier.background(fondo) else Modifier.background(paleta.tarjeta))
            .border(1.dp, if (sobre) Sobre.copy(alpha = 0.32f) else paleta.borde, Forma)
            .clickable(onClick = onClick)
            .padding(14.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Column(Modifier.weight(1f)) {
            Rotulo(icono, titulo, if (sobre) Sobre else paleta.texto, 18, 16, marca = true)
            Spacer(Modifier.height(4.dp))
            Tinta(nota, size = 13, color = if (sobre) SobreTenue else paleta.tenue)
        }
        Tinta("›", size = 22, color = if (sobre) Sobre else paleta.acento)
    }
}

@Composable
private fun Carta(fondo: Brush?, contenido: @Composable () -> Unit) {
    val paleta = LocalPaleta.current
    Column(
        Modifier
            .fillMaxWidth()
            .clip(Forma)
            .then(if (fondo != null) Modifier.background(fondo) else Modifier.background(paleta.tarjeta))
            .border(1.dp, if (fondo != null) Sobre.copy(alpha = 0.32f) else paleta.borde, Forma)
            .padding(14.dp),
    ) { contenido() }
}

@Composable
private fun FilaTitulo(icono: Int, titulo: String, sub: String, manual: Boolean?) {
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween, verticalAlignment = Alignment.CenterVertically) {
        Column(Modifier.weight(1f)) {
            Rotulo(icono, titulo, Sobre, 20, 18, marca = true)
            Tinta(sub, size = 12, color = SobreTenue)
        }
        Badge(manual)
    }
}

@Composable
private fun Badge(manual: Boolean?) {
    val paleta = LocalPaleta.current
    val (texto, color) = when (manual) {
        true -> "Manual" to paleta.aviso
        false -> "Auto" to paleta.ok
        null -> "—" to SobreTenue
    }
    Box(
        Modifier
            .background(Color.Black.copy(alpha = 0.28f), RoundedCornerShape(999.dp))
            .padding(horizontal = 8.dp, vertical = 3.dp),
    ) {
        Tinta(texto, size = 11, peso = FontWeight.SemiBold, color = color)
    }
}

@Composable
private fun SegmentoModo(enAuto: Boolean?, onAuto: (Boolean) -> Unit) {
    val paleta = LocalPaleta.current
    Row(
        Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(12.dp))
            .background(Color.Black.copy(alpha = 0.18f))
            .padding(3.dp)
            .semantics { contentDescription = "Modo del nodo" },
    ) {
        OpcionModo("Auto", enAuto == true, paleta.ok, Modifier.weight(1f)) { if (enAuto != null) onAuto(true) }
        OpcionModo("Manual", enAuto == false, paleta.aviso, Modifier.weight(1f)) { if (enAuto != null) onAuto(false) }
    }
}

@Composable
private fun OpcionModo(texto: String, activo: Boolean, color: Color, modifier: Modifier, onClick: () -> Unit) {
    Box(
        modifier
            .clip(RoundedCornerShape(10.dp))
            .background(if (activo) color.copy(alpha = 0.28f) else Color.Transparent)
            .clickable(onClick = onClick)
            .padding(vertical = 8.dp),
        contentAlignment = Alignment.Center,
    ) {
        Tinta(texto, size = 13, peso = FontWeight.SemiBold, color = if (activo) color else SobreTenue)
    }
}

private data class Mando(val nombre: String, val icono: Int, val encendido: Boolean, val clave: ClaveInterruptor)

@Composable
private fun Mandos(habilitado: Boolean, perilla: Color, pares: List<Mando>, alternar: (ClaveInterruptor) -> Unit) {
    pares.forEach { mando ->
        Interruptor(mando.nombre, mando.icono, mando.encendido, perilla, habilitado) { alternar(mando.clave) }
    }
}

@Composable
private fun Interruptor(
    nombre: String,
    icono: Int,
    encendido: Boolean,
    perilla: Color,
    habilitado: Boolean,
    onCambio: (Boolean) -> Unit,
) {
    val base = Modifier
        .fillMaxWidth()
        .padding(bottom = 8.dp)
        .heightIn(min = 48.dp)
        .clip(RoundedCornerShape(12.dp))
        .background(Color.Black.copy(alpha = 0.18f))
        .alpha(if (habilitado) 1f else 0.72f)
    val fila = if (habilitado) {
        base.toggleable(value = encendido, role = Role.Switch, onValueChange = onCambio)
    } else {
        base
    }
    Row(fila.padding(horizontal = 12.dp, vertical = 8.dp), horizontalArrangement = Arrangement.SpaceBetween, verticalAlignment = Alignment.CenterVertically) {
        Column {
            Rotulo(icono, nombre, Sobre, 16, 14)
            Tinta(if (encendido) "Encendido" else "Apagado", size = 12, color = SobreTenue)
        }
        Perilla(encendido, perilla)
    }
}

@Composable
private fun Perilla(encendido: Boolean, color: Color) {
    Box(
        Modifier
            .size(width = 48.dp, height = 28.dp)
            .clip(RoundedCornerShape(999.dp))
            .background(if (encendido) Sobre else Color.Black.copy(alpha = 0.28f)),
    ) {
        Box(
            Modifier
                .padding(3.dp)
                .size(22.dp)
                .align(if (encendido) Alignment.CenterEnd else Alignment.CenterStart)
                .clip(RoundedCornerShape(11.dp))
                .background(if (encendido) color else Sobre),
        )
    }
}

@Composable
private fun NivelEstanque(mm: Float?, llenoMm: Int) {
    val fraccion = mm?.let { fraccionDeNivel(it, llenoMm) }
    Row(verticalAlignment = Alignment.CenterVertically) {
        Box(
            Modifier
                .size(width = 56.dp, height = 88.dp)
                .clip(RoundedCornerShape(topStart = 10.dp, topEnd = 10.dp, bottomStart = 16.dp, bottomEnd = 16.dp))
                .border(2.dp, Sobre.copy(alpha = 0.9f), RoundedCornerShape(topStart = 10.dp, topEnd = 10.dp, bottomStart = 16.dp, bottomEnd = 16.dp))
                .background(Color.Black.copy(alpha = 0.18f)),
        ) {
            if (fraccion != null && fraccion > 0f) {
                Box(
                    Modifier
                        .align(Alignment.BottomStart)
                        .fillMaxWidth()
                        .fillMaxHeight(fraccion)
                        .background(Brush.verticalGradient(listOf(AguaClara, Color(0xFF147F92)))),
                )
            }
            if (mm == null) {
                Box(Modifier.align(Alignment.Center)) { Tinta("—", size = 22, color = Sobre) }
            }
        }
        Spacer(Modifier.width(12.dp))
        Column {
            Tinta("Distancia", size = 13, color = Sobre)
            Tinta(mm?.let { "${formato(it.toDouble(), 0)} mm" } ?: "—", size = 28, peso = FontWeight.SemiBold, color = Sobre)
            Tinta(mm?.let { "${porcentajeNivel(it, llenoMm)} %" } ?: "—", size = 13, color = Sobre)
            Tinta("Lleno $llenoMm mm · vacío 99 mm", size = 13, color = SobreTenue)
        }
    }
}

@Composable
private fun BarraTurbidez(banda: String?) {
    Row(Modifier.fillMaxWidth().height(8.dp).clip(RoundedCornerShape(4.dp))) {
        Box(Modifier.weight(1f).fillMaxHeight().background(if (banda == "turbia") Color(0xFFF08A86) else Sobre.copy(alpha = 0.25f)))
        Box(Modifier.weight(1f).fillMaxHeight().background(if (banda == "media") Color(0xFFF3D48A) else Sobre.copy(alpha = 0.25f)))
        Box(Modifier.weight(1f).fillMaxHeight().background(if (banda == "baja") Color(0xFFC5E6A0) else Sobre.copy(alpha = 0.25f)))
        Box(Modifier.weight(1f).fillMaxHeight().background(if (banda == "limpia") Color(0xFF9BE8A8) else Sobre.copy(alpha = 0.25f)))
    }
}

@Composable
private fun Consigna(
    nombre: String,
    icono: Int,
    valor: String,
    unidad: String,
    paso: Double = 0.5,
    tenue: Boolean = false,
    onDelta: (Double) -> Unit,
) {
    Column(Modifier.fillMaxWidth().padding(vertical = 6.dp).alpha(if (tenue) 0.55f else 1f)) {
        Rotulo(icono, nombre, SobreTenue, 14, 13)
        Spacer(Modifier.height(6.dp))
        Row(verticalAlignment = Alignment.CenterVertically) {
            Paso("−") { onDelta(-paso) }
            Spacer(Modifier.width(8.dp))
            Tinta(valor, size = 28, peso = FontWeight.SemiBold, color = Sobre)
            Spacer(Modifier.width(4.dp))
            Tinta(unidad, color = SobreTenue)
            Spacer(Modifier.width(8.dp))
            Paso("+") { onDelta(paso) }
        }
    }
}

@Composable
private fun BotonExterior(activo: Boolean, onClick: () -> Unit) {
    Column(Modifier.fillMaxWidth().padding(bottom = 6.dp)) {
        Box(
            Modifier
                .fillMaxWidth()
                .clip(RoundedCornerShape(12.dp))
                .background(if (activo) AireClara else Color.Black.copy(alpha = 0.22f))
                .clickable(onClick = onClick)
                .padding(vertical = 12.dp),
            contentAlignment = Alignment.Center,
        ) {
            Tinta("Acercar al exterior", peso = FontWeight.SemiBold, color = if (activo) Color(0xFF4E2E0E) else Sobre)
        }
        Spacer(Modifier.height(4.dp))
        Tinta(
            if (activo) "Activo · el aire se acerca al exterior" else "Usa la consigna numérica",
            size = 12,
            color = SobreTenue,
        )
    }
}

@Composable
private fun Paso(texto: String, onClick: () -> Unit) {
    Box(
        Modifier.size(40.dp).clip(RoundedCornerShape(12.dp)).background(Color.Black.copy(alpha = 0.22f)).clickable(onClick = onClick),
        contentAlignment = Alignment.Center,
    ) {
        Tinta(texto, size = 20, color = Sobre)
    }
}

@Composable
private fun Dato(etiqueta: String, icono: Int, valor: String, unidad: String, modifier: Modifier, hint: String? = null) {
    Column(modifier) {
        Rotulo(icono, etiqueta, SobreTenue, 13, 11)
        Row(verticalAlignment = Alignment.Bottom) {
            Tinta(valor, size = if (valor.length > 6) 16 else 22, peso = FontWeight.SemiBold, color = Sobre)
            if (unidad.isNotEmpty() && valor != "—") {
                Spacer(Modifier.width(2.dp))
                Tinta(unidad, size = 11, color = SobreTenue)
            }
        }
        if (hint != null) Tinta(hint, size = 11, color = SobreTenue)
    }
}

@Composable
private fun SelectorRango(actual: Rango, onCambio: (Rango) -> Unit) {
    SelectorTexto(Rango.entries.map { it.etiqueta }, Rango.entries.indexOf(actual)) { onCambio(Rango.entries[it]) }
}

@Composable
private fun SelectorTexto(opciones: List<String>, indice: Int, sobreNodo: Boolean = true, onClick: (Int) -> Unit) {
    val paleta = LocalPaleta.current
    val pista = if (sobreNodo) Color.Black.copy(alpha = 0.18f) else paleta.tarjeta2
    val inactivo = if (sobreNodo) SobreTenue else paleta.tenue
    Row(
        Modifier.fillMaxWidth().clip(RoundedCornerShape(999.dp)).background(pista).padding(3.dp),
    ) {
        opciones.forEachIndexed { i, texto ->
            val activo = i == indice
            Box(
                Modifier
                    .weight(1f)
                    .clip(RoundedCornerShape(999.dp))
                    .background(if (activo) paleta.acento else Color.Transparent)
                    .clickable { onClick(i) }
                    .padding(vertical = 6.dp),
                contentAlignment = Alignment.Center,
            ) {
                Tinta(texto, size = 12, peso = FontWeight.SemiBold, color = if (activo) Sobre else inactivo)
            }
        }
    }
}

@Composable
private fun Curva(
    valores: List<Double?>,
    color: Color,
    invertir: Boolean = false,
    eje: Pair<Double, Double>? = null,
    punteada: List<Double?>? = null,
    colorPunteada: Color = color,
    punteada2: List<Double?>? = null,
    colorPunteada2: Color = color,
) {
    val paleta = LocalPaleta.current
    val hay = valores.count { it != null } + (punteada?.count { it != null } ?: 0) + (punteada2?.count { it != null } ?: 0)
    if (hay < 2) {
        Tinta("Sin historial todavía", size = 13, color = paleta.tenue)
        return
    }
    Canvas(Modifier.fillMaxWidth().height(84.dp)) {
        if (size.width <= 0f) return@Canvas
        val nums = ArrayList<Double>()
        valores.forEach { if (it != null) nums.add(it) }
        punteada?.forEach { if (it != null) nums.add(it) }
        punteada2?.forEach { if (it != null) nums.add(it) }
        val min = eje?.first ?: nums.minOf { it }
        val max = eje?.second ?: nums.maxOf { it }
        val span = (max - min).takeIf { it > 1e-6 } ?: 1.0
        fun dibujar(serie: List<Double?>, tinta: Color, dash: Boolean) {
            val path = Path()
            var abierto = false
            val n = (serie.size - 1).coerceAtLeast(1)
            serie.forEachIndexed { i, valor ->
                if (valor == null) {
                    abierto = false
                    return@forEachIndexed
                }
                val x = i.toFloat() / n * size.width
                val t = ((valor - min) / span).toFloat().coerceIn(0f, 1f)
                val y = if (invertir) t * size.height else (1f - t) * size.height
                if (!abierto) {
                    path.moveTo(x, y)
                    abierto = true
                } else {
                    path.lineTo(x, y)
                }
            }
            val estilo = if (dash) {
                val trazo = if (serie === punteada2) floatArrayOf(4f, 6f) else floatArrayOf(10f, 7f)
                Stroke(width = 1.6.dp.toPx(), cap = StrokeCap.Round, pathEffect = PathEffect.dashPathEffect(trazo))
            } else {
                Stroke(width = 2.dp.toPx(), cap = StrokeCap.Round)
            }
            drawPath(path, tinta, style = estilo)
        }
        dibujar(valores, color, false)
        if (punteada != null) dibujar(punteada, colorPunteada, true)
        if (punteada2 != null) dibujar(punteada2, colorPunteada2, true)
    }
}

@Composable
private fun Chispa(puntos: List<Double>, color: Color) {
    if (puntos.size < 2) {
        Spacer(Modifier.height(22.dp))
        return
    }
    Canvas(Modifier.fillMaxWidth().height(22.dp)) {
        val min = puntos.minOf { it }
        val max = puntos.maxOf { it }
        val span = (max - min).takeIf { it > 1e-6 } ?: 1.0
        val path = Path()
        puntos.forEachIndexed { i, valor ->
            val x = i.toFloat() / (puntos.size - 1) * size.width
            val y = (1f - ((valor - min) / span).toFloat()) * size.height
            if (i == 0) path.moveTo(x, y) else path.lineTo(x, y)
        }
        drawPath(path, color, style = Stroke(width = 1.6.dp.toPx(), cap = StrokeCap.Round))
    }
}

@Composable
private fun Leyenda(a: Color, na: String, b: Color, nb: String, c: Color? = null, nc: String? = null) {
    Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
        PuntoLeyenda(a, na)
        PuntoLeyenda(b, nb)
        if (c != null && nc != null) PuntoLeyenda(c, nc)
    }
}

@Composable
private fun PuntoLeyenda(color: Color, texto: String) {
    Row(verticalAlignment = Alignment.CenterVertically) {
        Box(Modifier.size(8.dp).clip(RoundedCornerShape(4.dp)).background(color))
        Spacer(Modifier.width(4.dp))
        Tinta(texto, size = 11, color = SobreTenue)
    }
}

@Composable
private fun Eleccion(titulo: String, detalle: String, icono: Int, activo: Boolean, onClick: () -> Unit) {
    val paleta = LocalPaleta.current
    Row(
        Modifier
            .fillMaxWidth()
            .padding(vertical = 4.dp)
            .clip(RoundedCornerShape(12.dp))
            .background(if (activo) paleta.tarjeta2 else Color.Transparent)
            .clickable(onClick = onClick)
            .padding(8.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Box(
            Modifier
                .size(18.dp)
                .border(2.dp, if (activo) paleta.acento else paleta.etiqueta, RoundedCornerShape(9.dp)),
            contentAlignment = Alignment.Center,
        ) {
            if (activo) Box(Modifier.size(8.dp).clip(RoundedCornerShape(4.dp)).background(paleta.acento))
        }
        Spacer(Modifier.width(10.dp))
        Column {
            Rotulo(icono, titulo, paleta.texto, 16, 14)
            Tinta(detalle, size = 12, color = paleta.tenue)
        }
    }
}

@Composable
private fun FilaNota(icono: Int, nombre: String, valor: String) {
    val paleta = LocalPaleta.current
    Row(Modifier.fillMaxWidth().padding(vertical = 4.dp), horizontalArrangement = Arrangement.SpaceBetween) {
        Rotulo(icono, nombre, paleta.tenue, 14, 13, FontWeight.Normal)
        Tinta(valor, size = 13, color = paleta.texto)
    }
}

@Composable
private fun BotonEnCarta(texto: String, onClick: () -> Unit) {
    Box(
        Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(12.dp))
            .background(Color.Black.copy(alpha = 0.22f))
            .clickable(onClick = onClick)
            .padding(vertical = 12.dp),
        contentAlignment = Alignment.Center,
    ) {
        Tinta(texto, peso = FontWeight.SemiBold, color = Sobre)
    }
}

@Composable
private fun Boton(texto: String, onClick: () -> Unit) {
    val paleta = LocalPaleta.current
    Box(
        Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(12.dp))
            .background(paleta.tarjeta2)
            .clickable(onClick = onClick)
            .padding(vertical = 12.dp),
        contentAlignment = Alignment.Center,
    ) {
        Tinta(texto, peso = FontWeight.SemiBold, color = paleta.acento)
    }
}

@Composable
private fun AvisoBanner(titulo: String, cuerpo: String, onClick: () -> Unit) {
    val paleta = LocalPaleta.current
    Column(
        Modifier
            .fillMaxWidth()
            .clip(Forma)
            .background(paleta.aviso.copy(alpha = 0.16f))
            .clickable(onClick = onClick)
            .padding(12.dp),
    ) {
        Rotulo(R.drawable.ic_warning, titulo, paleta.aviso, 16, 14)
        if (cuerpo.isNotEmpty()) Tinta(cuerpo, size = 13, color = paleta.texto)
    }
}

@Composable
private fun EstadoIcono(icono: Int, mensaje: String, accion: String, onClick: () -> Unit) {
    val paleta = LocalPaleta.current
    Column(Modifier.fillMaxWidth().padding(top = 48.dp), horizontalAlignment = Alignment.CenterHorizontally) {
        Glifo(icono, paleta.acento, 32)
        Spacer(Modifier.height(12.dp))
        Tinta(mensaje, size = 16, color = paleta.texto)
        Spacer(Modifier.height(16.dp))
        Boton(accion, onClick)
    }
}

@Composable
private fun Chip(icono: Int, texto: String, color: Color) {
    Row(
        Modifier
            .clip(RoundedCornerShape(999.dp))
            .background(LocalPaleta.current.tarjeta)
            .padding(horizontal = 10.dp, vertical = 4.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Glifo(icono, color, 14)
        Spacer(Modifier.width(6.dp))
        Tinta(texto, size = 12, color = color)
    }
}

@Composable
private fun ChipEstado(enlace: Enlace) {
    val paleta = LocalPaleta.current
    val (texto, color) = when (enlace) {
        is Enlace.EnVivo -> "En vivo" to paleta.ok
        is Enlace.Buscando -> "Buscando" to paleta.aviso
        is Enlace.SinRespuesta -> "Sin respuesta" to paleta.aviso
    }
    Chip(if (enlace is Enlace.EnVivo) R.drawable.ic_wifi else R.drawable.ic_wifi_off, texto, color)
}

@Composable
private fun Glifo(id: Int, color: Color, tam: Int) {
    Image(
        painter = painterResource(id),
        contentDescription = null,
        modifier = Modifier.size(tam.dp),
        colorFilter = ColorFilter.tint(color),
    )
}

@Composable
private fun Rotulo(
    icono: Int,
    texto: String,
    color: Color,
    tam: Int,
    size: Int,
    peso: FontWeight = FontWeight.SemiBold,
    marca: Boolean = false,
    espaciado: Float = 0f,
) {
    Row(verticalAlignment = Alignment.CenterVertically) {
        Glifo(icono, color, tam)
        Spacer(Modifier.width(6.dp))
        Tinta(texto, size = size, peso = peso, color = color, marca = marca, espaciado = espaciado)
    }
}

@Composable
private fun Tinta(
    texto: String,
    modifier: Modifier = Modifier,
    size: Int = 16,
    peso: FontWeight = FontWeight.Normal,
    color: Color? = null,
    marca: Boolean = false,
    espaciado: Float = 0f,
) {
    val paleta = LocalPaleta.current
    BasicText(
        text = texto,
        modifier = modifier,
        style = TextStyle(
            color = color ?: paleta.texto,
            fontSize = size.sp,
            fontWeight = peso,
            fontFamily = if (marca) FuenteMarca else FuenteUi,
            letterSpacing = when {
                marca -> 0.sp
                espaciado > 0f -> espaciado.sp
                else -> TextUnit.Unspecified
            },
            fontFeatureSettings = if (marca) "liga, clig, calt, dlig" else "tnum",
        ),
    )
}

@Composable
private fun BarrasSistema(paleta: Paleta) {
    val view = LocalView.current
    val claro = paleta.claro
    SideEffect {
        val ventana = view.context.buscarActividad()?.window ?: return@SideEffect
        val color = paleta.fondo.toArgb()
        @Suppress("DEPRECATION")
        ventana.statusBarColor = color
        @Suppress("DEPRECATION")
        ventana.navigationBarColor = color
        if (Build.VERSION.SDK_INT >= 30) {
            val máscara = WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS or
                WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS
            ventana.insetsController?.setSystemBarsAppearance(if (claro) máscara else 0, máscara)
        }
    }
}

private fun Context.buscarActividad(): Activity? {
    var actual: Context = this
    while (actual is ContextWrapper) {
        if (actual is Activity) return actual
        actual = actual.baseContext
    }
    return null
}

private fun pestana(lugar: Lugar): Lugar = when (lugar) {
    Lugar.Control -> Lugar.Control
    Lugar.Pronostico -> Lugar.Pronostico
    Lugar.Ajustes -> Lugar.Ajustes
    Lugar.Inicio, Lugar.Historial, Lugar.Estanque, Lugar.Capsula, Lugar.Exterior -> Lugar.Inicio
}

private fun tituloDe(lugar: Lugar): String = when (lugar) {
    Lugar.Inicio -> "Inicio"
    Lugar.Control -> "Control"
    Lugar.Pronostico -> "Pronóstico"
    Lugar.Ajustes -> "Ajustes"
    Lugar.Historial -> "Historial"
    Lugar.Estanque -> "Estanque"
    Lugar.Capsula -> "Cápsula"
    Lugar.Exterior -> "Exterior"
}

private fun filaDe(enlace: Enlace): Fila? = when (enlace) {
    is Enlace.EnVivo -> enlace.fila
    is Enlace.SinRespuesta -> enlace.ultima
    is Enlace.Buscando -> null
}

private fun ahoraDe(enlace: Enlace): Long = when (enlace) {
    is Enlace.EnVivo -> enlace.fila.epochMs
    is Enlace.SinRespuesta -> enlace.ultima?.epochMs ?: System.currentTimeMillis()
    is Enlace.Buscando -> System.currentTimeMillis()
}

private fun enRango(muestras: List<Muestra>, rango: Rango, ahora: Long): List<Muestra> {
    return muestras.filter { ahora - it.epochMs <= rango.ms && ahora - it.epochMs >= 0 }
}

private fun errorUnaHora(muestras: List<Muestra>, aire: Double?, ahora: Long): Double? {
    if (aire == null) return null
    val objetivo = ahora - 3_600_000L
    val previa = muestras.minByOrNull { abs(it.epochMs - objetivo) } ?: return null
    if (abs(previa.epochMs - objetivo) > 600_000L) return null
    val estimado = previa.tHat ?: return null
    return aire - estimado
}

private fun textoEstanque(modelo: Modelo, fila: Fila?): String {
    if (modelo.consignas.runAcu == "FAIL_SAFE") return "Nivel — · bombas apagadas"
    val nivel = fila?.nivelMm?.let { "${formato(it, 0)} mm" } ?: "—"
    val turb = fila?.turb?.let { nivelTurbidez(it).nivel } ?: "sin dato"
    val ciclo = textoCiclo(modelo.consignas.cycle)
    return if (ciclo.isEmpty()) "$nivel · turbidez $turb" else "$nivel · turbidez $turb · $ciclo"
}

private fun textoCapsula(modelo: Modelo): String {
    val consigna = modelo.consignas.aireC?.let { formato(it, 1) } ?: "—"
    if (modelo.seguirExteriorVisible()) return "Acercando al exterior · consigna $consigna °C"
    val prendido = modelo.interruptores.ventiladorEntrada ||
        modelo.interruptores.ventiladorExtraccion ||
        modelo.interruptores.calentador
    val mandos = if (prendido) "hay mandos encendidos" else "ventiladores y calefactor apagados"
    return "Consigna $consigna °C · $mandos"
}

private fun textoPronostico(fila: Fila?, hayConsigna: Boolean): String {
    val normal = "Aire ${gradosCorto(fila?.tHat)} °C"
    if (!hayConsigna) return "$normal · exterior ${gradosCorto(fila?.tExtHat)} °C"
    return "$normal · con consigna ${gradosCorto(fila?.tHatSet)} °C"
}

private fun textoAvisos(modelo: Modelo): String {
    val ultimo = modelo.historial.firstOrNull()?.que
    return when (modelo.total) {
        0 -> "Aún no hay eventos"
        1 -> if (ultimo == null) "1 evento" else "1 evento · último: $ultimo"
        else -> if (ultimo == null) "${modelo.total} eventos" else "${modelo.total} eventos · último: $ultimo"
    }
}

private fun textoCiclo(cycle: String): String = when (cycle) {
    "FILTERING" -> "filtrando"
    "DRAINING" -> "vaciando"
    "REFILLING" -> "rellenando"
    "IDLE" -> "en reposo"
    "" -> ""
    else -> cycle.lowercase(Locale.forLanguageTag("es-CL"))
}

private fun bandaAgua(celsius: Double?): String? = when {
    celsius == null -> null
    celsius < 24.0 -> "Fría"
    celsius > 26.0 -> "Caliente"
    else -> "Adecuada"
}

private fun bandaNivel(mm: Double?, llenoMm: Int): String? = when {
    mm == null -> null
    mm >= 99.0 -> "Vacío"
    mm <= llenoMm -> "Lleno"
    else -> "Medio"
}

private fun gradosCorto(valor: Double?): String = valor?.let { formato(it, 1) } ?: "—"

private fun horaDe(fila: Fila?): String = fila?.let { fechaHoraLocal(it.epochMs) } ?: ""

private fun formato(valor: Double, decimales: Int): String {
    val patron = if (decimales == 0) "%.0f" else "%.1f"
    return String.format(Locale.forLanguageTag("es-CL"), patron, valor)
}
