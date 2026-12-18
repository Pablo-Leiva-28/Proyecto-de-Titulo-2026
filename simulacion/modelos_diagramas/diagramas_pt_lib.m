function diagramas_pt_lib(cual)
% Genera un modelo de Simulink por diagrama. No abre ni guarda el lazo.
% No llama a arrangeSystem ni a crear_lazo_control_pt.m.
    switch cual
        case 'mlp'
            generar_mlp();
        case 'fig1'
            generar_figura_01();
        case 'fig2'
            generar_figura_02();
        case 'fig3'
            generar_figura_03();
        case 'fig4'
            generar_figura_04();
        case 'fig6'
            generar_figura_06();
        otherwise
            error('Diagrama desconocido: %s', cual);
    end
end

function generar_mlp()
    ctx = inicio('mlp_capsula_pt');
    m = ctx.modelo;

    anotacion(m, sprintf(['MLP 4-2-1 de la cápsula\n' ...
        'Pronóstico del aire interior a +1 h. La consigna no es entrada.']), ...
        [40 10 1500 90], 14);

    entradas = { ...
        'T interior ahora', [40 120 460 230]; ...
        'T interior ~1 h', [40 280 460 390]; ...
        'T exterior ahora', [40 440 460 550]; ...
        'T exterior ~1 h', [40 600 460 710]};
    for k = 1:size(entradas, 1)
        crear_caja(m, entradas{k, 1}, entradas{k, 2}, {}, {'Out1'}, ...
            {entradas{k, 1}}, 'right');
    end
    crear_caja(m, 'Neurona oculta 1', [980 80 1580 420], ...
        {'e1', 'e2', 'e3', 'e4'}, {'Out1'}, ...
        {'Neurona oculta 1', 'ReLU'}, 'right');
    crear_caja(m, 'Neurona oculta 2', [980 460 1580 800], ...
        {'e1', 'e2', 'e3', 'e4'}, {'Out1'}, ...
        {'Neurona oculta 2', 'ReLU'}, 'right');
    crear_caja(m, 'Salida lineal', [1980 300 2580 560], ...
        {'h1', 'h2'}, {'Out1'}, {'Salida lineal'}, 'right');
    add_block('simulink/Sinks/Out1', blk(m, 'Salida'), ...
        'Position', [3100 410 3140 424], ...
        'ShowName', 'off');
    estilo_bloque(blk(m, 'Salida'));

    nombres = {'t interior ahora', 't interior ~1 h', ...
        't exterior ahora', 't exterior ~1 h'};
    rieles = [560 660 760 860];
    for k = 1:4
        ramificar_riel(m, entradas{k, 1}, ...
            'Neurona oculta 1', k, 'Neurona oculta 2', k, rieles(k), nombres{k});
    end
    unir(m, 'Neurona oculta 1', 1, 'Salida lineal', 1, 'h1');
    unir(m, 'Neurona oculta 2', 1, 'Salida lineal', 2, 'h2');
    unir(m, 'Salida lineal', 1, 'Salida', 1, 't interior a +1 h');

    anotacion(m, sprintf(['Cada entrada llega a las dos neuronas.\n' ...
        'Aparte, no va en este dibujo: MLP 5-2-1.\n' ...
        'Misma cápsula y quinta entrada fija en 1 (PTC hacia la consigna). Sin pesos.\n' ...
        'Salida t_hat_set_c: se publica y se muestra. No entra a la condición del calefactor.\n' ...
        't_hat de esta red 4-2-1 sí entra, en AUTO, y solo si es válida.\n' ...
        'Válida con una muestra de la cápsula de hace 50 a 70 min. La consigna no es entrada.']), ...
        [40 860 2500 1180], 12);
    fin(ctx);
end

function generar_figura_01()
    ctx = inicio('figura_01_caso_a');
    m = ctx.modelo;
    anotacion(m, sprintf(['Figura 1. Caso A, no seleccionado\n' ...
        'Solo estanque. Un ESP32 acuático. Sin zona terrestre y sin MLP.']), ...
        [60 20 1600 110], 14);
    crear_caja(m, 'Sensores', [60 180 760 560], {}, {'Out1'}, ...
        {'1. Sensores', 'Nivel (A02YYUW)', 'T agua (DS18B20)', 'Turbidez'}, 'right');
    crear_caja(m, 'Control local', [1180 180 1980 560], {'In1'}, {'Out1'}, ...
        {'2. Control local', 'ESP32 acuático', 'Histéresis', 'Fail-safe en el nodo'}, 'right');
    crear_caja(m, 'Actuadores', [2400 180 3100 560], {'In1'}, {}, ...
        {'3. Actuadores', 'Bombas', 'Válvula'}, 'right');
    crear_caja(m, 'Nota caso A', [60 680 3100 860], {}, {}, ...
        {'No seleccionado: no cubre la zona terrestre', 'ni lleva MLP en el borde.'}, 'right');
    unir(m, 'Sensores', 1, 'Control local', 1, 'Nivel, T agua y turbidez');
    unir(m, 'Control local', 1, 'Actuadores', 1, 'Mando de bombas y válvula');
    fin(ctx);
