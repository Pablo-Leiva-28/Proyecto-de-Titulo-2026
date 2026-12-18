% crear_lazo_control_pt.m
% Genera D:\PT\lazo_control_pt.slx (lazo de control del recinto) y exporta
% lazo_control_pt.png y lazo_control_pt.pdf en la misma carpeta.
% Ejecutar: run('D:\PT\crear_lazo_control_pt.m')

generar_lazo_control_pt();

function generar_lazo_control_pt()
    carpeta = 'D:\PT';
    if ~isfolder(carpeta)
        error('No existe la carpeta %s.', carpeta);
    end
    if ~license('test', 'Simulink')
        error('MATLAB no tiene licencia de Simulink.');
    end

    modelo = 'lazo_control_pt';
    if bdIsLoaded(modelo)
        close_system(modelo, 0);
    end

    nuevo = new_system(modelo);
    open_system(nuevo);
    modelo = get_param(nuevo, 'Name');

    intentar(modelo, 'ScreenColor', 'white');
    intentar(modelo, 'SampleTimeColors', 'off');
    intentar(modelo, 'ShowLineDimensions', 'off');
    intentar(modelo, 'ShowPortDataTypes', 'off');
    intentar(modelo, 'ShowStorageClass', 'off');
    intentar(modelo, 'ShowTestPointIcons', 'off');
    intentar(modelo, 'ShowLinearizationAnnotations', 'off');
    intentar(modelo, 'LibraryLinkDisplay', 'none');
    intentar(modelo, 'WideLines', 'off');
    intentar(modelo, 'PaperOrientation', 'landscape');

    nTc  = 'Consigna T_c';
    nSum = 'Sum';
    nLog = 'Lógica de control (ESP32)';
    nPwm = 'PWM';
    nPot = 'Etapa de potencia (MOSFET)';
    nAct = 'Actuadores (PTC, FAN, Bombas)';
    nPla = 'Planta: Recinto (Cápsula + Estanque)';
    nSen = 'Sensores';
    nPre = 'Preprocesamiento';
    nMlp = 'Red Neuronal MLP';

    % Fila directa, de izquierda a derecha. El eje vertical se corrige
    % con los puertos reales. Los huecos dejan sitio al nombre de cada línea.
    add_block('simulink/Sources/Constant', blk(modelo, nTc), ...
        'Value', 'T_c', ...
        'Position', [120 168 300 228], ...
        'ShowName', 'on', ...
        'NamePlacement', 'alternate');
    estilo_bloque(blk(modelo, nTc));

    add_block('simulink/Math Operations/Sum', blk(modelo, nSum), ...
        'Inputs', '|+-', ...
        'IconShape', 'round', ...
        'ShowName', 'off', ...
        'Position', [520 148 630 258]);
    estilo_bloque(blk(modelo, nSum));

    crear_subsistema(modelo, nLog, [900 90 1360 300], ...
        {'e_T', 't_hat'}, {'Out1'}, ...
        {'Lógica de control', '(ESP32)'}, 'right');
    crear_subsistema(modelo, nPwm, [1780 158 2020 238], ...
        {'In1'}, {'Out1'}, {'PWM'}, 'right');
    crear_subsistema(modelo, nPot, [2360 140 2820 260], ...
        {'In1'}, {'Out1'}, {'Etapa de potencia', '(MOSFET)'}, 'right');
    crear_subsistema(modelo, nAct, [3160 140 3640 260], ...
        {'In1'}, {'Out1'}, {'Actuadores', '(PTC, FAN, Bombas)'}, 'right');
    crear_subsistema(modelo, nPla, [4080 125 4600 275], ...
        {'In1'}, {'Out1'}, {'Planta: Recinto', '(Cápsula + Estanque)'}, 'right');

    % Realimentación debajo, de derecha a izquierda.
    % Sensores queda a la derecha de la planta, con un hueco para T_in.
    % La MLP y el preprocesamiento quedan más a la derecha, con x_hat recto.
    crear_subsistema(modelo, nSen, [5300 500 5780 640], ...
        {'In1'}, {'Out1'}, {'Sensores'}, 'left');
    crear_subsistema(modelo, nPre, [8600 780 9200 1060], ...
        {'In1'}, {'Out1', 'Out2'}, {'Preprocesamiento'}, 'left');
    crear_subsistema(modelo, nMlp, [7200 860 7740 1040], ...
        {'In1'}, {'Out1'}, {'Red Neuronal', 'MLP'}, 'left');

    alinear_eje(blk(modelo, nTc),  1, 'out', blk(modelo, nSum), 1, 'in');
    alinear_eje(blk(modelo, nLog), 1, 'in',  blk(modelo, nSum), 1, 'out');
    alinear_eje(blk(modelo, nPwm), 1, 'in',  blk(modelo, nLog), 1, 'out');
    alinear_eje(blk(modelo, nPot), 1, 'in',  blk(modelo, nPwm), 1, 'out');
    alinear_eje(blk(modelo, nAct), 1, 'in',  blk(modelo, nPot), 1, 'out');
    alinear_eje(blk(modelo, nPla), 1, 'in',  blk(modelo, nAct), 1, 'out');
    separar_sensores(modelo, nPla, nSen, nPre);
    alinear_eje(blk(modelo, nMlp), 1, 'in',  blk(modelo, nPre), 2, 'out');
    asegurar_hueco(modelo, ...
        {nTc, nSum, nLog, nPwm, nPot, nAct, nPla}, ...
        {nSen, nPre, nMlp}, 160);

    fijas = foto_posiciones(modelo);
    conectar(modelo, nTc, nSum, nLog, nPwm, nPot, nAct, nPla, nSen, nPre, nMlp);

    archivo = fullfile(carpeta, 'lazo_control_pt.slx');
    save_system(modelo, archivo);
    open_system(modelo);

    movio = false;
    try
        Simulink.BlockDiagram.arrangeSystem(modelo);
    catch ME
        fprintf('arrangeSystem no se aplicó: %s\n', ME.message);
        movio = true;
    end
    if ~movio
        movio = realimentacion_movida(modelo, fijas, {nSen, nPre, nMlp});
    end
    if movio
        restaurar_posiciones(fijas);
        borrar_lineas_superiores(modelo);
        conectar(modelo, nTc, nSum, nLog, nPwm, nPot, nAct, nPla, nSen, nPre, nMlp);
        fprintf('arrangeSystem movió la realimentación: se restauraron las Position fijas.\n');
    else
        fprintf('arrangeSystem conservó la realimentación.\n');
    end

    ajustar_papel(modelo);
    informar_cruces(modelo);
    informar_cortes(modelo);
    save_system(modelo);
    open_system(modelo);
    drawnow;

    anterior = pwd;
    limpiarCd = onCleanup(@() cd(anterior));
    cd(carpeta);
    print('-slazo_control_pt', '-dpng', '-r300', 'lazo_control_pt.png');
    print('-slazo_control_pt', '-dpdf', 'lazo_control_pt.pdf');
    drawnow;

    save_system(modelo);
    close_system(modelo, 1);
    fprintf('Listo: %s\n', archivo);
