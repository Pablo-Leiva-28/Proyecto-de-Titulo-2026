% crear_figura_02_caso_b.m
% Crea figura_02_caso_b.slx y figura_02_caso_b.png.
% Figura 2, Caso B. t_ext_c va al nodo ambiental por PTE1.
% No abre el lazo ni llama a arrangeSystem.
% Ejecutar: run('D:\PT\modelos_diagramas\crear_figura_02_caso_b.m')

carpeta = fileparts(mfilename('fullpath'));
if isempty(carpeta)
    carpeta = 'D:\PT\modelos_diagramas';
end
addpath(carpeta);
diagramas_pt_lib('fig2');
