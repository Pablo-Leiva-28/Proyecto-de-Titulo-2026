#pragma once
/* MLP 2-2-1 de la temperatura exterior, corrida
   practica/ml/runs/2026-11-30-exterior.
   Entradas, en este orden: t_ext ahora, t_ext hace ~1 h.
   Cada entrada tiene su media y su desviacion. La salida es t_ext a +1 h,
   en C, ya desescalada. No usa t_agua. No escribe el GPIO. */
namespace extforecast {

constexpr float kForecastXMean[2] = {
    2.14387054e+01f, 2.14610367e+01f,
};
constexpr float kForecastXStd[2] = {
    2.20409012e+00f, 2.25740719e+00f,
};
constexpr float kForecastYMean = 2.14768219e+01f;
constexpr float kForecastYStd = 2.13661671e+00f;

/* kernel Keras (entrada, neurona), fila a fila, luego el sesgo. */
constexpr float kForecastW1[4] = {
    6.81134343e-01f, 6.53756224e-03f, -6.33369207e-01f, 1.44710481e+00f,
};
constexpr float kForecastB1[2] = {
    3.21163535e-01f, 1.07223129e+00f,
};
constexpr float kForecastW2[2] = {
    1.47810233e+00f, 6.64390385e-01f,
};
constexpr float kForecastB2 = -1.32069647e+00f;

inline void forecast_layer(const float *w, const float *b, const float *x,
                           int n_in, int n_out, bool relu, float *y) {
    for (int n = 0; n < n_out; ++n) {
        float s = b[n];
        for (int i = 0; i < n_in; ++i) s += w[i * n_out + n] * x[i];
        y[n] = relu ? (s > 0.f ? s : 0.f) : s;
    }
}

/* t_ext ahora y t_ext hace ~1 h. Devuelve t_ext a +1 h, en C. */
inline float forecast_c(float t_now, float t_prev) {
    const float raw[2] = {t_now, t_prev};
    float x[2];
    for (int i = 0; i < 2; ++i) x[i] = (raw[i] - kForecastXMean[i]) / kForecastXStd[i];
    float h[2];
    forecast_layer(kForecastW1, kForecastB1, x, 2, 2, true, h);
    float y[1];
    const float b2[1] = {kForecastB2};
    forecast_layer(kForecastW2, b2, h, 2, 1, false, y);
    return y[0] * kForecastYStd + kForecastYMean;
}

}  // namespace extforecast
