package cl.titulo.bancoacuatico

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.remember
import androidx.compose.ui.platform.LocalContext

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        setContent {
            val contexto = LocalContext.current.applicationContext
            val modelo = remember {
                Modelo(contexto, Almacen(contexto)).also { it.iniciar() }
            }
            DisposableEffect(modelo) {
                onDispose { modelo.detener() }
            }
            Pantalla(modelo)
        }
    }
}