end

function conectar(modelo, nTc, nSum, nLog, nPwm, nPot, nAct, nPla, nSen, nPre, nMlp)
    nombrar(conectar_auto(modelo, blk(modelo, nTc),  1, blk(modelo, nSum), 1), 'T_c');
    nombrar(conectar_auto(modelo, blk(modelo, nSum), 1, blk(modelo, nLog), 1), 'e_T');

    nombrar(conectar_auto(modelo, blk(modelo, nLog), 1, blk(modelo, nPwm), 1), 'Decisión');
    nombrar(conectar_auto(modelo, blk(modelo, nPwm), 1, blk(modelo, nPot), 1), 'Disparo');
    nombrar(conectar_auto(modelo, blk(modelo, nPot), 1, blk(modelo, nAct), 1), '12 V');
    nombrar(conectar_auto(modelo, blk(modelo, nAct), 1, blk(modelo, nPla), 1), 'Calor / Aire / Agua');

    c = canales(modelo, nTc, nMlp, nPla, nSen, nPre);
    fprintf(['Canales: VF=%.0f  T_in=%.0f  x_hat=%.0f/%.0f  Lecturas=%.0f  ' ...
        't_hat=%.0f  yTop=%.0f  yLect=%.0f  yDip=%.0f  yBot=%.0f\n'], ...
        c.xVf, c.xTin, c.xHatUp, c.xHatDown, c.xLectBaja, c.xTHat, ...
        c.yTop, c.yCarril, c.yDip, c.yBot);

    nombrar(conectar_puntos(modelo, ...
        blk(modelo, nSen), 1, 'out', ...
        blk(modelo, nPre), 1, 'in', ...
        ruta_lecturas(modelo, nSen, nPre, c)), 'Lecturas');
    nombrar(conectar_puntos(modelo, ...
        blk(modelo, nPre), 2, 'out', ...
        blk(modelo, nMlp), 1, 'in', ...
        ruta_x_hat(modelo, nPre, nMlp, c)), 'x_hat');

    nombrar(conectar_puntos(modelo, ...
        blk(modelo, nPla), 1, 'out', ...
        blk(modelo, nSen), 1, 'in', ...
        ruta_variables_fisicas(modelo, nPla, nSen, nPre, c)), 'Variables físicas');

    nombrar(conectar_puntos(modelo, ...
        blk(modelo, nMlp), 1, 'out', ...
        blk(modelo, nLog), 2, 'in', ...
        ruta_t_hat(modelo, nMlp, nLog, c)), 't_hat');

    nombrar(conectar_puntos(modelo, ...
        blk(modelo, nPre), 1, 'out', ...
        blk(modelo, nSum), 2, 'in', ...
        ruta_t_in(modelo, nPre, nSum, nTc, c)), 'T_in');