end

function generar_figura_02()
    ctx = inicio('figura_02_caso_b');
    m = ctx.modelo;
    anotacion(m, sprintf(['Figura 2. Caso B, seleccionado\n' ...
        'Un recinto: zona terrestre, estanque y nodo exterior. Control local en cada ESP32.\n' ...
        'Un recinto. Lazo local en cada nodo.']), ...
        [80 10 2200 130], 14);

    crear_caja(m, 'Nodo ambiental', [180 240 860 820], {'PTE1', 'Ref'}, {}, ...
        {'Nodo ambiental', 'Zona terrestre. ESP32', 'SHT30 (T/HR) y SCD41 (CO2)', ...
        'Ventilador y PTC', 'MLP 4-2-1 en el borde', ...
        'En AUTO, t_hat condiciona el PTC', 't_hat_set_c se muestra y no entra', ...
        'No decide bombas ni ventiladores'}, 'right');
    crear_caja(m, 'Nodo acuatico', [1000 240 1680 820], {}, {}, ...
        {'Nodo acuático', 'Estanque. ESP32', 'Nivel (A02YYUW)', ...
        'T agua (DS18B20), turbidez', 'Bombas y válvula', ...
        'Lazo local de agua', 'Histéresis y fail-safe'}, 'right');
    crear_caja(m, 'Nodo exterior', [1820 240 2500 820], {}, {'Out1'}, ...
        {'Nodo exterior', 'ESP32 recortado', 'T exterior (DS18B20)', ...
        'Sin actuadores', 'Sin bombas y sin SoftAP', ...
        'Envía t_ext_c por ESP-NOW', 'al nodo ambiental (PTE1)'}, 'right');
    crear_caja(m, 'Logica local', [180 1040 2500 1360], {'In1'}, {'Out1'}, ...
        {'Lógica local en cada ESP32', 'Diagnóstico, límites e histéresis. Fail-safe.', ...
        'Sin Internet, sin API y sin app, el lazo continúa.', ...
        'El GPIO no depende de Internet.'}, 'right');
    crear_caja(m, 'API meteorologica', [3100 240 3860 500], {}, {'Out1'}, ...
        {'API meteorológica', 'Solo referencia', 'No manda GPIO'}, 'right');
    crear_caja(m, 'Aplicacion movil', [3100 620 3860 960], {'In1'}, {'Out1'}, ...
        {'Aplicación móvil', 'Supervisión y órdenes', ...
        'Pasa a MANUAL', 'solo el nodo afectado'}, 'right');
    crear_caja(m, 'Leyenda', [3100 1080 3860 1320], {}, {}, ...
        {'Línea discontinua:', 'datos o supervisión.', 'La API no manda GPIO.'}, 'right');
    crear_caja(m, 'Nota caso B', [180 1480 3860 1660], {}, {}, ...
        {'Seleccionado. Si cae Internet, la API o la app,', ...
        'el lazo de control continúa en cada ESP32.'}, 'right');

    srcExt = coord_puerto(blk(m, 'Nodo exterior'), 'out', 1);
    dstPte = coord_puerto(blk(m, 'Nodo ambiental'), 'in', 1);
    % Por debajo de los tres nodos: no entra al acuatico.
    pts = [srcExt; srcExt(1) + 70, srcExt(2); srcExt(1) + 70, 930; ...
        80, 930; 80, dstPte(2); dstPte];
    unir_puntos(m, 'Nodo exterior', 1, 'Nodo ambiental', 1, pts, 't_ext_c por PTE1');

    srcApi = coord_puerto(blk(m, 'API meteorologica'), 'out', 1);
    dstRef = coord_puerto(blk(m, 'Nodo ambiental'), 'in', 2);
    pts = [srcApi; srcApi(1) + 70, srcApi(2); srcApi(1) + 70, 160; ...
        40, 160; 40, dstRef(2); dstRef];
    unir_puntos(m, 'API meteorologica', 1, 'Nodo ambiental', 2, pts, ...
        'Referencia meteorológica', true);

    srcApp = coord_puerto(blk(m, 'Aplicacion movil'), 'out', 1);
    dstOrd = coord_puerto(blk(m, 'Logica local'), 'in', 1);
    nota = get_param(blk(m, 'Nota caso B'), 'Position');
    yBajo = nota(4) + 80;
    xDer = srcApp(1) + 80;
    pts = [srcApp; xDer, srcApp(2); xDer, yBajo; 100, yBajo; 100, dstOrd(2); dstOrd];
    unir_puntos(m, 'Aplicacion movil', 1, 'Logica local', 1, pts, 'Órdenes', true);

    srcDat = coord_puerto(blk(m, 'Logica local'), 'out', 1);
    dstDat = coord_puerto(blk(m, 'Aplicacion movil'), 'in', 1);
    xGap = 2800;
    pts = [srcDat; xGap, srcDat(2); xGap, dstDat(2); dstDat];
    unir_puntos(m, 'Logica local', 1, 'Aplicacion movil', 1, pts, ...
        'Datos de supervisión', true);
    fin(ctx);
