% crear_figura_03_caso_c.m
% Crea figura_03_caso_c.slx y figura_03_caso_c.png.
% Figura 3, Caso C. No abre el lazo ni llama a arrangeSystem.
% Ejecutar: run('D:\PT\modelos_diagramas\crear_figura_03_caso_c.m')

carpeta = fileparts(mfilename('fullpath'));
if isempty(carpeta)
    carpeta = 'D:\PT\modelos_diagramas';
end
addpath(carpeta);
diagramas_pt_lib('fig3');
