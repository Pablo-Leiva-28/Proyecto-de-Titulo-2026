package cl.titulo.bancoacuatico

import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.border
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
import androidx.compose.foundation.verticalScroll
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import java.util.Locale

private val Fondo = Color(0xFF072838)
private val Texto = Color(0xFFF7FDFF)
private val Tenue = Color(0xC7F7FDFF)
private val Aviso = Color(0xFFFFE9B3)
private val Cian = Color(0xFF2EC6D6)
private val PerillaEstanque = Color(0xFF0B6774)
private val PerillaAire = Color(0xFF8D4F0C)
private val FormaCarta = RoundedCornerShape(28.dp)
private val FondoEstanque = Brush.linearGradient(
    listOf(Color(0xC73EC6D0), Color(0xCC168496), Color(0xE00C6074))
)
private val FondoAire = Brush.linearGradient(
    listOf(Color(0xCCE29E34), Color(0xD6945C1C), Color(0xE64E2E0E))
)
private val FondoExterior = Brush.linearGradient(
    listOf(Color(0xCC6FA3B8), Color(0xD8487488), Color(0xE62B4C5C))
)

@Composable
fun Pantalla(modelo: Modelo) {
    val enlace = modelo.enlace
    val interruptores = modelo.interruptores

    Column(
        Modifier
            .fillMaxSize()
            .background(Fondo)
            .windowInsetsPadding(WindowInsets.systemBars)
            .verticalScroll(rememberScrollState())
            .padding(14.dp)
    ) {
        Tinta("Proyecto de título", size = 12, color = Tenue, peso = FontWeight.SemiBold)
        Tinta("Banco acuático", size = 28, peso = FontWeight.SemiBold)
        Spacer(Modifier.height(6.dp))
        Tinta(
            "Las lecturas salen del nodo acuático. Un actuador se muestra solo mientras está encendido.",
            size = 14,
            color = Aviso,
        )
        Spacer(Modifier.height(10.dp))
        AvisoEnlace(enlace)
        Spacer(Modifier.height(14.dp))
        Interruptor("Modo manual", modelo.consignas.manual, Cian) { modelo.fijarManual(it) }
        Tinta(
            "En manual la app fuerza cada actuador y pisa el automático. En automático manda el nodo.",
            size = 13,
            color = Tenue,
        )
        Spacer(Modifier.height(14.dp))
        CartaExterior(enlace)
        Spacer(Modifier.height(14.dp))
        CartaAire(
            enlace,
            interruptores,
            modelo.consignas,
            modelo::alternar,
            modelo::moverAire,
            modelo::moverHumedad,
            modelo::fijarHumidificador,
        )
        Spacer(Modifier.height(14.dp))
        CartaEstanque(enlace, interruptores, modelo.consignas, modelo::alternar)
        Spacer(Modifier.height(14.dp))
        Historial(modelo.total, modelo.historial, modelo.notaHistorial, modelo::descargarHistorial)
        Spacer(Modifier.height(12.dp))
    }
}

@Composable
private fun AvisoEnlace(enlace: Enlace) {
    val (texto, color) = when (enlace) {
        is Enlace.Buscando -> "Buscando el nodo acuático en PT-ACUATICO…" to Aviso
        is Enlace.EnVivo -> "Recibiendo lecturas del nodo acuático" to Color(0xFFDFF9FB)
        is Enlace.SinRespuesta -> enlace.mensaje to Aviso
    }
    Box(
        Modifier
            .fillMaxWidth()
            .background(Color.White.copy(alpha = 0.08f), RoundedCornerShape(16.dp))
            .padding(12.dp)
    ) {
        Tinta(texto, size = 15, peso = FontWeight.SemiBold, color = color)
    }
}

private fun insigniaExterior(enlace: Enlace, tExt: Double?): String {
    return when (enlace) {
        is Enlace.EnVivo -> if (tExt != null) "En vivo" else "Sin dato"
        is Enlace.SinRespuesta -> if (tExt != null) "Sin respuesta" else "Sin dato"
        is Enlace.Buscando -> "Sin dato"
    }
}