end

function generar_figura_03()
    ctx = inicio('figura_03_caso_c');
    m = ctx.modelo;
    anotacion(m, sprintf(['Figura 3. Caso C, rechazado\n' ...
        'La decisión está en la nube. Si se corta Internet, se pierde el lazo.']), ...
        [60 20 1800 110], 14);
    crear_caja(m, 'Sensores', [60 180 820 640], {}, {'Out1'}, ...
        {'1. Sensores', 'T y HR (zona terrestre)', 'Nivel, T y turbidez', ...
        'Lecturas del recinto'}, 'right');
    crear_caja(m, 'Decision remota', [1280 180 2140 640], {'In1'}, {'Out1'}, ...
        {'2. Decisión remota', 'Nube, web o IA', 'La decisión vive fuera', 'del ESP32'}, 'right');
    crear_caja(m, 'Actuadores', [2600 180 3320 640], {'In1'}, {}, ...
        {'3. Actuadores', 'Ventilación', 'Bombas', 'Válvulas'}, 'right');
    crear_caja(m, 'Nota caso C', [60 760 3320 960], {}, {}, ...
        {'Rechazado: sin Internet no hay control local', ...
        'ni la seguridad del fail-safe en el nodo.'}, 'right');
    unir(m, 'Sensores', 1, 'Decision remota', 1, 'Lecturas del recinto');
    unir(m, 'Decision remota', 1, 'Actuadores', 1, 'Órdenes remotas');
    fin(ctx);
end

function generar_figura_04()
    ctx = inicio('figura_04_mlp_lazo');
    m = ctx.modelo;
    anotacion(m, sprintf(['Figura 4. MLP y lazo local\n' ...
        't_hat entra a la condición del PTC en AUTO. El GPIO lo escribe la lógica.']), ...
        [60 10 1900 100], 14);

    crear_caja(m, 'Sensores', [80 180 760 520], {'In1'}, {'Out1'}, ...
        {'Sensores', 'T, HR, nivel, turbidez', 'según el nodo'}, 'right');
    crear_caja(m, 'Diagnostico', [1120 160 1900 540], {'In1'}, {'Validas', 'Control'}, ...
        {'Diagnóstico de módulo', 'Rango y falla', 'Estado OK o error'}, 'right');
    crear_caja(m, 'MLP', [2300 180 3000 500], {'In1'}, {'Out1'}, ...
        {'MLP en el ESP32', 't_hat a +1 h', 'No escribe el pin'}, 'right');
    crear_caja(m, 'Calefactor PTC', [3450 140 4250 560], {'In1'}, {}, ...
        {'Calefactor PTC', 'Solo en AUTO', 't_hat válida y', ...
        'bajo la consigna - 0,3 °C', 'Si no hay t_hat, apagado'}, 'right');
    crear_caja(m, 'Logica local', [1120 760 1900 1120], {'In1'}, {'Out1'}, ...
        {'Lógica local', 'Histéresis y fail-safe', 'Dueña del GPIO', 'Opera sin red'}, 'right');
    crear_caja(m, 'Actuadores', [2500 740 3500 1140], {'In1'}, {'Out1'}, ...
        {'Actuadores', 'Ventilador, bombas, PTC', 'Señales GPIO locales', ...
        'La MLP no manda', 'ventilador ni bombas'}, 'right');
    crear_caja(m, 'Nota figura 4', [80 1320 4250 1560], {}, {}, ...
        {'t_hat_set_c se muestra y no entra al PTC.', ...
        'Entradas del 4-2-1: t interior ahora, t interior ~1 h,', ...
        't exterior ahora, t exterior ~1 h. Salida: t interior a +1 h.'}, 'right');

    alinear_eje(blk(m, 'Diagnostico'), 1, 'in', blk(m, 'Sensores'), 1, 'out');
    alinear_eje(blk(m, 'MLP'), 1, 'in', blk(m, 'Diagnostico'), 1, 'out');
    alinear_eje(blk(m, 'Calefactor PTC'), 1, 'in', blk(m, 'MLP'), 1, 'out');
    alinear_eje(blk(m, 'Actuadores'), 1, 'in', blk(m, 'Logica local'), 1, 'out');

    unir(m, 'Sensores', 1, 'Diagnostico', 1, 'Lecturas');
    unir(m, 'Diagnostico', 1, 'MLP', 1, 'Lecturas válidas');
    unir(m, 'MLP', 1, 'Calefactor PTC', 1, 't_hat');

    srcC = coord_puerto(blk(m, 'Diagnostico'), 'out', 2);
    dstC = coord_puerto(blk(m, 'Logica local'), 'in', 1);
    diag = get_param(blk(m, 'Diagnostico'), 'Position');
    logi = get_param(blk(m, 'Logica local'), 'Position');
    yMed = round((diag(4) + logi(2)) / 2);
    xCol = logi(1) - 80;
    pts = [srcC; srcC(1) + 50, srcC(2); srcC(1) + 50, yMed; xCol, yMed; xCol, dstC(2); dstC];
    unir_puntos(m, 'Diagnostico', 2, 'Logica local', 1, pts, 'Control');

    unir(m, 'Logica local', 1, 'Actuadores', 1, 'Señales GPIO');

    srcR = coord_puerto(blk(m, 'Actuadores'), 'out', 1);
    dstR = coord_puerto(blk(m, 'Sensores'), 'in', 1);
    act = get_param(blk(m, 'Actuadores'), 'Position');
    sen = get_param(blk(m, 'Sensores'), 'Position');
    yBajo = act(4) + 80;
    xIzq = sen(1) - 70;
    pts = [srcR; srcR(1) + 60, srcR(2); srcR(1) + 60, yBajo; xIzq, yBajo; xIzq, dstR(2); dstR];
    unir_puntos(m, 'Actuadores', 1, 'Sensores', 1, pts, 'Realimentación');
    fin(ctx);
