% crear_mlp_capsula_pt.m
% Crea mlp_capsula_pt.slx y mlp_capsula_pt.png en D:\PT\modelos_diagramas.
% MLP 4-2-1 de la capsula. No abre el lazo ni llama a arrangeSystem.
% Ejecutar: run('D:\PT\modelos_diagramas\crear_mlp_capsula_pt.m')

carpeta = fileparts(mfilename('fullpath'));
if isempty(carpeta)
    carpeta = 'D:\PT\modelos_diagramas';
end
addpath(carpeta);
diagramas_pt_lib('mlp');