private fun estadoExterior(enlace: Enlace, tExt: Double?): String {
    return when (enlace) {
        is Enlace.EnVivo -> if (tExt != null) "En recepción" else "Sin dato"
        is Enlace.SinRespuesta -> "Sin respuesta"
        is Enlace.Buscando -> "Buscando"
    }
}

@Composable
private fun CartaExterior(enlace: Enlace) {
    val fila = when (enlace) {
        is Enlace.EnVivo -> enlace.fila
        is Enlace.SinRespuesta -> enlace.ultima
        is Enlace.Buscando -> null
    }
    val tExt = fila?.tExt
    val insignia = insigniaExterior(enlace, tExt)
    val estado = estadoExterior(enlace, tExt)
    val activo = enlace is Enlace.EnVivo && tExt != null
    Carta(FondoExterior) {
        Cabecera("Exterior", "Nodo exterior", estado, activo, Color(0xFF8EC5D4))
        Metrica("Temperatura exterior", insignia, tExt?.let { formato(it, 1) }, "°C")
        Tinta(
            if (tExt == null) {
                "Sin lectura fresca del tercer nodo. Si está encendido, espera unos segundos o revisa el enlace."
            } else {
                "La mide el tercer nodo, fuera de la cápsula."
            },
            size = 13,
            color = Tenue,
        )
    }
}

@Composable
private fun CartaAire(
    enlace: Enlace,
    interruptores: Interruptores,
    consignas: Consignas,
    alternar: (ClaveInterruptor) -> Unit,
    moverAire: (Double) -> Unit,
    moverHumedad: (Double) -> Unit,
    fijarHumidificador: (Boolean) -> Unit,
) {
    val fila = when (enlace) {
        is Enlace.EnVivo -> enlace.fila
        is Enlace.SinRespuesta -> enlace.ultima
        is Enlace.Buscando -> null
    }
    val insignia = when (enlace) {
        is Enlace.EnVivo -> "En vivo"
        is Enlace.SinRespuesta -> if (enlace.ultima == null) "Sin dato" else "Sin respuesta"
        is Enlace.Buscando -> "Sin dato"
    }
    val estado = when (enlace) {
        is Enlace.EnVivo -> "En recepción"
        is Enlace.SinRespuesta -> "Sin respuesta"
        is Enlace.Buscando -> "Buscando"
    }
    Carta(FondoAire) {
        Cabecera("Aire", "Nodo ambiental", estado, enlace is Enlace.EnVivo, Color(0xFFF08C18))
        Metrica("Temperatura", insignia, fila?.tAire?.let { formato(it, 1) }, "°C")
        Metrica("Humedad", insignia, fila?.hPct?.let { formato(it, 0) }, "%")
        Metrica("CO₂", insignia, fila?.co2Ppm?.let { formato(it, 0) }, "ppm")
        ConsignaTemp("Consigna de temperatura", consignas.aireC, PerillaAire, moverAire)
        ConsignaHum(consignas.humPct, PerillaAire, moverHumedad)
        Interruptor("Humidificador", consignas.humidEn, PerillaAire, fijarHumidificador)
        Tinta(
            "Apagado deja la salida en bajo, en automático y en manual. Encendido la usa solo si la humedad válida está bajo la consigna.",
            size = 13,
            color = Tenue,
        )
        ActuadoresOMandos(
            manual = consignas.manual,
            color = PerillaAire,
            pares = listOf(
                Triple("Ventilador de entrada", interruptores.ventiladorEntrada, ClaveInterruptor.VentiladorEntrada),
                Triple("Ventilador de extracción", interruptores.ventiladorExtraccion, ClaveInterruptor.VentiladorExtraccion),
                Triple("Calentador", interruptores.calentador, ClaveInterruptor.Calentador),
            ),
            alternar = alternar,
        )
    }
}