end

function generar_figura_06()
    ctx = inicio('figura_06_flujo');
    m = ctx.modelo;
    anotacion(m, sprintf(['Figura 6. Flujo operativo del banco\n' ...
        'Lazo continuo. No es un procedimiento que termina.']), ...
        [40 10 1600 90], 14);

    crear_caja(m, 'Arranque', [800 160 1700 320], {}, {'Out1'}, ...
        {'1. Arranque', 'Actuadores en OFF'}, 'down');
    crear_caja(m, 'Lectura', [560 470 1940 690], ...
        {'Reintento', 'Inicio', 'Monitoreo'}, {'Out1'}, ...
        {'2. Lectura y diagnóstico', 'Sensores y estado del módulo'}, 'down');
    crear_caja(m, 'Decision lectura', [860 860 1640 1180], {'In1'}, {'No', 'Si'}, ...
        {'¿Lectura válida', 'y sin error crítico?'}, 'down');
    crear_caja(m, 'Fail-safe', [40 900 500 1160], {'In1'}, {'Out1'}, ...
        {'Fail-safe', 'Actuadores en OFF', 'Política segura'}, 'left');
    crear_caja(m, 'Operacion normal', [860 1360 1640 1640], {'In1'}, {'Out1'}, ...
        {'3. Operación normal', 'Lazo autónomo en el ESP32', ...
        'En AUTO, t_hat condiciona el PTC'}, 'down');
    anotacion(m, 'Condiciones concurrentes. No son el final del flujo.', ...
        [40 1760 1500 1820], 12);
    crear_caja(m, 'Sin red', [40 1860 760 2100], {}, {}, ...
        {'Sin red, API o app', 'El lazo local continúa'}, 'right');
    crear_caja(m, 't_hat no valida', [900 1860 1700 2100], {}, {}, ...
        {'t_hat no válida', 'PTC apagado. El lazo sigue'}, 'right');
    crear_caja(m, 'App', [1860 1860 2760 2100], {}, {}, ...
        {'App', 'Ordena y pasa a MANUAL', 'solo ese nodo.', 'La API no manda GPIO.'}, 'right');

    unir(m, 'Arranque', 1, 'Lectura', 2, 'Inicio del ciclo');
    unir(m, 'Lectura', 1, 'Decision lectura', 1, 'Lecturas y estado');

    srcNo = coord_puerto(blk(m, 'Decision lectura'), 'out', 1);
    dstNo = coord_puerto(blk(m, 'Fail-safe'), 'in', 1);
    pts = [srcNo; srcNo(1), 1280; dstNo(1) + 80, 1280; dstNo(1) + 80, dstNo(2); dstNo];
    unir_puntos(m, 'Decision lectura', 1, 'Fail-safe', 1, pts, 'No');

    srcSi = coord_puerto(blk(m, 'Decision lectura'), 'out', 2);
    dstSi = coord_puerto(blk(m, 'Operacion normal'), 'in', 1);
    ySi = round((srcSi(2) + dstSi(2)) / 2);
    pts = [srcSi; srcSi(1), ySi; dstSi(1), ySi; dstSi];
    unir_puntos(m, 'Decision lectura', 2, 'Operacion normal', 1, pts, 'Sí');

    srcRe = coord_puerto(blk(m, 'Fail-safe'), 'out', 1);
    dstRe = coord_puerto(blk(m, 'Lectura'), 'in', 1);
    yAlto = 400;
    xIzq = min(srcRe(1) - 40, 20);
    pts = [srcRe; xIzq, srcRe(2); xIzq, yAlto; dstRe(1), yAlto; dstRe];
    unir_puntos(m, 'Fail-safe', 1, 'Lectura', 1, pts, 'Reintento', true);

    srcMo = coord_puerto(blk(m, 'Operacion normal'), 'out', 1);
    dstMo = coord_puerto(blk(m, 'Lectura'), 'in', 3);
    xDer = 2100;
    pts = [srcMo; srcMo(1), 1720; xDer, 1720; xDer, yAlto; dstMo(1), yAlto; dstMo];
    unir_puntos(m, 'Operacion normal', 1, 'Lectura', 3, pts, 'Monitoreo continuo');
    fin(ctx);
