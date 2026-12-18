package cl.titulo.bancoacuatico

import android.content.ClipData
import android.content.Context
import android.content.Intent
import androidx.core.content.FileProvider
import java.io.File
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream

fun compartirHistorial(app: Context, eventos: List<Evento>) {
    val dir = File(app.cacheDir, "historial")
    dir.mkdirs()
    val archivo = File(dir, "historial-banco.xlsx")
    escribirHistorialXlsx(archivo, eventos)
    val uri = FileProvider.getUriForFile(app, AUTORIDAD_ARCHIVOS, archivo)
    val envio = Intent(Intent.ACTION_SEND).apply {
        type = TIPO_XLSX
        putExtra(Intent.EXTRA_STREAM, uri)
        putExtra(Intent.EXTRA_SUBJECT, "Historial banco acuático")
        addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
        clipData = ClipData.newUri(app.contentResolver, archivo.name, uri)
    }
    val chooser = Intent.createChooser(envio, "Guardar historial")
    chooser.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
    app.startActivity(chooser)
}

fun escribirHistorialXlsx(destino: File, eventos: List<Evento>) {
    val partes = listOf(
        "[Content_Types].xml" to TIPOS_XML,
        "_rels/.rels" to RELS_XML,
        "xl/workbook.xml" to LIBRO_XML,
        "xl/_rels/workbook.xml.rels" to LIBRO_RELS_XML,
        "xl/worksheets/sheet1.xml" to hojaXml(eventos),
    )
    ZipOutputStream(destino.outputStream().buffered()).use { zip ->
        partes.forEach { (nombre, xml) ->
            zip.putNextEntry(ZipEntry(nombre))
            zip.write(xml.toByteArray(Charsets.UTF_8))
            zip.closeEntry()
        }
    }
}

private fun hojaXml(eventos: List<Evento>): String {
    val filas = StringBuilder()
    filas.append(filaXml(1, listOf("Fecha y hora", "Nodo", "Qué pasó", "Valor")))
    eventos.forEachIndexed { indice, evento ->
        filas.append(
            filaXml(
                indice + 2,
                listOf(fechaHoraLocal(evento.epochMs), evento.nodo, evento.que, evento.valor),
            ),
        )
    }
    return """
        <?xml version="1.0" encoding="UTF-8" standalone="yes"?>
        <worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">
          <cols>
            <col min="1" max="1" width="22"/>
            <col min="2" max="2" width="14"/>
            <col min="3" max="3" width="48"/>
            <col min="4" max="4" width="36"/>
          </cols>
          <sheetData>$filas</sheetData>
        </worksheet>
    """.trimIndent()
}

private fun filaXml(numero: Int, celdas: List<String>): String {
    val letras = arrayOf("A", "B", "C", "D")
    val cuerpo = celdas.mapIndexed { indice, texto ->
        val ref = letras[indice] + numero
        "<c r=\"$ref\" t=\"inlineStr\"><is><t>${xml(texto)}</t></is></c>"
    }.joinToString("")
    return "<row r=\"$numero\">$cuerpo</row>"
}

private fun xml(texto: String): String {
    return buildString(texto.length) {
        texto.forEach { caracter ->
            when (caracter) {
                '&' -> append("&amp;")
                '<' -> append("&lt;")
                '>' -> append("&gt;")
                '"' -> append("&quot;")
                else -> append(caracter)
            }
        }
    }
}

private const val AUTORIDAD_ARCHIVOS = "cl.titulo.bancoacuatico.archivos"
private const val TIPO_XLSX = "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet"

private val TIPOS_XML = """
    <?xml version="1.0" encoding="UTF-8" standalone="yes"?>
    <Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
      <Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>
      <Default Extension="xml" ContentType="application/xml"/>
      <Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>
      <Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>
    </Types>
""".trimIndent()

private val RELS_XML = """
    <?xml version="1.0" encoding="UTF-8" standalone="yes"?>
    <Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
      <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>
    </Relationships>
""".trimIndent()

private val LIBRO_XML = """
    <?xml version="1.0" encoding="UTF-8" standalone="yes"?>
    <workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">
      <sheets>
        <sheet name="Historial" sheetId="1" r:id="rId1"/>
      </sheets>
    </workbook>
""".trimIndent()

private val LIBRO_RELS_XML = """
    <?xml version="1.0" encoding="UTF-8" standalone="yes"?>
    <Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
      <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>
    </Relationships>
""".trimIndent()