end

function c = canales(modelo, nTc, nMlp, nPla, nSen, nPre)
    mlp = get_param(blk(modelo, nMlp), 'Position');
    pre = get_param(blk(modelo, nPre), 'Position');
    pla = get_param(blk(modelo, nPla), 'Position');
    sen = get_param(blk(modelo, nSen), 'Position');
    tc = get_param(blk(modelo, nTc), 'Position');
    logPos = get_param(blk(modelo, 'Lógica de control (ESP32)'), 'Position');
    techo = min([tc(2), pla(2), sen(2), pre(2), mlp(2)]);
    fondo = max([sen(4), pre(4), mlp(4)]);

    % Hueco entre la planta y Sensores. Variables físicas baja junto a la
    % planta, pasa entre T_in y x_hat, y sube a la izquierda de Lecturas.
    c.xVfCerca = pla(3) + 40;
    c.xTHat = pla(3) + 160;
    c.xTin = c.xTHat + max(100, (sen(1) - c.xTHat) / 2);
    c.xVfLejos = sen(1) - 150;
    c.xVf = c.xVfCerca;
    c.xSalida = sen(1) - 80;
    c.xThUp = logPos(1) - 60;
    c.xLectSube = pre(3) + 160;
    c.xTinLejos = c.xLectSube + 220;
    c.xIzq = tc(1) - 80;
    c.yTop = techo - 140;
    % Por encima de Sensores y por debajo de la fila directa.
    c.ySobre = pla(4) + max(70, (sen(2) - pla(4)) / 2);
    c.yBajo = fondo + 160;
    c.yBot = c.yBajo + 180;
    % Conservados para el mensaje de canales.
    c.xHatUp = mlp(3);
    c.xHatDown = pre(1);
    c.xLectBaja = c.xSalida;
    c.yCarril = c.ySobre;
    c.yDip = c.yBajo;
end

function pts = ruta_variables_fisicas(modelo, nPla, nSen, nPre, c)
    src = coord_puerto(blk(modelo, nPla), 'out', 1);
    dst = coord_puerto(blk(modelo, nSen), 'in', 1);
    yTin = coord_puerto(blk(modelo, nPre), 'out', 1);
    sen = get_param(blk(modelo, nSen), 'Position');
    % Debajo de Sensores y encima de T_in. La subida a la entrada no
    % atraviesa el tramo horizontal de T_in.
    yLibre = round((sen(4) + yTin(2)) / 2);
    if yLibre >= yTin(2)
        yLibre = yTin(2) - 80;
    end
    if yLibre <= dst(2)
        yLibre = dst(2) + 80;
    end
    xBaja = c.xVfCerca;
    if xBaja <= src(1)
        xBaja = src(1) + 40;
    end
    % La entrada de Sensores mira a la derecha: la subida queda a la derecha.
    xSube = sen(3) + 80;
    pts = [src; xBaja, src(2); xBaja, yLibre; xSube, yLibre; xSube, dst(2); dst];
end

function pts = ruta_t_hat(modelo, nMlp, nLog, ~)
    src = coord_puerto(blk(modelo, nMlp), 'out', 1);
    dst = coord_puerto(blk(modelo, nLog), 'in', 2);
    tc = get_param(blk(modelo, 'Consigna T_c'), 'Position');
    sumPos = get_param(blk(modelo, 'Sum'), 'Position');
    sumOut = coord_puerto(blk(modelo, 'Sum'), 'out', 1);
    logPos = get_param(blk(modelo, nLog), 'Position');
    % Izquierda de la consigna y por encima de la fila directa. Baja en el
    % hueco entre el borde derecho del Sum y el puerto de e_T.
    xIzq = min(tc(1) - 40, src(1) - 80);
    yAlto = min([tc(2), sumPos(2), logPos(2)]) - 50;
    xBaja = round((sumPos(3) + sumOut(1)) / 2);
    if xBaja <= sumPos(3)
        xBaja = sumPos(3) + 1;
    end
    if xBaja >= sumOut(1)
        xBaja = sumOut(1) - 1;
    end
    if xBaja >= dst(1)
        xBaja = dst(1) - 40;
    end
    pts = [src; xIzq, src(2); xIzq, yAlto; xBaja, yAlto; xBaja, dst(2); dst];
