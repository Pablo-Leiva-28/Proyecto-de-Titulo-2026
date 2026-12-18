@echo off
REM Ejecutar como administrador (clic derecho, Ejecutar como administrador).
REM Crea una tarea que lanza el registrador al iniciar sesion, con privilegios altos.
schtasks /Create /TN "PT Registro Acuatico" /TR "\"C:\Users\pablo\Downloads\PT_prediccion_vs_real\pt_pred_vs_real\iniciar_registro_pt.bat\"" /SC ONLOGON /RL HIGHEST /F
echo.
echo Tarea creada. Para probarla ahora sin reiniciar:
echo   schtasks /Run /TN "PT Registro Acuatico"
echo Para borrarla cuando termines la medicion:
echo   schtasks /Delete /TN "PT Registro Acuatico" /F
pause