end

function ctx = inicio(base)
    if strcmp(base, 'lazo_control_pt')
        error('No se genera el lazo.');
    end
    if bdIsLoaded('lazo_control_pt')
        fprintf('lazo_control_pt esta cargado. No se cierra ni se guarda.\n');
    end
    carpeta = 'D:\PT\modelos_diagramas';
    if ~isfolder(carpeta)
        mkdir(carpeta);
    end
    if ~license('test', 'Simulink')
        error('MATLAB no tiene licencia de Simulink.');
    end
    [modelo, archivo, png, aviso] = nombre_libre(carpeta, base);
    if bdIsLoaded(modelo)
        close_system(modelo, 0);
    end
    nuevo = new_system(modelo);
    open_system(nuevo);
    modelo = get_param(nuevo, 'Name');
    preparar(modelo);
    ctx.modelo = modelo;
    ctx.carpeta = carpeta;
    ctx.archivo = archivo;
    ctx.png = png;
    ctx.aviso = aviso;
end

function fin(ctx)
    modelo = ctx.modelo;
    if contains(lower(ctx.archivo), 'lazo_control_pt')
        error('Ruta prohibida.');
    end
    ajustar_papel(modelo);
    informar_cruces(modelo);
    informar_cortes(modelo);
    save_system(modelo, ctx.archivo);
    drawnow;
    anterior = pwd;
    limpiarCd = onCleanup(@() cd(anterior));
    cd(ctx.carpeta);
    [~, nombrePng, ext] = fileparts(ctx.png);
    try
        print(['-s' modelo], '-dpng', '-r200', [nombrePng ext]);
        fprintf('PNG: %s\n', ctx.png);
    catch ME
        fprintf('PNG no exportado (%s). Queda el slx.\n', ME.message);
    end
    drawnow;
    save_system(modelo);
    close_system(modelo, 1);
    fprintf('Listo: %s\n', ctx.archivo);
    if ~isempty(ctx.aviso)
        fprintf('%s\n', ctx.aviso);
    end
end

function [modelo, archivo, png, aviso] = nombre_libre(carpeta, base)
    modelo = base;
    archivo = fullfile(carpeta, [base '.slx']);
    png = fullfile(carpeta, [base '.png']);
    aviso = '';
    n = 2;
    while isfile(archivo) || isfile(png)
        modelo = sprintf('%s_%d', base, n);
        archivo = fullfile(carpeta, [modelo '.slx']);
        png = fullfile(carpeta, [modelo '.png']);
        aviso = sprintf('El nombre %s ya existia. Se usa %s.', base, modelo);
        n = n + 1;
        if n > 20
            error('No hay nombre libre para %s.', base);
        end
    end
end

function preparar(modelo)
    intentar(modelo, 'ScreenColor', 'white');
    intentar(modelo, 'ForegroundColor', 'black');
    intentar(modelo, 'SampleTimeColors', 'off');
    intentar(modelo, 'ShowLineDimensions', 'off');
    intentar(modelo, 'ShowPortDataTypes', 'off');
    intentar(modelo, 'ShowStorageClass', 'off');
    intentar(modelo, 'ShowTestPointIcons', 'off');
    intentar(modelo, 'ShowLinearizationAnnotations', 'off');
    intentar(modelo, 'LibraryLinkDisplay', 'none');
    intentar(modelo, 'WideLines', 'off');
    intentar(modelo, 'PaperOrientation', 'landscape');
end

function ruta = crear_caja(modelo, nombre, posicion, entradas, salidas, lineas, orientacion)
    ruta = blk(modelo, nombre);
    add_block('simulink/Ports & Subsystems/Subsystem', ruta, ...
        'Position', posicion, ...
        'Orientation', orientacion, ...
        'ShowName', 'off', ...
        'FontName', 'Times New Roman', ...
        'FontSize', '12');
    estilo_bloque(ruta);
    intentar(ruta, 'ContentPreviewEnabled', 'off');
    intentar(ruta, 'ShowPortLabels', 'none');
    lh = find_system(ruta, 'FindAll', 'on', 'SearchDepth', 1, 'Type', 'line');
    for k = 1:numel(lh)
        try
            delete_line(lh(k));
        catch
        end
    end
    borrar_tipo(ruta, 'Inport');
    borrar_tipo(ruta, 'Outport');
    if ~isempty(entradas)
        configurar_puertos(ruta, 'Inport', 'simulink/Sources/In1', entradas, 40);
    end
    if ~isempty(salidas)
        configurar_puertos(ruta, 'Outport', 'simulink/Sinks/Out1', salidas, 280);
    end
    try
        mascara = Simulink.Mask.create(ruta);
        try
            mascara.IconOpaque = 'opaque';
        catch
            mascara.IconOpaque = 'on';
        end
        mascara.Display = display_icono(lineas);
        intentar(ruta, 'ShowName', 'off');
    catch ME
        fprintf('Mascara no aplicada en %s: %s\n', nombre, ME.message);
        intentar(ruta, 'ShowName', 'on');
    end
    estilo_bloque(ruta);
