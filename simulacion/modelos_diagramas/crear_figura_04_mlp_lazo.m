% crear_figura_04_mlp_lazo.m
% Crea figura_04_mlp_lazo.slx y figura_04_mlp_lazo.png.
% Figura 4, MLP y lazo local. No abre el lazo ni llama a arrangeSystem.
% Ejecutar: run('D:\PT\modelos_diagramas\crear_figura_04_mlp_lazo.m')

carpeta = fileparts(mfilename('fullpath'));
if isempty(carpeta)
    carpeta = 'D:\PT\modelos_diagramas';
end
addpath(carpeta);
diagramas_pt_lib('fig4');