end

function pts = ruta_lecturas(modelo, nSen, nPre, c)
    src = coord_puerto(blk(modelo, nSen), 'out', 1);
    dst = coord_puerto(blk(modelo, nPre), 'in', 1);
    % Sale a la izquierda, pasa por encima de la MLP y del preprocesamiento
    % y baja a la derecha de la entrada.
    xStub = min(c.xSalida, src(1) - 60);
    yPasa = c.ySobre;
    if yPasa >= dst(2)
        yPasa = dst(2) - 80;
    end
    xBaja = max(c.xLectSube, dst(1) + 80);
    pts = [src; xStub, src(2); xStub, yPasa; xBaja, yPasa; xBaja, dst(2); dst];
end

function pts = ruta_x_hat(modelo, nPre, nMlp, ~)
    src = coord_puerto(blk(modelo, nPre), 'out', 2);
    dst = coord_puerto(blk(modelo, nMlp), 'in', 1);
    % Recta en el hueco entre la MLP y el preprocesamiento.
    pts = [src; dst];
end

function pts = ruta_t_in(modelo, nPre, nSum, nTc, ~)
    src = coord_puerto(blk(modelo, nPre), 'out', 1);
    dst = coord_puerto(blk(modelo, nSum), 'in', 2);
    tc = get_param(blk(modelo, nTc), 'Position');
    sumPos = get_param(blk(modelo, nSum), 'Position');
    % Columna entre la consigna y el Sum. El tramo final sube al puerto
    % negativo desde justo debajo del bloque.
    xCol = round((tc(3) + sumPos(1)) / 2);
    if xCol <= tc(3)
        xCol = tc(3) + 40;
    end
    if xCol >= sumPos(1)
        xCol = sumPos(1) - 40;
    end
    if xCol >= src(1)
        xCol = src(1) - 80;
    end
    yBajo = sumPos(4) + 30;
    if yBajo <= dst(2)
        yBajo = dst(2) + 30;
    end
    pts = [src; xCol, src(2); xCol, yBajo; dst(1), yBajo; dst];
end

function separar_sensores(modelo, nPla, nSen, nPre)
    % Sensores queda debajo de la planta y por encima de x_hat,
    % para que Lecturas no atraviese la planta ni la MLP.
    pla = get_param(blk(modelo, nPla), 'Position');
    sen = get_param(blk(modelo, nSen), 'Position');
    pre = get_param(blk(modelo, nPre), 'Position');
    ySen = pla(4) + 180;
    mover(blk(modelo, nSen), ySen - sen(2));
    sen = get_param(blk(modelo, nSen), 'Position');
    yPre = sen(4) + 160;
    if pre(2) < yPre
        mover(blk(modelo, nPre), yPre - pre(2));
    end
end

function h = conectar_auto(modelo, origen, pOrigen, destino, pDestino)
    phO = get_param(origen, 'PortHandles');
    phD = get_param(destino, 'PortHandles');
    h = add_line(modelo, phO.Outport(pOrigen), phD.Inport(pDestino), ...
        'autorouting', 'on');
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
            error('La polilinea no quedó unida al puerto de origen.');
        end
        phD = get_param(destino, 'PortHandles');
        if strcmp(tipoD, 'in')
            lineaD = get_param(phD.Inport(pDestino), 'Line');
            if ~isscalar(lineaD) || lineaD == -1
                error('La polilinea no quedó unida al puerto de destino.');
            end
        end
    catch ME
        fprintf('Ruta fija no conectó (%s). Se usa autorouting.\n', ME.message);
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

function nombrar(h, nombre)
    if numel(h) > 1
        h = h(1);
    end
    set_param(h, 'Name', nombre);
    intentar(h, 'FontName', 'Times New Roman');
    intentar(h, 'FontSize', '11');
end

function ruta = crear_subsistema(modelo, nombre, posicion, entradas, salidas, lineas, orientacion)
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

    configurar_puertos(ruta, 'Inport', 'simulink/Sources/In1', entradas, 40);
    configurar_puertos(ruta, 'Outport', 'simulink/Sinks/Out1', salidas, 280);

    mascara = Simulink.Mask.create(ruta);
    try
        mascara.IconOpaque = 'opaque';
    catch
        mascara.IconOpaque = 'on';
    end
    mascara.Display = display_fprintf(lineas);
    estilo_bloque(ruta);
    intentar(ruta, 'ShowName', 'off');
