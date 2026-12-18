import java.io.File

plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
    id("org.jetbrains.kotlin.plugin.compose")
}

val claveOrden = leerClaveOrden()

android {
    namespace = "cl.titulo.bancoacuatico"
    compileSdk = 36

    defaultConfig {
        applicationId = "cl.titulo.bancoacuatico"
        minSdk = 26
        targetSdk = 36
        versionCode = 9
        versionName = "1.8"
        buildConfigField("String", "CLAVE_ORDEN", literalJava(claveOrden))
    }

    buildTypes {
        release {
            isMinifyEnabled = false
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    kotlinOptions {
        jvmTarget = "17"
    }

    buildFeatures {
        compose = true
        buildConfig = true
    }
}

fun leerClaveOrden(): String {
    val archivo = File("D:/PT/Firmware_finales/PT_Acuatico/wifi_secrets.h")
    check(archivo.isFile) { "No esta la clave de ordenes del SoftAP" }
    val linea = archivo.readLines().firstOrNull {
        it.trimStart().startsWith("#define") && it.contains("PT_API_TOKEN")
    }
    val marca = linea?.let { Regex("""#define\s+PT_API_TOKEN\s+"([^"]*)"""").find(it) }
    val valor = marca?.groupValues?.get(1).orEmpty()
    check(valor.isNotEmpty() && !valor.startsWith("[PENDIENTE")) { "No esta la clave de ordenes del SoftAP" }
    return valor
}

fun literalJava(valor: String): String {
    val cuerpo = buildString {
        valor.forEach { c ->
            when (c) {
                '\\' -> append("\\\\")
                '"' -> append("\\\"")
                '\n' -> append("\\n")
                '\r' -> append("\\r")
                else -> append(c)
            }
        }
    }
    return "\"$cuerpo\""
}

dependencies {
    implementation("androidx.activity:activity-compose:1.10.0")
    implementation("androidx.compose.ui:ui:1.9.0")
    implementation("androidx.compose.foundation:foundation:1.9.0")
    implementation("androidx.compose.runtime:runtime:1.9.0")
}