@Composable
private fun CartaEstanque(
    enlace: Enlace,
    interruptores: Interruptores,
    consignas: Consignas,
    alternar: (ClaveInterruptor) -> Unit,
) {
    val fila = when (enlace) {
        is Enlace.EnVivo -> enlace.fila
        is Enlace.SinRespuesta -> enlace.ultima
        is Enlace.Buscando -> null
    }
    val insignia = when (enlace) {
        is Enlace.EnVivo -> "En vivo"
        is Enlace.SinRespuesta -> if (enlace.ultima == null) "Sin dato" else "Sin respuesta"
        is Enlace.Buscando -> "Sin dato"
    }
    val estado = when (enlace) {
        is Enlace.EnVivo -> "En recepción"
        is Enlace.SinRespuesta -> "Sin respuesta"
        is Enlace.Buscando -> "Buscando"
    }
    Carta(FondoEstanque) {
        Cabecera("Estanque", "Nodo acuático", estado, enlace is Enlace.EnVivo, Cian)
        Metrica("Temperatura", insignia, fila?.tAgua?.let { formato(it, 1) }, "°C")
        NivelEstanque(fila?.nivelMm?.toFloat(), insignia)
        Turbidez(insignia, fila?.turb)
        ActuadoresOMandos(
            manual = consignas.manual,
            color = PerillaEstanque,
            pares = listOf(
                Triple("Bomba de filtro", interruptores.bombaFiltro, ClaveInterruptor.BombaFiltro),
                Triple("Bomba de llenado", interruptores.bombaLlenado, ClaveInterruptor.BombaLlenado),
                Triple("Bomba de vaciado", interruptores.bombaVaciado, ClaveInterruptor.BombaVaciado),
                Triple("Humidificador", interruptores.humidificador, ClaveInterruptor.Humidificador),
            ),
            alternar = alternar,
        )
    }
}

@Composable
private fun NivelEstanque(mm: Float?, insignia: String) {
    val fraccion = mm?.let(::fraccionDeNivel)
    Column(Modifier.fillMaxWidth().padding(vertical = 8.dp)) {
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
            Tinta("Nivel del estanque", peso = FontWeight.SemiBold)
            Insignia(insignia)
        }
        Spacer(Modifier.height(8.dp))
        Row(verticalAlignment = Alignment.CenterVertically) {
            Box(
                Modifier
                    .size(width = 64.dp, height = 100.dp)
                    .clip(RoundedCornerShape(topStart = 10.dp, topEnd = 10.dp, bottomStart = 18.dp, bottomEnd = 18.dp))
                    .border(
                        2.dp,
                        Color.White.copy(alpha = 0.9f),
                        RoundedCornerShape(topStart = 10.dp, topEnd = 10.dp, bottomStart = 18.dp, bottomEnd = 18.dp),
                    )
                    .background(Color.Black.copy(alpha = 0.18f))
                    .semantics {
                        contentDescription = if (mm == null) {
                            "Nivel del estanque sin dato. 50 mm es lleno y 130 mm es vacío."
                        } else {
                            "Nivel del estanque, ${formato(mm.toDouble(), 0)} mm."
                        }
                    }
            ) {
                if (fraccion != null && fraccion > 0f) {
                    Box(
                        Modifier
                            .align(Alignment.BottomStart)
                            .fillMaxWidth()
                            .fillMaxHeight(fraccion)
                            .background(
                                Brush.verticalGradient(listOf(Color(0xFFDFF9FB), Color(0xFF147F92)))
                            )
                    )
                }
                if (mm == null) {
                    Box(Modifier.align(Alignment.Center)) {
                        Tinta("—", size = 28, peso = FontWeight.SemiBold)
                    }
                }
            }
            Spacer(Modifier.width(12.dp))
            Column(Modifier.height(100.dp), verticalArrangement = Arrangement.SpaceBetween) {
                Column {
                    Tinta("Lleno", size = 13, peso = FontWeight.SemiBold)
                    Tinta("50 mm", size = 13)
                }
                Column {
                    Tinta("130 mm", size = 13)
                    Tinta("Vacío", size = 13, peso = FontWeight.SemiBold)
                }
            }
        }
        Spacer(Modifier.height(6.dp))
        Tinta("A menor lectura en mm, más lleno.", size = 13, color = Tenue)
        Row(verticalAlignment = Alignment.Bottom) {
            Tinta(mm?.let { formato(it.toDouble(), 0) } ?: "—", size = 30, peso = FontWeight.SemiBold)
            Spacer(Modifier.width(6.dp))
            Tinta("mm", color = Tenue)
        }
    }
}