end

function configurar_puertos(ruta, tipo, biblioteca, nombres, x0)
    existentes = find_system(ruta, 'SearchDepth', 1, 'BlockType', tipo);
    if ~isempty(existentes)
        numeros = zeros(numel(existentes), 1);
        for k = 1:numel(existentes)
            numeros(k) = str2double(get_param(existentes{k}, 'Port'));
        end
        [~, orden] = sort(numeros);
        existentes = existentes(orden);
    end
    for k = 1:numel(nombres)
        y = 36 + (k - 1) * 74;
        posicion = [x0, y, x0 + 30, y + 14];
        if k <= numel(existentes)
            if ~strcmp(get_param(existentes{k}, 'Name'), nombres{k})
                set_param(existentes{k}, 'Name', nombres{k});
            end
        else
            add_block(biblioteca, [ruta '/' nombres{k}], 'Position', posicion);
        end
        destino = [ruta '/' nombres{k}];
        set_param(destino, 'Position', posicion);
        estilo_bloque(destino);
        intentar(destino, 'ShowName', 'on');
    end
end

function texto = display_fprintf(lineas)
    if numel(lineas) == 1
        texto = sprintf('color(''black'');\nfprintf(''%s'')', lineas{1});
    elseif numel(lineas) == 2
        texto = sprintf('color(''black'');\nfprintf(''%s\\n%s'')', lineas{1}, lineas{2});
    else
        error('El icono admite 1 o 2 lineas.');
    end
end

function estilo_bloque(ruta)
    intentar(ruta, 'BackgroundColor', 'white');
    intentar(ruta, 'ForegroundColor', 'black');
    intentar(ruta, 'DropShadow', 'off');
    intentar(ruta, 'FontName', 'Times New Roman');
    intentar(ruta, 'FontWeight', 'normal');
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

function asegurar_hueco(modelo, adelante, realimentacion, huecoMin)
    fondo = -inf;
    for k = 1:numel(adelante)
        p = get_param(blk(modelo, adelante{k}), 'Position');
        fondo = max(fondo, p(4));
    end
    techo = inf;
    for k = 1:numel(realimentacion)
        p = get_param(blk(modelo, realimentacion{k}), 'Position');
        techo = min(techo, p(2));
    end
    if techo - fondo < huecoMin
        dy = huecoMin - (techo - fondo);
        for k = 1:numel(realimentacion)
            mover(blk(modelo, realimentacion{k}), dy);
        end
    end
end

function foto = foto_posiciones(modelo)
    bloques = find_system(modelo, 'LookUnderMasks', 'all', 'Type', 'Block');
    foto.ruta = bloques;
    foto.pos = cell(size(bloques));
    foto.ori = cell(size(bloques));
    for k = 1:numel(bloques)
        foto.pos{k} = get_param(bloques{k}, 'Position');
        foto.ori{k} = get_param(bloques{k}, 'Orientation');
    end
end

function restaurar_posiciones(foto)
    for k = 1:numel(foto.ruta)
        set_param(foto.ruta{k}, 'Position', foto.pos{k});
        set_param(foto.ruta{k}, 'Orientation', foto.ori{k});
    end
end

function tf = realimentacion_movida(modelo, foto, nombres)
    tf = false;
    for k = 1:numel(nombres)
        ruta = blk(modelo, nombres{k});
        idx = find(strcmp(foto.ruta, ruta), 1);
        if isempty(idx)
            tf = true;
            return
        end
        if ~isequal(get_param(ruta, 'Position'), foto.pos{idx})
            tf = true;
            return
        end
    end
end

function borrar_lineas_superiores(modelo)
    for intento = 1:30
        lh = find_system(modelo, 'FindAll', 'on', 'SearchDepth', 1, ...
            'LookUnderMasks', 'none', 'Type', 'line');
        if isempty(lh)
            return
        end
        borrada = false;
        for k = numel(lh):-1:1
            try
                if strcmp(get_param(lh(k), 'Parent'), modelo)
                    delete_line(lh(k));
                    borrada = true;
                end
            catch
            end
        end
        if ~borrada
            return
        end
    end
end

function ajustar_papel(modelo)
    [izquierda, arriba, derecha, abajo] = limites_diagrama(modelo);
    margen = 150;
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

function r = blk(modelo, nombre)
    r = [modelo '/' nombre];
end

function intentar(objetivo, nombre, valor)
    try
        set_param(objetivo, nombre, valor);
    catch
    end
end
