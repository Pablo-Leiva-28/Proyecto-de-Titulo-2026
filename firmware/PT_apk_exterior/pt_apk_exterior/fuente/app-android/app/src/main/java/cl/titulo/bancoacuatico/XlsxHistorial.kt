package cl.titulo.bancoacuatico

import android.content.Context
import android.content.Intent
import androidx.core.content.FileProvider
import java.io.File
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.util.TimeZone
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream

fun compartirHistorial(app: Context, eventos: List<Evento>) {
    val dir = File(app.cacheDir, "historial").apply { mkdirs() }
    val archivo = File(dir, "historial_banco_acuatico.xlsx")
    escribirXlsx(archivo, eventos)
    val uri = FileProvider.getUriForFile(app, app.packageName + ".archivos", archivo)
    val intent = Intent(Intent.ACTION_SEND).apply {
        type = "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet"
        putExtra(Intent.EXTRA_STREAM, uri)
        putExtra(Intent.EXTRA_SUBJECT, "Historial del banco acuático")
        addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_ACTIVITY_NEW_TASK)
    }
    app.startActivity(Intent.createChooser(intent, "Compartir historial").addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
}

private fun escribirXlsx(destino: File, eventos: List<Evento>) {
    val fmt = SimpleDateFormat("dd-MM-yyyy HH:mm:ss", Locale("es", "CL"))
    fmt.timeZone = TimeZone.getDefault()
    fun celda(ref: String, texto: String, negrita: Boolean = false): String {
        val t = texto.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
        val estilo = if (negrita) " s=\"1\"" else ""
        return """<c r="$ref"$estilo t="inlineStr"><is><t xml:space="preserve">$t</t></is></c>"""
    }
    val filas = StringBuilder()
    filas.append("""<row r="1">${celda("A1","Fecha y hora",true)}${celda("B1","Nodo",true)}${celda("C1","Qué",true)}${celda("D1","Valor",true)}</row>""")
    eventos.forEachIndexed { i, ev ->
        val r = i + 2
        filas.append("""<row r="$r">${celda("A$r", fmt.format(Date(ev.epochMs)))}${celda("B$r", ev.nodo)}${celda("C$r", ev.que)}${celda("D$r", ev.valor)}</row>""")
    }
    val sheet = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData>$filas</sheetData></worksheet>"""
    val workbook = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><sheets><sheet name="Historial" sheetId="1" r:id="rId1"/></sheets></workbook>"""
    val rels = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/><Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/></Relationships>"""
    val rootRels = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/></Relationships>"""
    val ctypes = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>
<Default Extension="xml" ContentType="application/xml"/>
<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>
<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>
<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>
</Types>"""
    val styles = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><fonts count="2"><font><sz val="11"/><name val="Calibri"/></font><font><b/><sz val="11"/><name val="Calibri"/></font></fonts><fills count="1"><fill><patternFill patternType="none"/></fill></fills><borders count="1"><border/></borders><cellStyleXfs count="1"><xf/></cellStyleXfs><cellXfs count="2"><xf/><xf fontId="1" applyFont="1"/></cellXfs></styleSheet>"""
    ZipOutputStream(destino.outputStream().buffered()).use { zip ->
        fun put(nombre: String, xml: String) {
            zip.putNextEntry(ZipEntry(nombre))
            zip.write(xml.toByteArray(Charsets.UTF_8))
            zip.closeEntry()
        }
        put("[Content_Types].xml", ctypes)
        put("_rels/.rels", rootRels)
        put("xl/workbook.xml", workbook)
        put("xl/_rels/workbook.xml.rels", rels)
        put("xl/worksheets/sheet1.xml", sheet)
        put("xl/styles.xml", styles)
    }
}
