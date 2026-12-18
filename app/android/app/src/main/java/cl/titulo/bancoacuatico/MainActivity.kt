package cl.titulo.bancoacuatico

import android.Manifest
import android.content.pm.PackageManager
import android.os.Build
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts

class MainActivity : ComponentActivity() {
    private var modelo: Modelo? = null
    private val permisoWifi = registerForActivityResult(ActivityResultContracts.RequestPermission()) { concedido ->
        if (concedido) modelo?.reintentarDescubrimiento()
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val activo = Modelo(applicationContext, Almacen(applicationContext))
        modelo = activo
        activo.iniciar()
        if (Build.VERSION.SDK_INT >= 33 &&
            checkSelfPermission(Manifest.permission.NEARBY_WIFI_DEVICES) != PackageManager.PERMISSION_GRANTED
        ) {
            permisoWifi.launch(Manifest.permission.NEARBY_WIFI_DEVICES)
        }
        setContent {
            Pantalla(activo)
        }
    }

    override fun onDestroy() {
        modelo?.detener()
        modelo = null
        super.onDestroy()
    }
}