@Composable
private fun Turbidez(insignia: String, cuentas: Double?) {
    val nivel = cuentas?.let(::nivelTurbidez)
    Column(
        Modifier
            .fillMaxWidth()
            .padding(vertical = 8.dp)
            .semantics {
                contentDescription = if (nivel == null) {
                    "Turbidez sin dato. Bajo es limpia, 1415 cuentas o más. Alto es turbia, 764 o menos, y es agua más sucia."
                } else {
                    "Turbidez ${cuentas?.let { formato(it, 0) }} cuentas, nivel ${nivel.nivel}, ${nivel.banda}. Alto es agua más sucia."
                }
            }
    ) {
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween, verticalAlignment = Alignment.CenterVertically) {
            Tinta("Turbidez", peso = FontWeight.SemiBold)
            Insignia(insignia)
        }
        Row(verticalAlignment = Alignment.Bottom) {
            Tinta(cuentas?.let { formato(it, 0) } ?: "—", size = 30, peso = FontWeight.SemiBold)
            Spacer(Modifier.width(6.dp))
            Tinta("cuentas", color = Tenue)
            if (nivel != null) {
                Spacer(Modifier.width(10.dp))
                Tinta(nivel.nivel, size = 20, peso = FontWeight.SemiBold)
            }
        }
        if (nivel != null) {
            Tinta("${nivel.banda.replaceFirstChar { it.titlecase(Locale.forLanguageTag("es-CL")) }} · ${nivel.rango}", size = 13, color = Tenue)
        }
        Tinta(
            "Bajo es limpia, 1415 o más. Moderado es media, 765 a 1414. Alto es turbia, 764 o menos: el agua está más sucia.",
            size = 13,
            color = Tenue,
        )
    }
}

@Composable
private fun Historial(
    total: Int,
    eventos: List<Evento>,
    nota: String,
    onDescargar: () -> Unit,
) {
    var abierto by remember { mutableStateOf(false) }
    Box(
        Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(16.dp))
            .background(if (abierto) Color.White else Color.White.copy(alpha = 0.14f))
            .clickable { abierto = !abierto }
            .padding(horizontal = 12.dp, vertical = 12.dp)
            .semantics {
                contentDescription = if (abierto) "Cerrar historial" else "Abrir historial"
            }
    ) {
        Tinta(
            if (abierto) "Cerrar historial" else "Historial",
            peso = FontWeight.SemiBold,
            color = if (abierto) Fondo else Texto,
        )
    }
    if (!abierto) return
    Spacer(Modifier.height(10.dp))
    Tinta(
        "Solo cuando algo pide atención. Un evento por cada cambio, no una línea por segundo.",
        size = 14,
        color = Tenue,
    )
    Spacer(Modifier.height(4.dp))
    Tinta(
        when (total) {
            0 -> "Aún no hay eventos en el teléfono."
            1 -> "1 evento en el teléfono."
            else -> "$total eventos en el teléfono."
        },
        size = 14,
        color = Tenue,
    )
    Spacer(Modifier.height(8.dp))
    Box(
        Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(16.dp))
            .background(Color.White.copy(alpha = 0.14f))
            .clickable(onClick = onDescargar)
            .padding(horizontal = 12.dp, vertical = 12.dp)
            .semantics { contentDescription = "Descargar el historial como Excel" }
    ) {
        Tinta("Descargar Excel", peso = FontWeight.SemiBold)
    }
    if (nota.isNotEmpty()) {
        Spacer(Modifier.height(6.dp))
        Tinta(nota, size = 13, color = Aviso)
    }
    if (eventos.isNotEmpty()) {
        Spacer(Modifier.height(8.dp))
        eventos.forEach { evento ->
            Tinta("${fechaHoraLocal(evento.epochMs)} · ${evento.nodo}", size = 13, color = Tenue)
            Tinta("${evento.que} · ${evento.valor}", size = 14)
            Spacer(Modifier.height(6.dp))
        }
        if (total > eventos.size) {
            Tinta("Se muestran los últimos ${eventos.size}. El archivo del teléfono los guarda todos.", size = 13, color = Tenue)
        }
    }
}