end

function borrar_tipo(ruta, tipo)
    bloques = find_system(ruta, 'SearchDepth', 1, 'BlockType', tipo);
    for k = 1:numel(bloques)
        try
            delete_block(bloques{k});
        catch
        end
    end
end

function configurar_puertos(ruta, tipo, biblioteca, nombres, x0)
    for k = 1:numel(nombres)
        y = 36 + (k - 1) * 40;
        posicion = [x0, y, x0 + 30, y + 14];
        add_block(biblioteca, [ruta '/' nombres{k}], 'Position', posicion);
        estilo_bloque([ruta '/' nombres{k}]);
        intentar([ruta '/' nombres{k}], 'ShowName', 'off');
    end
end

function texto = display_icono(lineas)
    % Igual que el lazo: el \n queda dentro del fprintf y no parte la comilla.
    if isempty(lineas)
        lineas = {' '};
    end
    n = numel(lineas);
    for k = 1:n
        lineas{k} = strrep(lineas{k}, '''', '''''');
    end
    especificadores = '%s';
    for k = 2:n
        especificadores = [especificadores '\\n%s']; %#ok<AGROW>
    end
    formato = ['color(''black'');fprintf(''' especificadores ''')'];
    texto = sprintf(formato, lineas{:});
end

function estilo_bloque(ruta)
    intentar(ruta, 'BackgroundColor', 'white');
    intentar(ruta, 'ForegroundColor', 'black');
    intentar(ruta, 'DropShadow', 'off');
    intentar(ruta, 'FontName', 'Times New Roman');
    intentar(ruta, 'FontWeight', 'normal');
end

function h = unir(modelo, origen, pOrigen, destino, pDestino, nombre, discontinua)
    if nargin < 7
        discontinua = false;
    end
    h = conectar_auto(modelo, blk(modelo, origen), pOrigen, blk(modelo, destino), pDestino);
    nombrar(h, nombre, discontinua);
end

function h = unir_puntos(modelo, origen, pOrigen, destino, pDestino, pts, nombre, discontinua)
    if nargin < 8
        discontinua = false;
    end
    h = conectar_puntos(modelo, blk(modelo, origen), pOrigen, 'out', ...
        blk(modelo, destino), pDestino, 'in', pts);
    nombrar(h, nombre, discontinua);
end

function ramificar_riel(modelo, origen, destino1, p1, destino2, p2, xRiel, nombre)
    src = coord_puerto(blk(modelo, origen), 'out', 1);
    d1 = coord_puerto(blk(modelo, destino1), 'in', p1);
    d2 = coord_puerto(blk(modelo, destino2), 'in', p2);
    pts1 = [src; xRiel, src(2); xRiel, d1(2); d1];
    h = conectar_puntos(modelo, blk(modelo, origen), 1, 'out', ...
        blk(modelo, destino1), p1, 'in', pts1);
    nombrar(h, nombre, false);
    pts2 = [src; xRiel, src(2); xRiel, d2(2); d2];
    conectar_puntos(modelo, blk(modelo, origen), 1, 'out', ...
        blk(modelo, destino2), p2, 'in', pts2);
end

function h = conectar_auto(modelo, origen, pOrigen, destino, pDestino)
    phO = get_param(origen, 'PortHandles');
    phD = get_param(destino, 'PortHandles');
    h = add_line(modelo, phO.Outport(pOrigen), phD.Inport(pDestino), 'autorouting', 'on');
end

function h = conectar_puntos(modelo, origen, pOrigen, tipoO, destino, pDestino, tipoD, pts)
    pts = limpiar_puntos(pts);
    try
        h = add_line(modelo, pts);
        ph = get_param(origen, 'PortHandles');
        if strcmp(tipoO, 'out')
            linea = get_param(ph.Outport(pOrigen), 'Line');
        else
            linea = -1;
        end
        if ~isscalar(linea) || linea == -1
            error('La polilinea no quedo unida al puerto de origen.');
        end
        phD = get_param(destino, 'PortHandles');
        if strcmp(tipoD, 'in')
            lineaD = get_param(phD.Inport(pDestino), 'Line');
            if ~isscalar(lineaD) || lineaD == -1
                error('La polilinea no quedo unida al puerto de destino.');
            end
        end
    catch ME
        fprintf('Ruta fija no conecto (%s). Se usa autorouting.\n', ME.message);
        if exist('h', 'var')
            try
                delete_line(h);
            catch
            end
        end
        if ~strcmp(tipoO, 'out') || ~strcmp(tipoD, 'in')
            rethrow(ME);
        end
        h = conectar_auto(modelo, origen, pOrigen, destino, pDestino);
    end
end

function pts = limpiar_puntos(pts)
    if size(pts, 1) < 2
        return
    end
    quedarse = true(size(pts, 1), 1);
    for k = 2:size(pts, 1)
        if hypot(pts(k, 1) - pts(k - 1, 1), pts(k, 2) - pts(k - 1, 2)) < 0.5
            quedarse(k) = false;
        end
    end
    pts = pts(quedarse, :);
end

function nombrar(h, nombre, discontinua)
    if numel(h) > 1
        h = h(1);
    end
    set_param(h, 'Name', nombre);
    intentar(h, 'FontName', 'Times New Roman');
    intentar(h, 'FontSize', '11');
    intentar(h, 'ForegroundColor', 'black');
    if discontinua
        marcar_discontinua(h);
    end
end

function marcar_discontinua(h)
    persistent avisado
    if isempty(avisado)
        avisado = false;
    end
    claves = {'LineStyle', 'SegmentStyle', 'StrokeStyle'};
    for k = 1:numel(claves)
        try
            set_param(h, claves{k}, 'dash');
            return
        catch
        end
    end
    if ~avisado
        fprintf(['Simulink no aplica linea discontinua. ' ...
            'Queda el nombre y, en el Caso B, la leyenda.\n']);
        avisado = true;
    end
end

function anotacion(modelo, texto, posicion, tam)
    ann = Simulink.Annotation(modelo, texto);
    ann.Position = posicion;
    try
        ann.ForegroundColor = 'black';
    catch
    end
    try
        ann.BackgroundColor = 'white';
    catch
    end
    try
        ann.FontName = 'Times New Roman';
    catch
    end
    try
        ann.FontSize = tam;
    catch
    end
    try
        ann.Interpreter = 'off';
    catch
    end
    try
        ann.HorizontalAlignment = 'left';
    catch
    end
    try
        ann.DropShadow = 'off';
    catch
    end
end

function alinear_eje(movil, iMovil, tipoMovil, fijo, iFijo, tipoFijo)
    yFijo = coord_puerto(fijo, tipoFijo, iFijo);
    yMovil = coord_puerto(movil, tipoMovil, iMovil);
    mover(movil, yFijo(2) - yMovil(2));
end

function xy = coord_puerto(bloque, tipo, indice)
    ph = get_param(bloque, 'PortHandles');
    pc = get_param(bloque, 'PortConnectivity');
    nIn = numel(ph.Inport);
    if strcmp(tipo, 'in')
        k = indice;
    elseif strcmp(tipo, 'out')
        k = nIn + indice;
    else
        error('Tipo de puerto desconocido: %s', tipo);
    end
    xy = pc(k).Position;
end

function mover(bloque, dy)
    if abs(dy) < 0.5
        return
    end
    p = get_param(bloque, 'Position');
    p([2 4]) = p([2 4]) + dy;
    set_param(bloque, 'Position', round(p));
end

function r = blk(modelo, nombre)
    r = [modelo '/' nombre];
end

function intentar(objetivo, nombre, valor)
    try
        set_param(objetivo, nombre, valor);
    catch
    end
end

function ajustar_papel(modelo)
    [izquierda, arriba, derecha, abajo] = limites_diagrama(modelo);
    margen = 80;
    anchoPx = (derecha - izquierda) + 2 * margen;
    altoPx = (abajo - arriba) + 2 * margen;
    anchoIn = max(anchoPx / 96, 8);
    altoIn = max(altoPx / 96, 6);
    try
        set_param(modelo, 'PaperUnits', 'inches');
        set_param(modelo, 'PaperType', '<custom>');
        set_param(modelo, 'PaperSize', [anchoIn, altoIn]);
        set_param(modelo, 'PaperOrientation', 'landscape');
        set_param(modelo, 'PaperPositionMode', 'auto');
    catch
        intentar(modelo, 'PaperType', 'A2');
        intentar(modelo, 'PaperOrientation', 'landscape');
        intentar(modelo, 'PaperPositionMode', 'auto');
    end
end

function [izquierda, arriba, derecha, abajo] = limites_diagrama(modelo)
    izquierda = inf;
    arriba = inf;
    derecha = -inf;
    abajo = -inf;
    bloques = find_system(modelo, 'SearchDepth', 1, 'Type', 'Block');
    for k = 1:numel(bloques)
        p = get_param(bloques{k}, 'Position');
        izquierda = min(izquierda, p(1));
        arriba = min(arriba, p(2));
        derecha = max(derecha, p(3));
        abajo = max(abajo, p(4));
    end
    anot = find_system(modelo, 'FindAll', 'on', 'SearchDepth', 1, 'Type', 'annotation');
    for k = 1:numel(anot)
        try
            p = get_param(anot(k), 'Position');
        catch
            continue
        end
        if numel(p) < 4
            continue
        end
        izquierda = min(izquierda, p(1));
        arriba = min(arriba, p(2));
        derecha = max(derecha, p(3));
        abajo = max(abajo, p(4));
    end
    lh = find_system(modelo, 'FindAll', 'on', 'SearchDepth', 1, ...
        'LookUnderMasks', 'none', 'Type', 'line');
    for k = 1:numel(lh)
        try
            pts = get_param(lh(k), 'Points');
        catch
            continue
        end
        if isempty(pts)
            continue
        end
        izquierda = min(izquierda, min(pts(:, 1)));
        derecha = max(derecha, max(pts(:, 1)));
        arriba = min(arriba, min(pts(:, 2)));
        abajo = max(abajo, max(pts(:, 2)));
    end
end

function informar_cortes(modelo)
    bloques = find_system(modelo, 'SearchDepth', 1, 'Type', 'Block');
    cajas = cell(numel(bloques), 1);
    for k = 1:numel(bloques)
        p = get_param(bloques{k}, 'Position');
        cajas{k} = [p(1) + 8, p(2) + 8, p(3) - 8, p(4) - 8];
    end
    lh = find_system(modelo, 'FindAll', 'on', 'SearchDepth', 1, ...
        'LookUnderMasks', 'none', 'Type', 'line');
    total = 0;
    for i = 1:numel(lh)
        try
            nombre = get_param(lh(i), 'Name');
            pts = get_param(lh(i), 'Points');
        catch
            continue
        end
        if isempty(nombre)
            nombre = '(sin nombre)';
        end
        if size(pts, 1) < 2
            continue
        end
        for s = 1:size(pts, 1) - 1
            for b = 1:numel(cajas)
                if segmento_entra(pts(s, :), pts(s + 1, :), cajas{b})
                    total = total + 1;
                    fprintf('Linea dentro de bloque: %s  x  %s\n', ...
                        nombre, get_param(bloques{b}, 'Name'));
                end
            end
        end
    end
    if total == 0
        fprintf('Lineas dentro de bloques: ninguna.\n');
    else
        fprintf('Lineas dentro de bloques: %d\n', total);
    end
end

function tf = segmento_entra(a, b, caja)
    tf = false;
    L = caja(1);
    T = caja(2);
    R = caja(3);
    B = caja(4);
    if R <= L || B <= T
        return
    end
    if abs(a(2) - b(2)) < 1e-6
        y = a(2);
        if y <= T || y >= B
            return
        end
        tf = max(min(a(1), b(1)), L) < min(max(a(1), b(1)), R) - 0.5;
        return
    end
    if abs(a(1) - b(1)) < 1e-6
        x = a(1);
        if x <= L || x >= R
            return
        end
        tf = max(min(a(2), b(2)), T) < min(max(a(2), b(2)), B) - 0.5;
    end
end

function informar_cruces(modelo)
    lh = find_system(modelo, 'FindAll', 'on', 'SearchDepth', 1, ...
        'LookUnderMasks', 'none', 'Type', 'line');
    nombres = cell(numel(lh), 1);
    segmentos = cell(numel(lh), 1);
    for k = 1:numel(lh)
        try
            nombres{k} = get_param(lh(k), 'Name');
            segmentos{k} = get_param(lh(k), 'Points');
        catch
            nombres{k} = '';
            segmentos{k} = [];
        end
    end
    total = 0;
    for i = 1:numel(lh)
        for j = i + 1:numel(lh)
            if segmentos_cruzan(segmentos{i}, segmentos{j})
                total = total + 1;
                a = nombres{i};
                b = nombres{j};
                if isempty(a), a = '(sin nombre)'; end
                if isempty(b), b = '(sin nombre)'; end
                fprintf('Cruce: %s  x  %s\n', a, b);
            end
        end
    end
    if total == 0
        fprintf('Cruces de lineas: ninguno.\n');
    else
        fprintf('Cruces de lineas: %d\n', total);
    end
end

function tf = segmentos_cruzan(p, q)
    tf = false;
    if size(p, 1) < 2 || size(q, 1) < 2
        return
    end
    for i = 1:size(p, 1) - 1
        for j = 1:size(q, 1) - 1
            if se_cruzan(p(i, :), p(i + 1, :), q(j, :), q(j + 1, :))
                tf = true;
                return
            end
        end
    end
end

function tf = se_cruzan(a, b, c, d)
    den = (b(1) - a(1)) * (d(2) - c(2)) - (b(2) - a(2)) * (d(1) - c(1));
    if abs(den) < 1e-6
        tf = false;
        return
    end
    t = ((c(1) - a(1)) * (d(2) - c(2)) - (c(2) - a(2)) * (d(1) - c(1))) / den;
    u = ((c(1) - a(1)) * (b(2) - a(2)) - (c(2) - a(2)) * (b(1) - a(1))) / den;
    tol = 0.02;
    tf = t > tol && t < 1 - tol && u > tol && u < 1 - tol;
end
