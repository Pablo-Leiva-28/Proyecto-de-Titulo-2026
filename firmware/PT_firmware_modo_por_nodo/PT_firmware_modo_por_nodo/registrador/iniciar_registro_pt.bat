@echo off
REM Lanza el registrador PT y lo reinicia si se cae. Agrega filas al mismo registro_pt.csv.
REM Version red de casa: el PC queda en tu Wi-Fi normal y lee al acuatico por la red de casa.
cd /d "C:\Users\pablo\Downloads\PT_prediccion_vs_real\pt_pred_vs_real"
REM Respaldo por IP: pon aqui la IP que imprime el serie del acuatico ("sta: red de casa conectada ... ip=...").
REM Mejor si la reservas en el router (DHCP estatica) para que no cambie.
set "PT_IP=192.168.1.50"
set "URL_MDNS=http://pt-acuatico.local/api/state"
set "URL_IP=http://%PT_IP%/api/state"
set "URL_AP=http://192.168.4.1/api/state"
REM Espera a que Windows conecte la Wi-Fi de casa despues del arranque
timeout /t 60 /nobreak >nul
:loop
REM Elige la primera direccion que responde: pt-acuatico.local, luego la IP, luego PT-ACUATICO
set "URL="
curl -s -m 8 -o nul "%URL_MDNS%" && set "URL=%URL_MDNS%"
if not defined URL curl -s -m 8 -o nul "%URL_IP%" && set "URL=%URL_IP%"
if not defined URL set "URL=%URL_AP%"
echo %date% %time% iniciando registrador con %URL% >> autoinicio_log.txt
python pt_prediccion_vs_real.py --registrar --url %URL% --intervalo-s 120 --salida registro_pt.csv >> autoinicio_log.txt 2>&1
echo %date% %time% registrador termino, reinicio en 30 s >> autoinicio_log.txt
timeout /t 30 /nobreak >nul
goto loop