@Composable
private fun Carta(fondo: Brush, contenido: @Composable () -> Unit) {
    Column(
        Modifier
            .fillMaxWidth()
            .background(fondo, FormaCarta)
            .border(1.dp, Color.White.copy(alpha = 0.32f), FormaCarta)
            .padding(start = 14.dp, end = 14.dp, top = 16.dp, bottom = 12.dp)
    ) {
        contenido()
    }
}

@Composable
private fun Cabecera(titulo: String, subtitulo: String, estado: String, activo: Boolean, colorMedalla: Color) {
    Row(verticalAlignment = Alignment.CenterVertically) {
        Box(
            Modifier
                .size(52.dp)
                .clip(RoundedCornerShape(26.dp))
                .background(colorMedalla),
            contentAlignment = Alignment.Center,
        ) {
            Tinta(titulo.take(1), size = 20, peso = FontWeight.SemiBold, color = Color.White)
        }
        Spacer(Modifier.width(12.dp))
        Column(Modifier.weight(1f)) {
            Tinta(titulo, size = 24, peso = FontWeight.SemiBold)
            Tinta(subtitulo, size = 14, color = Tenue)
            Row(verticalAlignment = Alignment.CenterVertically) {
                Box(
                    Modifier
                        .size(8.dp)
                        .clip(RoundedCornerShape(4.dp))
                        .background(if (activo) Color(0xFFB6FF9A) else Color.White.copy(alpha = 0.7f))
                )
                Spacer(Modifier.width(8.dp))
                Tinta(estado, size = 14, peso = FontWeight.SemiBold)
            }
        }
    }
}

@Composable
private fun Metrica(etiqueta: String, insignia: String, numero: String?, unidad: String) {
    Column(Modifier.fillMaxWidth().padding(vertical = 8.dp)) {
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween, verticalAlignment = Alignment.CenterVertically) {
            Tinta(etiqueta, peso = FontWeight.SemiBold)
            Insignia(insignia)
        }
        Row(verticalAlignment = Alignment.Bottom) {
            Tinta(numero ?: "—", size = 30, peso = FontWeight.SemiBold)
            Spacer(Modifier.width(6.dp))
            Tinta(unidad, color = Tenue)
        }
    }
}

@Composable
private fun Insignia(texto: String) {
    Box(
        Modifier
            .background(Color.White.copy(alpha = 0.2f), RoundedCornerShape(999.dp))
            .padding(horizontal = 8.dp, vertical = 2.dp)
    ) {
        Tinta(texto, size = 12)
    }
}

@Composable
private fun ConsignaTemp(nombre: String, valor: Double?, color: Color, onDelta: (Double) -> Unit) {
    Column(Modifier.fillMaxWidth().padding(vertical = 8.dp)) {
        Tinta(nombre, peso = FontWeight.SemiBold)
        Spacer(Modifier.height(6.dp))
        Row(verticalAlignment = Alignment.CenterVertically) {
            Paso("−", color) { onDelta(-0.5) }
            Spacer(Modifier.width(8.dp))
            Tinta(valor?.let { formato(it, 1) } ?: "—", size = 30, peso = FontWeight.SemiBold)
            Spacer(Modifier.width(6.dp))
            Tinta("°C", color = Tenue)
            Spacer(Modifier.width(8.dp))
            Paso("+", color) { onDelta(0.5) }
        }
    }
}

