#pragma once
/* MLP 4-2-1 de la capsula, corrida practica/ml/runs/2026-11-30-capsula-mas
   (continuacion de 2026-11-30-capsula, ensayo continua_4_2_1).
   Entradas, en este orden: t_int ahora, t_int hace ~1 h, t_ext ahora, t_ext hace ~1 h.
   Cada entrada tiene su media y su desviacion. La salida es t_int a +1 h, en C,
   ya desescalada. No hay cruce con el exterior ni horizontes +3 h / +6 h.
   Sirve solo como pronostico. No escribe el GPIO. */
namespace env {

constexpr float kForecastXMean[4] = {
    2.44651108e+01f, 2.44869709e+01f, 2.00148582e+01f, 2.00356464e+01f
};
constexpr float kForecastXStd[4] = {
    1.69513059e+00f, 1.76174605e+00f, 1.69178689e+00f, 1.74435961e+00f
};
constexpr float kForecastYMean = 2.45660248e+01f;
constexpr float kForecastYStd = 1.73713315e+00f;

/* kernel Keras (entrada, neurona), fila a fila, luego el sesgo. */
constexpr float kForecastW1[8] = {
    6.74099207e-01f, 4.66642320e-01f, -4.16855514e-02f, 1.09324582e-01f,
    -6.51063025e-01f, 9.51532185e-01f, 9.65789437e-01f, -1.44146228e+00f
};
constexpr float kForecastB1[2] = {
    -8.67058784e-02f, 5.82376242e-01f
};
constexpr float kForecastW2[2] = {
    1.08053541e+00f, 7.09013045e-01f
};
constexpr float kForecastB2 = -7.28740156e-01f;

inline void forecast_layer(const float *w, const float *b, const float *x,
                           int n_in, int n_out, bool relu, float *y) {
    for (int n = 0; n < n_out; ++n) {
        float s = b[n];
        for (int i = 0; i < n_in; ++i) s += w[i * n_out + n] * x[i];
        y[n] = relu ? (s > 0.f ? s : 0.f) : s;
    }
}

/* t_int, t_int hace ~1 h, t_ext, t_ext hace ~1 h. Devuelve t_int a +1 h, en C. */
inline float forecast_c(float t_int, float t_int_prev, float t_ext, float t_ext_prev) {
    const float raw[4] = {t_int, t_int_prev, t_ext, t_ext_prev};
    float x[4];
    for (int i = 0; i < 4; ++i) x[i] = (raw[i] - kForecastXMean[i]) / kForecastXStd[i];
    float h[2];
    forecast_layer(kForecastW1, kForecastB1, x, 4, 2, true, h);
    float y[1];
    const float b2[1] = {kForecastB2};
    forecast_layer(kForecastW2, b2, h, 2, 1, false, y);
    return y[0] * kForecastYStd + kForecastYMean;
}


/* MLP 5-2-1 del efecto del PTC. Corrida practica/ml/runs/2026-11-30-ptc.
   Entradas: t_int ahora, t_int hace ~1 h, t_ext ahora, t_ext hace ~1 h, y 1
   (PTC encendido hacia la consigna). La salida es el cambio en C; se suma a t_int.
   No entra al encendido del calefactor. */
constexpr float kPtcXMean[5] = {
    2.64676208e+01f, 2.63010044e+01f, 2.07591076e+01f, 2.07867279e+01f, 2.34200746e-01f
};
constexpr float kPtcXStd[5] = {
    8.21718395e-01f, 6.21309996e-01f, 1.71647084e+00f, 1.52126527e+00f, 4.23498243e-01f
};
constexpr float kPtcYMean = 4.57992554e-02f;
constexpr float kPtcYStd = 2.63434231e-01f;
constexpr float kPtcW1[10] = {
    5.63409925e-01f, 1.13279128e+00f, -3.79200399e-01f, 1.89161313e+00f, -2.57522583e-01f,
    -4.73660715e-02f, 1.20402360e+00f, -6.74190998e-01f, -1.67145610e-01f, 7.32254028e-01f
};
constexpr float kPtcB1[2] = {
    2.00844929e-01f, -4.74271685e-01f
};
constexpr float kPtcW2[2] = {
    1.44468701e+00f, -9.72530365e-01f
};
constexpr float kPtcB2 = -1.70489326e-01f;

inline float forecast_set_c(float t_int, float t_int_prev, float t_ext, float t_ext_prev) {
    const float raw[5] = {t_int, t_int_prev, t_ext, t_ext_prev, 1.f};
    float x[5];
    for (int i = 0; i < 5; ++i) x[i] = (raw[i] - kPtcXMean[i]) / kPtcXStd[i];
    float h[2];
    forecast_layer(kPtcW1, kPtcB1, x, 5, 2, true, h);
    float y[1];
    const float b2[1] = {kPtcB2};
    forecast_layer(kPtcW2, b2, h, 2, 1, false, y);
    return t_int + (y[0] * kPtcYStd + kPtcYMean);
}

}  // namespace env
