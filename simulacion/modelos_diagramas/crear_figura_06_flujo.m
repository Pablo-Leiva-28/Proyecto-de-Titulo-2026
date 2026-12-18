% crear_figura_06_flujo.m
% Crea figura_06_flujo.slx y figura_06_flujo.png.
% Figura 6, flujo de operacion. No abre el lazo ni llama a arrangeSystem.
% Ejecutar: run('D:\PT\modelos_diagramas\crear_figura_06_flujo.m')

carpeta = fileparts(mfilename('fullpath'));
if isempty(carpeta)
    carpeta = 'D:\PT\modelos_diagramas';
end
addpath(carpeta);
diagramas_pt_lib('fig6');