@Composable
private fun ConsignaHum(valor: Double?, color: Color, onDelta: (Double) -> Unit) {
    Column(Modifier.fillMaxWidth().padding(vertical = 8.dp)) {
        Tinta("Consigna de humedad", peso = FontWeight.SemiBold)
        Spacer(Modifier.height(6.dp))
        Row(verticalAlignment = Alignment.CenterVertically) {
            Paso("−", color) { onDelta(-1.0) }
            Spacer(Modifier.width(8.dp))
            Tinta(formato(valor ?: 40.0, 0), size = 30, peso = FontWeight.SemiBold)
            Spacer(Modifier.width(6.dp))
            Tinta("%", color = Tenue)
            Spacer(Modifier.width(8.dp))
            Paso("+", color) { onDelta(1.0) }
        }
        Tinta(
            "Se guarda en el nodo. Es la cota del humidificador cuando está habilitado.",
            size = 13,
            color = Tenue,
        )
    }
}

@Composable
private fun Paso(texto: String, color: Color, onClick: () -> Unit) {
    Box(
        Modifier
            .size(44.dp)
            .clip(RoundedCornerShape(14.dp))
            .background(Color.Black.copy(alpha = 0.22f))
            .clickable(onClick = onClick),
        contentAlignment = Alignment.Center,
    ) {
        Tinta(texto, size = 22, peso = FontWeight.SemiBold, color = color)
    }
}

@Composable
private fun ActuadoresOMandos(
    manual: Boolean,
    color: Color,
    pares: List<Triple<String, Boolean, ClaveInterruptor>>,
    alternar: (ClaveInterruptor) -> Unit,
) {
    Spacer(Modifier.height(6.dp))
    if (!manual) {
        val activos = pares.filter { it.second }
        if (activos.isEmpty()) {
            Tinta("Ningún actuador encendido", size = 14, color = Tenue)
            return
        }
        activos.forEach { Tinta(it.first, peso = FontWeight.SemiBold) }
        return
    }
    Tinta("MANUAL", size = 12, peso = FontWeight.SemiBold, color = Color.White.copy(alpha = 0.86f))
    Spacer(Modifier.height(6.dp))
    pares.forEach { (nombre, encendido, clave) ->
        Interruptor(nombre, encendido, color) { alternar(clave) }
    }
}

@Composable
private fun Interruptor(
    nombre: String,
    encendido: Boolean,
    colorPerilla: Color,
    onCambio: (Boolean) -> Unit,
) {
    Row(
        Modifier
            .fillMaxWidth()
            .padding(bottom = 8.dp)
            .heightIn(min = 52.dp)
            .clip(RoundedCornerShape(16.dp))
            .background(Color.Black.copy(alpha = 0.18f))
            .toggleable(value = encendido, role = Role.Switch, onValueChange = onCambio)
            .padding(horizontal = 12.dp, vertical = 8.dp),
        horizontalArrangement = Arrangement.SpaceBetween,
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Column {
            Tinta(nombre, peso = FontWeight.SemiBold)
            Tinta(if (encendido) "Encendido" else "Apagado", size = 13, color = if (encendido) Color.White else Tenue)
        }
        Box(
            Modifier
                .size(width = 52.dp, height = 32.dp)
                .clip(RoundedCornerShape(999.dp))
                .background(if (encendido) Color.White else Color.Black.copy(alpha = 0.28f))
        ) {
            Box(
                Modifier
                    .padding(3.dp)
                    .size(26.dp)
                    .align(if (encendido) Alignment.CenterEnd else Alignment.CenterStart)
                    .clip(RoundedCornerShape(13.dp))
                    .background(if (encendido) colorPerilla else Color.White)
            )
        }
    }
}

@Composable
private fun Tinta(
    texto: String,
    modifier: Modifier = Modifier,
    size: Int = 16,
    peso: FontWeight = FontWeight.Normal,
    color: Color = Texto,
) {
    BasicText(
        text = texto,
        modifier = modifier,
        style = TextStyle(color = color, fontSize = size.sp, fontWeight = peso),
    )
}

private fun formato(valor: Double, decimales: Int): String {
    val patron = if (decimales == 0) "%.0f" else "%.1f"
    return String.format(Locale.forLanguageTag("es-CL"), patron, valor)
}
