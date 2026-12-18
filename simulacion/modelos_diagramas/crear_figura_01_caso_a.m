% crear_figura_01_caso_a.m
% Crea figura_01_caso_a.slx y figura_01_caso_a.png.
% Figura 1, Caso A. No abre el lazo ni llama a arrangeSystem.
% Ejecutar: run('D:\PT\modelos_diagramas\crear_figura_01_caso_a.m')

carpeta = fileparts(mfilename('fullpath'));
if isempty(carpeta)
    carpeta = 'D:\PT\modelos_diagramas';
end
addpath(carpeta);
diagramas_pt_lib('fig1');
