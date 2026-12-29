//  LOS SESENTA Y CUATRO, uno a uno. Se incluye DENTRO del namespace Fabrica (ver Fabrica.h).
//
//  A  ACUSTICA  una bateria con microfonos y su sala
//  B  MAQUINA   las dos cajas de los ochenta, con su circuito y nada mas
//  C  TEXTURA   lo que une una seccion con la siguiente
//  D  TONOS     bajos, acordes y melodias, todo en La menor / Do mayor

//  `hz` es la nota a la que ESTA afinado, o cero si no tiene. Contra ese numero lo mide `Tests/analiza.py`.
struct Sonido { const char* nombre; float hz, segundos; bool mono, doble; void (*hace) (Mesa&); };

// ============================================================ A - ACUSTICA
inline void aKick (Mesa& m)
{
    Osc o, h; const float inc = 1.0f / (float) m.fs;
    m.capa ([&] (float t, float& l, float& r)
    {
        const float f = 52.0f + 135.0f * cae (t, 0.0095f) + 30.0f * cae (t, 0.050f);
        const float e = sube (t, 0.0008f) * (t < 0.040f ? 1.0f : cae (t - 0.040f, 0.088f));
        l = r = o.seno (f * inc) * e + 0.10f * h.seno (f * 2.0f * inc) * cae (t, 0.07f);
    });
    m.satura (2.4f, 0.18f);
    m.parcial (94.0f, 0.24f, 0.060f, 0, 0.0f);
    m.parcial (171.0f, 0.36f, 0.044f, 0, 1.0f);
    m.parcial (258.0f, 0.22f, 0.030f, 0, 2.0f);
    palo (m, 11, 3400.0f, 0.8f, 0.0034f, 2.3f);
    palo (m, 12, 1500.0f, 1.1f, 0.0060f, 1.2f, 0.0004f);
    ruido (m, 13, 60.0f, 700.0f, 0.30f, 0.0f, [] (float t) { return cae (t, 0.026f); }, 0.0f, 0.3f);
    m.campana (62.0f, 1.1f, 2.5f);  m.campana (380.0f, 1.0f, -4.0f);  m.campana (3600.0f, 0.8f, 5.0f);
    m.aprieta (-12.0f, 4.0f, 9.0f, 90.0f);
    m.sala (0.32f, 0.7f, 3800.0f, 4.0f, 180.0f, 0.07f);
    m.satura (1.25f);
}

inline void aSnare (Mesa& m)
{
    static constexpr float rz[5] = { 1.0f, 1.59f, 2.14f, 2.65f, 3.16f }, nv[5] = { 0.75f, 0.55f, 0.24f, 0.16f, 0.10f }, vd[5] = { 1.0f, 0.72f, 0.45f, 0.35f, 0.28f };
    parche (m, 191.0f, 0.16f, 0.010f, 0.085f, 0.72f, rz, nv, vd, 5);
    ruido (m, 21, 1900.0f, 13500.0f, 0.62f, 0.25f, [] (float t) { return sube (t, 0.0012f) * (0.62f * cae (t, 0.016f) + 0.50f * cae (t, 0.098f)); });
    ruido (m, 22, 620.0f, 3000.0f, 0.95f, 0.15f, [] (float t) { return cae (t, 0.030f); }, 0.0f, 0.4f);
    palo (m, 23, 4600.0f, 0.7f, 0.0022f, 2.4f);
    //  El bordon: parciales metalicos cortos por encima del ruido.
    disco (m, 24, 26, 2600.0f, 11000.0f, 0.075f, 0.045f, 0.55f, -1.0f, 0.4f, 0.0f, 0.0015f);
    m.campana (205.0f, 1.2f, 3.0f);  m.campana (560.0f, 1.0f, -4.5f);  m.campana (4700.0f, 0.8f, 3.0f);  m.agudos (9000.0f, 2.5f);
    m.aprieta (-14.0f, 4.0f, 5.0f, 110.0f);
    m.sala (0.62f, 0.95f, 6200.0f, 6.0f, 260.0f, 0.17f);
    m.satura (1.5f, 0.05f);
}

inline void aCharles (Mesa& m, float tau, float tauDisco)
{
    disco (m, 31, 120, 3900.0f, 17500.0f, tauDisco, tauDisco * 0.6f, 1.5f, 1.6f, 0.5f, 0.0f);
    ruido (m, 34, 5200.0f, 11500.0f, 0.42f, 0.35f, [=] (float t) { return 0.5f * cae (t, tau * 0.4f) + 0.5f * cae (t, tau * 1.1f); });
    ruido (m, 32, 8200.0f, 0.0f, 0.55f, 0.35f, [=] (float t) { return 0.6f * cae (t, tau * 0.35f) + 0.4f * cae (t, tau); });
    palo (m, 33, 6400.0f, 0.8f, 0.0011f, 1.3f);
    m.quitaGraves (4600.0f);  m.quitaGraves (3000.0f);
    m.agudos (14000.0f, -1.5f);
}
inline void aHat (Mesa& m)  { aCharles (m, 0.024f, 0.036f); m.aprieta (-10.0f, 3.0f, 2.0f, 40.0f); m.ancho (0.7f); }
inline void aOpen (Mesa& m) { aCharles (m, 0.200f, 0.300f); m.aprieta (-14.0f, 3.0f, 6.0f, 120.0f); m.sala (0.5f, 0.8f, 9000.0f, 3.0f, 1500.0f, 0.10f); }

inline void aRim (Mesa& m)
{
    const float f[5] = { 462.0f, 1085.0f, 1690.0f, 2475.0f, 3620.0f }, g[5] = { 0.55f, 0.9f, 0.7f, 0.45f, 0.3f }, v[5] = { 0.030f, 0.017f, 0.014f, 0.009f, 0.006f };
    for (int i = 0; i < 5; ++i) m.parcial (f[i], g[i], v[i], 0, 1.2f * (float) i);
    palo (m, 41, 3900.0f, 0.8f, 0.0014f, 1.6f);
    ruido (m, 42, 400.0f, 4200.0f, 0.20f, 0.2f, [] (float t) { return cae (t, 0.013f); }, 0.0f, 0.2f);
    m.campana (1700.0f, 1.0f, 2.0f);
    m.sala (0.55f, 0.9f, 5600.0f, 5.0f, 300.0f, 0.20f);
    m.satura (1.3f);
}

inline void aTom (Mesa& m, float hz, float tau, uint32_t semilla)
{
    static constexpr float rz[6] = { 1.0f, 1.012f, 1.504f, 1.742f, 2.05f, 2.61f }, nv[6] = { 0.75f, 0.32f, 0.30f, 0.16f, 0.12f, 0.07f }, vd[6] = { 1.0f, 1.25f, 0.50f, 0.34f, 0.26f, 0.18f };
    parche (m, hz, 0.34f, 0.030f, tau, 1.0f, rz, nv, vd, 6);
    palo (m, semilla, 2900.0f, 0.7f, 0.0050f, 2.3f);
    ruido (m, semilla + 1, 200.0f, 2600.0f, 0.42f, 0.2f, [] (float t) { return cae (t, 0.034f); }, 0.0f, 0.5f);
    m.campana (hz, 1.2f, 2.0f);  m.campana (430.0f, 0.9f, -4.5f);  m.campana (3800.0f, 0.8f, 3.5f);
    m.aprieta (-12.0f, 3.5f, 10.0f, 140.0f);
    m.sala (0.75f, 1.1f, 4600.0f, 8.0f, 150.0f, 0.16f, semilla);
    m.satura (1.35f, 0.05f);
}
inline void aTomLo (Mesa& m) { aTom (m, 86.0f, 0.270f, 51); }
inline void aTomMi (Mesa& m) { aTom (m, 126.0f, 0.215f, 53); }
inline void aTomHi (Mesa& m) { aTom (m, 178.0f, 0.170f, 55); }

inline void aClap (Mesa& m)
{
    //  Cuatro manos que no llegan a la vez, cada una desde su sitio.
    const float cu[6] = { 0.0f, 0.0075f, 0.0128f, 0.0205f, 0.0247f, 0.0290f }, pa[6] = { -0.5f, 0.45f, 0.1f, -0.25f, 0.6f, 0.0f }, am[6] = { 0.6f, 0.7f, 0.6f, 0.85f, 0.7f, 1.0f };
    for (int i = 0; i < 6; ++i)
    {
        palo (m, (uint32_t) (61 + i), 1080.0f + 95.0f * (float) i, 1.1f, 0.0048f, 2.1f * am[i], cu[i], pa[i]);
        palo (m, (uint32_t) (71 + i), 2450.0f + 210.0f * (float) (i % 3), 1.0f, 0.0036f, 1.4f * am[i], cu[i], pa[i]);
        palo (m, (uint32_t) (81 + i), 6200.0f, 0.6f, 0.0016f, 0.9f * am[i], cu[i], pa[i]);
    }
    ruido (m, 91, 850.0f, 3800.0f, 0.30f, 0.45f, [] (float t) { return cae (t, 0.052f); }, 0.030f);
    m.quitaGraves (520.0f);
    m.campana (1250.0f, 1.0f, 2.0f);
    m.aprieta (-12.0f, 3.0f, 3.0f, 90.0f);
    m.sala (0.85f, 1.1f, 6000.0f, 9.0f, 400.0f, 0.24f);
}

inline void aRide (Mesa& m)
{
    disco (m, 101, 84, 380.0f, 15500.0f, 1.25f, 0.42f, 1.15f, 0.4f, 0.7f, 0.004f);
    //  La campanilla del toque: un punado de modos que mandan sobre el lavado.
    const float f[6] = { 2380.0f, 3175.0f, 3960.0f, 4830.0f, 6110.0f, 7420.0f };
    for (int i = 0; i < 6; ++i) m.parcial (f[i], 0.10f - 0.010f * (float) i, 0.42f - 0.04f * (float) i, (i & 1) ? 0.35f : -0.35f, (float) i);
    palo (m, 102, 5600.0f, 0.7f, 0.0016f, 1.0f);
    ruido (m, 103, 6000.0f, 0.0f, 0.045f, 0.5f, [] (float t) { return cae (t, 0.35f); });
    m.quitaGraves (420.0f);  m.campana (3200.0f, 1.0f, 2.0f);  m.agudos (11000.0f, -1.5f);
    m.sala (0.8f, 1.1f, 7000.0f, 5.0f, 800.0f, 0.08f);
}
inline void aCrash (Mesa& m)
{
    disco (m, 111, 150, 290.0f, 17000.0f, 1.10f, 0.52f, 1.5f, 0.6f, 0.9f, 0.012f);
    ruido (m, 112, 3600.0f, 0.0f, 0.20f, 0.6f, [] (float t) { return 0.7f * cae (t, 0.07f) + 0.3f * cae (t, 0.55f); });
    palo (m, 113, 4200.0f, 0.7f, 0.0028f, 0.9f);
    m.quitaGraves (330.0f);  m.campana (850.0f, 0.8f, -2.5f);  m.agudos (9000.0f, 1.5f);
    m.aprieta (-12.0f, 2.0f, 15.0f, 250.0f);
    m.sala (1.2f, 1.3f, 8000.0f, 8.0f, 600.0f, 0.10f);
}
inline void aSplash (Mesa& m)
{
    disco (m, 121, 110, 620.0f, 17500.0f, 0.40f, 0.17f, 1.5f, 0.9f, 0.8f, 0.006f);
    ruido (m, 122, 5200.0f, 0.0f, 0.22f, 0.6f, [] (float t) { return cae (t, 0.10f); });
    palo (m, 123, 5200.0f, 0.7f, 0.0018f, 1.0f);
    m.quitaGraves (700.0f);  m.agudos (10000.0f, 1.5f);
    m.sala (0.9f, 1.0f, 9000.0f, 5.0f, 900.0f, 0.10f);
}

inline void aShake (Mesa& m)
{
    //  Dos medios gestos: las bolitas van y vuelven. El grano es ruido que abre y cierra, no un siseo parejo.
    Azar a (131); Polo g; g.pon (m.fs, 420.0f);
    std::vector<float> grano ((size_t) m.n);
    for (auto& v : grano) v = 0.25f + 6.0f * std::abs (g.bajo (a()));
    auto gesto = [&] (float t0, float amp, uint32_t s)
    {
        int i = (int) (t0 * (float) m.fs);
        ruido (m, s, 4300.0f, 15000.0f, amp, 0.35f, [&] (float t)
        {
            const float e = sube (t, 0.026f) * (t < 0.026f ? 1.0f : cae (t - 0.026f, 0.017f));
            return e * grano[(size_t) std::min (m.n - 1, i++)];
        }, t0, t0 + 0.16f);
    };
    gesto (0.0f, 0.9f, 132);  gesto (0.062f, 0.28f, 133);
    m.campana (6900.0f, 1.0f, 4.0f);  m.quitaGraves (3200.0f);
    m.sala (0.35f, 0.7f, 8000.0f, 2.0f, 1200.0f, 0.10f);
}

inline void aConga (Mesa& m)
{
    static constexpr float rz[6] = { 1.0f, 1.50f, 1.98f, 2.44f, 2.92f, 3.86f }, nv[6] = { 0.9f, 0.30f, 0.26f, 0.12f, 0.09f, 0.05f }, vd[6] = { 1.0f, 0.42f, 0.36f, 0.24f, 0.18f, 0.12f };
    parche (m, 220.0f, 0.07f, 0.012f, 0.120f, 1.0f, rz, nv, vd, 6);
    m.parcial (112.0f, 0.28f, 0.050f, 0, 0.4f);
    palo (m, 141, 1900.0f, 0.8f, 0.0060f, 2.0f);  palo (m, 142, 4600.0f, 0.8f, 0.0022f, 1.6f);
    m.campana (520.0f, 1.0f, -3.0f);  m.campana (2600.0f, 0.9f, 2.5f);
    m.sala (0.55f, 0.9f, 5000.0f, 5.0f, 200.0f, 0.15f);
    m.satura (1.2f);
}
inline void aCowbell (Mesa& m)
{
    const float f[8] = { 562.0f, 845.0f, 1187.0f, 1498.0f, 2096.0f, 2874.0f, 3410.0f, 4722.0f },
                g[8] = { 0.95f, 0.85f, 0.32f, 0.42f, 0.36f, 0.22f, 0.20f, 0.12f }, v[8] = { 0.115f, 0.095f, 0.05f, 0.052f, 0.038f, 0.026f, 0.022f, 0.014f };
    for (int i = 0; i < 8; ++i) { m.parcial (f[i], g[i], v[i], 0, (float) i); m.parcial (f[i] * 1.004f, g[i] * 0.4f, v[i] * 1.2f, 0, 2.0f * (float) i); }
    palo (m, 151, 3200.0f, 0.8f, 0.0016f, 1.6f);
    m.satura (1.6f, 0.1f);
    m.sala (0.5f, 0.9f, 6000.0f, 5.0f, 400.0f, 0.12f);
}
inline void aTamb (Mesa& m)
{
    //  Siete pares de chapas, y cada par llega cuando llega.
    Azar a (161);
    for (int golpe = 0; golpe < 2; ++golpe)
        for (int j = 0; j < 7; ++j)
        {
            const float t0 = (golpe == 0 ? 0.0f : 0.034f) + 0.011f * a.u(), pan = 0.6f * a(), am = golpe == 0 ? 0.13f : 0.07f, base = a.entre (4300.0f, 6100.0f);
            const float rz[5] = { 1.0f, 1.37f, 1.83f, 2.21f, 2.76f };
            for (float q : rz) m.parcial (base * q * a.entre (0.98f, 1.02f), am * a.entre (0.5f, 1.0f), a.entre (0.045f, 0.105f), pan, a.u() * kTau, t0);
        }
    ruido (m, 162, 6500.0f, 0.0f, 0.30f, 0.4f, [] (float t) { return cae (t, 0.030f); });
    palo (m, 163, 2300.0f, 0.8f, 0.0028f, 0.7f);
    m.quitaGraves (1500.0f);
    m.sala (0.5f, 0.8f, 8000.0f, 4.0f, 900.0f, 0.12f);
}

// ============================================================= B - MAQUINA
inline void bBombo (Mesa& m)
{
    Osc o; const float inc = 1.0f / (float) m.fs;
    m.capa ([&] (float t, float& l, float& r)
    {
        const float f = 47.0f + 145.0f * cae (t, 0.0058f) + 9.0f * cae (t, 0.075f);
        l = r = o.seno (f * inc) * sube (t, 0.0005f) * (t < 0.06f ? 1.0f : cae (t - 0.06f, 0.330f));
    });
    m.satura (2.8f, 0.14f);
    palo (m, 201, 2200.0f, 0.7f, 0.0018f, 0.75f);
    m.graves (70.0f, 1.5f);
    m.quitaAgudos (7000.0f);
    m.satura (1.2f);
}
inline void bCaja (Mesa& m)
{
    Osc a, b; const float inc = 1.0f / (float) m.fs;
    m.capa ([&] (float t, float& l, float& r)
    {
        const float d = 1.0f + 1.15f * cae (t, 0.0060f);
        l = r = 0.70f * a.triangulo (186.0f * d * inc) * cae (t, 0.062f) + 0.46f * b.triangulo (331.0f * d * inc) * cae (t, 0.038f);
    }, 0.0f, 0.6f);
    ruido (m, 211, 0.0f, 7600.0f, 0.36f, 0.05f, [] (float t) { return cae (t, 0.045f); });
    ruido (m, 212, 3100.0f, 0.0f, 0.40f, 0.10f, [] (float t) { return 0.35f * cae (t, 0.010f) + 0.65f * cae (t, 0.115f); });
    m.aprieta (-10.0f, 3.0f, 3.0f, 80.0f);
    m.satura (1.9f, 0.05f);
}
//  Las seis cuadradas del cencerro electrico, limitadas en banda.
inline void seisCuadradas (Mesa& m, float hzBanda, float q, float amp, float tau1, float mez1, float tau2, float escala = 1.0f)
{
    static constexpr float fr[6] = { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };
    Osc o[6]; Svf f1, f2; f1.pon (m.fs, hzBanda, q); f2.pon (m.fs, hzBanda * 0.82f, 0.7071f);
    const float inc = escala / (float) m.fs;
    m.capa ([&] (float t, float& l, float& r)
    {
        float v = 0;
        for (int i = 0; i < 6; ++i) v += o[i].pulso (fr[i] * inc, 0.5f);
        l = r = amp * f2.alto (f1.banda (v)) * (mez1 * cae (t, tau1) + (1.0f - mez1) * cae (t, tau2)) * sube (t, 0.0004f);
    });
}
inline void bCh (Mesa& m) { seisCuadradas (m, 9200.0f, 0.9f, 0.6f, 0.007f, 0.45f, 0.027f, 1.55f); seisCuadradas (m, 5400.0f, 1.2f, 0.18f, 0.004f, 0.6f, 0.018f, 1.55f); m.satura (1.6f); m.quitaGraves (6200.0f); }
inline void bOh (Mesa& m) { seisCuadradas (m, 8600.0f, 0.9f, 0.6f, 0.016f, 0.25f, 0.165f, 1.55f); seisCuadradas (m, 5000.0f, 1.2f, 0.20f, 0.010f, 0.4f, 0.120f, 1.55f); m.satura (1.6f); m.quitaGraves (5600.0f); }
inline void bCy (Mesa& m)
{
    seisCuadradas (m, 3400.0f, 1.0f, 0.40f, 0.030f, 0.25f, 0.420f, 1.0f);
    seisCuadradas (m, 7600.0f, 0.8f, 0.55f, 0.045f, 0.20f, 0.800f, 1.31f);
    ruido (m, 221, 8000.0f, 0.0f, 0.05f, 0.5f, [] (float t) { return cae (t, 0.45f); });
    m.satura (1.4f);
    m.quitaGraves (2100.0f);
    m.coro (0.31f, 0.8f, 0.35f);
}
inline void bRs (Mesa& m)
{
    Osc a, b; const float inc = 1.0f / (float) m.fs;
    m.capa ([&] (float t, float& l, float& r) { l = r = 0.8f * a.triangulo (1667.0f * inc) * cae (t, 0.0065f) + 0.8f * b.triangulo (455.0f * inc) * cae (t, 0.0085f); }, 0.0f, 0.12f);
    m.satura (3.0f, 0.2f);
    m.quitaGraves (330.0f);
}
inline void bTom (Mesa& m, float hz, float tau, uint32_t s)
{
    Osc a, b; const float inc = 1.0f / (float) m.fs;
    m.capa ([&] (float t, float& l, float& r)
    {
        const float d = 1.0f + 0.75f * cae (t, 0.017f) + 0.06f * cae (t, 0.12f);
        l = r = (a.seno (hz * d * inc) + 0.10f * b.triangulo (hz * 1.5f * d * inc) * cae (t, 0.04f)) * cae (t, tau) * sube (t, 0.0007f);
    });
    ruido (m, s, 180.0f, 1100.0f, 0.055f, 0.0f, [=] (float t) { return cae (t, tau * 0.45f); });
    palo (m, s + 1, 1500.0f, 0.8f, 0.0016f, 0.30f);
    m.satura (1.5f);
}
inline void bLt (Mesa& m) { bTom (m, 73.0f, 0.240f, 231); }
inline void bMt (Mesa& m) { bTom (m, 108.0f, 0.175f, 233); }
inline void bHt (Mesa& m) { bTom (m, 158.0f, 0.130f, 235); }
inline void bCp (Mesa& m)
{
    for (int i = 0; i < 3; ++i) palo (m, (uint32_t) (241 + i), 1050.0f, 1.7f, 0.0042f, 2.6f, 0.0105f * (float) i);
    for (int i = 0; i < 3; ++i) palo (m, (uint32_t) (251 + i), 1900.0f, 0.9f, 0.0036f, 1.0f, 0.0105f * (float) i);
    Azar a (246); Svf f; f.pon (m.fs, 1050.0f, 1.5f); Svf f2; f2.pon (m.fs, 2100.0f, 0.8f);
    m.capa ([&] (float t, float& l, float& r) { const float x = a(); l = r = (1.9f * f.banda (x) + 0.6f * f2.banda (x)) * (0.75f * cae (t, 0.013f) + 0.33f * cae (t, 0.085f)); }, 0.0315f);
    m.satura (1.7f);
    m.sala (0.45f, 0.6f, 5200.0f, 0.0f, 500.0f, 0.10f);
}
inline void bCb (Mesa& m)
{
    Osc a, b; Svf f; f.pon (m.fs, 1450.0f, 0.9f); const float inc = 1.0f / (float) m.fs;
    m.capa ([&] (float t, float& l, float& r)
    { l = r = f.banda (a.pulso (540.0f * inc, 0.5f) + 0.9f * b.pulso (800.0f * inc, 0.5f)) * (0.62f * cae (t, 0.013f) + 0.38f * cae (t, 0.165f)) * sube (t, 0.0005f); });
    m.satura (1.8f);
    m.quitaGraves (480.0f);
}
inline void bClave (Mesa& m)
{
    m.parcial (2490.0f, 1.0f, 0.0165f, 0, 0.0f);  m.parcial (3735.0f, 0.10f, 0.007f, 0, 1.0f);
    palo (m, 261, 3000.0f, 1.2f, 0.0009f, 0.6f);
    m.satura (1.5f);
    m.sala (0.30f, 0.6f, 6000.0f, 2.0f, 900.0f, 0.06f);
}
inline void bMaraca (Mesa& m)
{
    ruido (m, 271, 5600.0f, 0.0f, 0.9f, 0.0f, [] (float t) { return sube (t, 0.0065f) * (t < 0.0065f ? 1.0f : cae (t - 0.0065f, 0.0105f)); });
    m.campana (8200.0f, 1.0f, 3.0f);
}
inline void bConga (Mesa& m, float hz, float tau)
{
    Osc a, b; const float inc = 1.0f / (float) m.fs;
    m.capa ([&] (float t, float& l, float& r)
    { const float d = 1.0f + 0.22f * cae (t, 0.006f); l = r = (a.seno (hz * d * inc) + 0.16f * b.seno (hz * 2.02f * d * inc) * cae (t, 0.020f)) * cae (t, tau) * sube (t, 0.0005f); });
    palo (m, 281, hz * 7.0f, 1.0f, 0.0012f, 0.45f);
    m.satura (1.35f);
}
inline void bLc (Mesa& m) { bConga (m, 171.0f, 0.105f); }
inline void bMc (Mesa& m) { bConga (m, 257.0f, 0.080f); }
inline void bHc (Mesa& m) { bConga (m, 389.0f, 0.060f); }

// ============================================================= C - TEXTURA
inline void chasquidos (Mesa& m, uint32_t semilla, float porSegundo, float amp, float tauMax)
{
    Azar a (semilla);
    float t = 0.0f; const float dur = (float) m.n / (float) m.fs;
    while (true)
    {
        t += -std::log (std::max (1.0e-4f, a.u())) / porSegundo;
        if (t >= dur - 0.01f) break;
        const float g = amp * std::pow (a.u(), 3.0f), pan = 0.8f * a();
        palo (m, (uint32_t) (semilla + 1000.0f * t * 48.0f), a.entre (900.0f, 7500.0f), a.entre (0.7f, 3.0f), a.entre (0.0003f, tauMax), g, t, pan);
    }
}
inline void cVinyl (Mesa& m)
{
    ruido (m, 301, 500.0f, 5200.0f, 0.085f, 0.6f, [] (float) { return 1.0f; });
    ruido (m, 302, 25.0f, 90.0f, 0.45f, 0.3f, [] (float t) { return 0.6f + 0.4f * std::sin (kTau * 0.56f * t); });
    chasquidos (m, 303, 30.0f, 1.5f, 0.0014f);
    chasquidos (m, 304, 5.0f, 1.9f, 0.0030f);
    m.funde (0.02f, 0.25f);
}
inline void cHiss (Mesa& m)
{
    ruido (m, 311, 900.0f, 0.0f, 0.32f, 0.55f, [] (float t) { return 0.93f + 0.07f * std::sin (kTau * 0.7f * t); });
    m.agudos (5500.0f, 5.0f);
    m.funde (0.03f, 0.40f);
}
inline void cRiser (Mesa& m)
{
    const float d = (float) m.n / (float) m.fs;
    {   //  Ruido por una banda que sube y se cierra.
        Azar a (321), b (322), c (323); Svf fl, fr; int k = 0;
        m.capa ([&] (float t, float& l, float& r)
        {
            const float x = t / d;
            if ((k++ & 15) == 0) { fl.pon (m.fs, 260.0f * std::pow (46.0f, x), 1.3f + 1.6f * x); fr = [&] { Svf q = fl; q.ic1 = fr.ic1; q.ic2 = fr.ic2; return q; }(); }
            const float co = a();
            const float e = 0.10f + 0.90f * x * x * x;
            l = 0.95f * fl.banda (0.75f * co + 0.65f * b()) * e;  r = 0.95f * fr.banda (0.75f * co + 0.65f * c()) * e;
        });
    }
    {   //  Y un acorde de sierras que trepa dos octavas y abre el filtro.
        struct U { Osc o; float inc, gl, gr; };
        std::vector<U> us; Azar a (324);
        for (float n : { 45.0f, 52.0f, 57.0f })
            for (int i = 0; i < 5; ++i)
            { U u; u.o.f = a.u(); u.inc = nota (n) * cents (16.0f * a()) / (float) m.fs; reparte (0.45f * (float) (i - 2), u.gl, u.gr); us.push_back (u); }
        Escalera fl, fr; int k = 0; float mul = 1.0f;
        m.capa ([&] (float t, float& l, float& r)
        {
            const float x = t / d;
            if ((k++ & 15) == 0) { mul = std::pow (4.0f, x * x * 0.6f + 0.4f * x); const float hz = 220.0f * std::pow (38.0f, x); fl.pon (m.fs, hz, 1.2f); fr.pon (m.fs, hz, 1.2f); }
            for (auto& u : us) { const float v = u.o.sierra (u.inc * mul); l += v * u.gl; r += v * u.gr; }
            const float tr = 1.0f - 0.35f * x * (0.5f + 0.5f * std::cos (kTau * (3.0f + 9.0f * x) * t));
            const float e = 0.62f * (0.04f + 0.96f * x * x) * tr;
            l = fl (l * 0.13f) * e;  r = fr (r * 0.13f) * e;
        });
    }
    m.quitaGraves (190.0f);
    m.sala (1.6f, 1.4f, 9000.0f, 0.0f, 300.0f, 0.30f);
    m.aprieta (-14.0f, 2.0f, 20.0f, 200.0f);
    m.funde (0.02f, 0.012f);
}
inline void cFall (Mesa& m)
{
    const float d = (float) m.n / (float) m.fs;
    Azar a (331), b (332), c (333); Svf fl, fr; int k = 0; Osc o1, o2; Escalera e1, e2;
    m.capa ([&] (float t, float& l, float& r)
    {
        const float x = std::min (1.0f, t / (d * 0.85f));
        if ((k++ & 15) == 0)
        {
            const float hz = 11000.0f * std::pow (0.016f, x);
            fl.pon (m.fs, hz, 1.6f); Svf q = fl; q.ic1 = fr.ic1; q.ic2 = fr.ic2; fr = q;
            e1.pon (m.fs, hz * 0.6f, 1.5f); e2.pon (m.fs, hz * 0.6f, 1.5f);
        }
        const float co = a(), en = sube (t, 0.004f) * std::pow (1.0f - x, 1.4f), f = 420.0f * std::pow (0.12f, x) / (float) m.fs;
        l = (0.75f * fl.bajo (0.7f * co + 0.7f * b()) + 0.35f * e1 (0.7f * o1.sierra (f))) * en;
        r = (0.75f * fr.bajo (0.7f * co + 0.7f * c()) + 0.35f * e2 (0.7f * o2.sierra (f * 1.007f))) * en;
    });
    m.quitaGraves (110.0f);
    m.sala (1.8f, 1.4f, 6000.0f, 0.0f, 250.0f, 0.30f);
}
inline void cImpact (Mesa& m)
{
    Osc o; const float inc = 1.0f / (float) m.fs;
    m.capa ([&] (float t, float& l, float& r) { l = r = o.seno ((39.0f + 95.0f * cae (t, 0.030f) + 14.0f * cae (t, 0.25f)) * inc) * sube (t, 0.001f) * (t < 0.08f ? 1.0f : cae (t - 0.08f, 0.55f)); });
    m.satura (2.0f, 0.1f);
    ruido (m, 341, 60.0f, 3400.0f, 0.62f, 0.5f, [] (float t) { return 0.8f * cae (t, 0.045f) + 0.2f * cae (t, 0.30f); });
    disco (m, 342, 60, 180.0f, 9000.0f, 1.0f, 0.35f, 0.55f, -2.5f, 0.9f, 0.004f);
    palo (m, 343, 2600.0f, 0.6f, 0.004f, 1.0f);
    m.sala (2.9f, 1.9f, 3600.0f, 12.0f, 90.0f, 0.55f);
    m.aprieta (-12.0f, 2.5f, 12.0f, 300.0f);
    m.satura (1.3f);
}
inline void cClick (Mesa& m)
{
    m.parcial (1760.0f, 0.8f, 0.0060f, 0, 0.0f);  m.parcial (2790.0f, 0.5f, 0.0040f, 0, 1.0f);  m.parcial (4410.0f, 0.3f, 0.0025f, 0, 2.0f);
    palo (m, 351, 2900.0f, 1.0f, 0.0013f, 1.2f);
    m.sala (0.22f, 0.5f, 5000.0f, 1.0f, 500.0f, 0.10f);
}
inline void cStatic (Mesa& m)
{
    //  Radio entre emisoras: ruido troceado por saltos al azar y un silbido que se escapa.
    Azar a (361), s (362); Svf f; f.pon (m.fs, 2300.0f, 0.8f); float nivel = 1.0f; int falta = 0; Osc o; float hz = 1800.0f;
    m.capa ([&] (float t, float& l, float& r)
    {
        if (--falta <= 0) { falta = (int) (s.entre (0.002f, 0.030f) * (float) m.fs); nivel = s.u() < 0.35f ? 0.12f : s.entre (0.45f, 1.0f); hz = s.entre (900.0f, 3600.0f); }
        const float x = std::round (f.banda (a()) * 14.0f) / 14.0f;
        const float v = (0.9f * x + 0.10f * o.seno (hz / (float) m.fs)) * nivel * cae (t, 0.9f);
        l = v; r = v;
    });
    ruido (m, 363, 3000.0f, 0.0f, 0.10f, 0.9f, [] (float t) { return cae (t, 0.7f); });
    m.funde (0.002f, 0.05f);
}
inline void cWind (Mesa& m)
{
    Azar a (371), b (372), c (373); Svf f1, f2, f3, f4; int k = 0;
    m.capa ([&] (float t, float& l, float& r)
    {
        const float w = 0.5f + 0.5f * std::sin (kTau * (0.23f * t + 0.10f * std::sin (kTau * 0.41f * t)) - 1.2f);
        if ((k++ & 31) == 0)
        {
            auto pon = [&] (Svf& f, float hz, float q) { const float x = f.ic1, y = f.ic2; f.pon (m.fs, hz, q); f.ic1 = x; f.ic2 = y; };
            pon (f1, 240.0f + 620.0f * w, 2.0f); pon (f2, 260.0f + 560.0f * w, 2.0f); pon (f3, 900.0f + 1500.0f * w * w, 7.0f); pon (f4, 960.0f + 1400.0f * w * w, 7.0f);
        }
        const float co = a(), g = 0.35f + 0.65f * w, x = 0.6f * co + 0.8f * b(), y = 0.6f * co + 0.8f * c();
        l = (1.1f * f1.banda (x) + 0.35f * f3.banda (x)) * g;  r = (1.1f * f2.banda (y) + 0.35f * f4.banda (y)) * g;
    });
    m.sala (1.5f, 1.5f, 3500.0f, 0.0f, 150.0f, 0.25f);
    m.funde (0.45f, 0.80f);
}
inline void cThump (Mesa& m)
{
    Osc o; const float inc = 1.0f / (float) m.fs;
    m.capa ([&] (float t, float& l, float& r) { l = r = o.seno ((44.0f + 34.0f * cae (t, 0.026f)) * inc) * sube (t, 0.0050f) * cae (t, 0.120f); });
    ruido (m, 381, 40.0f, 170.0f, 0.60f, 0.0f, [] (float t) { return sube (t, 0.004f) * cae (t, 0.060f); });
    m.satura (1.2f);
    m.sala (0.45f, 0.9f, 900.0f, 6.0f, 60.0f, 0.18f);
}
inline void cGlitch (Mesa& m)
{
    //  Diez rebanadas de dieciseis milesimas: tono, ruido o la anterior repetida.
    Azar a (391); Osc o, p; float hz = 700.0f, ind = 1.0f, pan = 0.0f, am = 1.0f, cuanto = 8.0f; int falta = 0, tipo = 0; Azar nz (392);
    float gl = 1.0f, gr = 1.0f, ret = 0.0f; int paso = 0;
    m.capa ([&] (float t, float& l, float& r)
    {
        if (--falta <= 0)
        {
            falta = (int) ((a.u() < 0.4f ? 0.0085f : 0.0170f) * (float) m.fs);
            if (a.u() > 0.30f) { hz = 220.0f * std::pow (2.0f, std::floor (a.entre (0.0f, 4.5f) * 4.0f) / 4.0f); ind = a.entre (0.5f, 6.0f); tipo = (int) (a.u() * 3.0f); cuanto = a.entre (4.0f, 24.0f); }
            pan = 0.8f * a(); am = a.u() < 0.18f ? 0.0f : a.entre (0.5f, 1.0f); reparte (pan, gl, gr);
        }
        float v = tipo == 0 ? std::sin (kTau * o.f + ind * p.seno (hz * 1.41f / (float) m.fs)) : tipo == 1 ? o.pulso (hz / (float) m.fs, 0.3f) : nz();
        if (tipo == 0) { o.f += hz / (float) m.fs; if (o.f >= 1.0f) o.f -= 1.0f; }
        if (++paso >= (int) cuanto) { paso = 0; ret = v; }
        v = 0.65f * ret * am * (t < 0.17f ? 1.0f : cae (t - 0.17f, 0.03f));
        l = v * gl; r = v * gr;
    });
    m.quitaGraves (160.0f);
    m.funde (0.0005f, 0.01f);
}
inline void cScrape (Mesa& m)
{
    //  Un disco movido con la mano: adelante, atras y adelante. El tono y el brillo siguen a la velocidad.
    Osc o1, o2; Azar a (401); Svf f; int k = 0; float vel = 0.0f; Polo sv; sv.pon (m.fs, 38.0f);
    m.capa ([&] (float t, float& l, float& r)
    {
        const float obj = t < 0.115f ? std::sin (kTau * 0.5f * t / 0.115f) : t < 0.245f ? -0.85f * std::sin (kTau * 0.5f * (t - 0.115f) / 0.130f) : t < 0.43f ? 1.25f * std::sin (kTau * 0.5f * (t - 0.245f) / 0.185f) : 0.0f;
        vel = sv.bajo (obj);
        const float v = std::abs (vel);
        if ((k++ & 15) == 0) { const float x = f.ic1, y = f.ic2; f.pon (m.fs, 380.0f + 3400.0f * v, 1.5f); f.ic1 = x; f.ic2 = y; }
        const float s = 0.55f * o1.sierra (std::max (1.0e-5f, 330.0f * v / (float) m.fs)) + 0.45f * o2.sierra (std::max (1.0e-5f, 495.0f * v / (float) m.fs)) + 0.55f * a();
        l = r = f.banda (s) * std::min (1.0f, 2.2f * v);
    });
    m.satura (2.0f, 0.1f);
    m.quitaGraves (240.0f);
    m.sala (0.35f, 0.7f, 6000.0f, 3.0f, 400.0f, 0.08f);
}
inline void cBoom (Mesa& m)
{
    Osc o; const float inc = 1.0f / (float) m.fs;
    m.capa ([&] (float t, float& l, float& r) { l = r = o.seno ((31.0f + 62.0f * cae (t, 0.38f) + 60.0f * cae (t, 0.012f)) * inc) * sube (t, 0.002f) * (t < 0.35f ? 1.0f : cae (t - 0.35f, 0.62f)); });
    m.satura (2.4f, 0.05f);
    m.quitaAgudos (1800.0f);
}
inline void cTick (Mesa& m)
{
    m.parcial (5300.0f, 0.8f, 0.0032f, 0, 0.0f);  m.parcial (8150.0f, 0.6f, 0.0022f, 0, 1.0f);
    palo (m, 411, 7500.0f, 0.9f, 0.0007f, 1.2f);
    m.quitaGraves (2500.0f);
}
inline void cSwell (Mesa& m)
{
    //  Un plato y su sala, al reves. Acaba en seco, que es para lo que se usa.
    disco (m, 421, 130, 340.0f, 16000.0f, 0.85f, 0.45f, 1.5f, 0.2f, 0.9f, 0.002f);
    ruido (m, 422, 2600.0f, 0.0f, 0.18f, 0.7f, [] (float t) { return cae (t, 0.45f); });
    m.sala (1.7f, 1.4f, 7500.0f, 0.0f, 500.0f, 0.35f);
    m.quitaGraves (420.0f);
    m.funde (0.003f, 0.60f);
    m.alReves();
}
inline void cCrackl (Mesa& m)
{
    chasquidos (m, 431, 95.0f, 2.8f, 0.0022f);
    chasquidos (m, 432, 14.0f, 3.4f, 0.0060f);
    ruido (m, 433, 80.0f, 420.0f, 0.10f, 0.5f, [] (float) { return 1.0f; });
    m.funde (0.01f, 0.30f);
}
inline void cDrone (Mesa& m)
{
    sierras (m, 441, { { 33, 1.0f }, { 40, 0.6f }, { 45, 0.55f }, { 57, 0.16f } }, 5, 13.0f, 0.9f, 1.1f, [] (float) { return 1.0f; },
             [] (float t) { return 330.0f + 240.0f * std::sin (kTau * 0.19f * t - 0.8f); }, 0.2f);
    ruido (m, 442, 1200.0f, 5000.0f, 0.018f, 0.9f, [] (float) { return 1.0f; });
    m.coro (0.17f, 2.2f, 0.45f);
    m.sala (2.8f, 1.8f, 3200.0f, 0.0f, 140.0f, 0.35f);
    m.ancho (1.0f, 130.0f);
    m.funde (0.35f, 0.90f);
}

// =============================================================== D - TONOS
inline void dBass (Mesa& m)
{
    //  El bajo de la casa: dos sierras y una cuadrada por la escalera, con el seno debajo sujetando el fundamental. La 1.
    sierras (m, 501, { { 33, 1.0f } }, 2, 7.0f, 0.0f, 1.35f,
             [] (float t) { return sube (t, 0.0018f) * (0.55f * cae (t, 0.26f) + 0.45f * cae (t, 1.15f)); },
             [] (float t) { return 260.0f + 2300.0f * cae (t, 0.075f) + 760.0f * cae (t, 0.45f); }, 0.35f, 1.8f);
    m.quitaGraves (70.0f, 0.6f);
    Osc o; const float inc = 55.0f / (float) m.fs;
    m.capa ([&] (float t, float& l, float& r) { l = r = 0.40f * o.seno (inc) * sube (t, 0.003f) * (0.35f * cae (t, 0.30f) + 0.65f * cae (t, 1.25f)); });
    palo (m, 502, 2400.0f, 0.8f, 0.0024f, 0.16f);
    m.campana (950.0f, 0.8f, 3.0f);
    m.aprieta (-14.0f, 3.0f, 14.0f, 140.0f);
    m.satura (1.7f, 0.10f);
}
inline void dSawBass (Mesa& m)
{
    //  Reese: tres sierras que baten entre si y un seno una octava abajo. Re 2.
    sierras (m, 511, { { 38, 1.0f } }, 5, 19.0f, 0.55f, 0.9f,
             [] (float t) { return sube (t, 0.004f) * (0.25f * cae (t, 0.2f) + 0.75f * cae (t, 1.6f)); },
             [] (float t) { return 900.0f + 2600.0f * cae (t, 0.18f) + 330.0f * std::sin (kTau * 0.8f * t); }, 0.0f, 1.8f);
    m.quitaGraves (95.0f);
    Osc o; const float inc = 73.42f * 0.5f / (float) m.fs;
    m.capa ([&] (float t, float& l, float& r) { l = r = 0.38f * o.seno (inc) * sube (t, 0.004f) * cae (t, 1.5f); });
    m.aprieta (-14.0f, 3.0f, 10.0f, 120.0f);
    m.satura (1.9f, 0.05f);
    m.ancho (1.0f, 180.0f);
}
inline void dSubBass (Mesa& m)
{
    //  Re 1 con sus armonicos, para que se oiga tambien en un altavoz de telefono.
    Osc o; const float inc = 36.71f / (float) m.fs;
    m.capa ([&] (float t, float& l, float& r) { l = r = o.seno (inc * (1.0f + 0.9f * cae (t, 0.006f))) * sube (t, 0.002f) * (0.25f * cae (t, 0.18f) + 0.75f * cae (t, 1.3f)); });
    m.satura (3.6f, 0.30f, 0.80f);
    m.campana (170.0f, 0.7f, 5.0f);
    m.quitaAgudos (2400.0f);
}
inline void dStab (Mesa& m)
{
    //  El golpe de acorde de house: La menor con septima y novena, filtro que se cierra y sala de placa.
    sierras (m, 521, { { 57, 1.0f }, { 60, 0.95f }, { 64, 0.95f }, { 67, 0.9f }, { 71, 0.7f } }, 3, 11.0f, 0.75f, 1.6f,
             [] (float t) { return sube (t, 0.0015f) * (0.75f * cae (t, 0.115f) + 0.25f * cae (t, 0.32f)); },
             [] (float t) { return 560.0f + 5200.0f * cae (t, 0.070f); }, 0.25f, 1.5f);
    palo (m, 522, 3500.0f, 0.8f, 0.0015f, 0.25f);
    m.quitaGraves (170.0f);
    m.satura (1.35f, 0.05f);
    m.sala (1.1f, 1.2f, 6500.0f, 12.0f, 350.0f, 0.26f);
}
inline void dChord (Mesa& m)
{
    //  Do mayor con septima y novena, en piano electrico: la mano entera, un poco arpegiada. Do 3.
    const float n[5] = { 48, 55, 59, 62, 64 }, g[5] = { 0.95f, 0.70f, 0.62f, 0.66f, 0.72f }, p[5] = { 0.0f, -0.3f, 0.3f, -0.45f, 0.45f };
    for (int i = 0; i < 5; ++i) rhodes (m, n[i], g[i], 1.35f - 0.10f * (float) i, 1.65f, p[i]);
    m.satura (1.5f, 0.12f);
    m.graves (180.0f, -2.5f);  m.agudos (1700.0f, 5.0f);
    m.coro (0.62f, 1.3f, 0.45f);
    m.sala (1.3f, 1.3f, 5500.0f, 14.0f, 300.0f, 0.18f);
}
inline void dMinor (Mesa& m)
{
    //  La menor con septima, en polisintetizador: ataque blando y filtro a medio abrir. La 2.
    sierras (m, 531, { { 45, 0.8f }, { 52, 0.8f }, { 57, 0.9f }, { 60, 0.95f }, { 67, 0.75f } }, 3, 9.0f, 0.85f, 0.9f,
             [] (float t) { return sube (t, 0.018f) * (0.45f * cae (t, 0.45f) + 0.55f * cae (t, 1.35f)); },
             [] (float t) { return 640.0f + 2300.0f * cae (t, 0.45f) * sube (t, 0.03f); }, 0.3f, 1.2f);
    m.quitaGraves (90.0f);
    m.coro (0.45f, 1.8f, 0.50f);
    m.sala (1.7f, 1.5f, 5000.0f, 15.0f, 280.0f, 0.24f);
    m.ancho (1.0f, 160.0f);
}
inline void dPad (Mesa& m)
{
    //  El colchon: una nota con su octava, siete sierras por voz, abriendose despacio. La 3.
    sierras (m, 541, { { 57, 1.0f }, { 45, 0.20f }, { 69, 0.45f } }, 7, 17.0f, 1.0f, 0.7f,
             [] (float t) { return sube (t, 0.28f); },
             [] (float t) { return 850.0f + 2100.0f * sube (t, 1.4f) + 260.0f * std::sin (kTau * 0.35f * t); }, 0.15f, 1.1f);
    ruido (m, 542, 3500.0f, 11000.0f, 0.010f, 0.9f, [] (float t) { return sube (t, 0.5f); });
    m.quitaGraves (120.0f);
    m.coro (0.33f, 2.4f, 0.55f);
    m.sala (2.6f, 1.8f, 6000.0f, 20.0f, 260.0f, 0.36f);
    m.ancho (1.0f, 200.0f);
    m.funde (0.0f, 0.55f);
}
inline void dBell (Mesa& m)
{
    //  Campana de FM: dos parejas con su indice cayendo, y una sala que la deja colgada. Mi 5.
    const float hz = nota (76); const float inc = hz / (float) m.fs;
    Osc a, b, c, d;
    m.capa ([&] (float t, float& l, float& r)
    {
        const float x = std::sin (kTau * a.f + 2.4f * cae (t, 0.30f) * b.seno (inc * 3.5f));  a.f += inc; if (a.f >= 1.0f) a.f -= 1.0f;
        const float y = std::sin (kTau * c.f + 1.5f * cae (t, 0.12f) * d.seno (inc * 7.07f)); c.f += inc * 2.0f; if (c.f >= 1.0f) c.f -= 1.0f;
        const float e = sube (t, 0.0008f), v = 0.8f * x * cae (t, 0.62f), w = 0.30f * y * cae (t, 0.28f);
        l = e * (v + w);  r = e * (v - 0.35f * w);
    });
    m.parcial (hz * 1.003f, 0.25f, 0.9f, 0.6f, 1.0f);  m.parcial (hz * 0.5f, 0.10f, 0.7f, -0.6f, 0.0f);
    m.sala (2.2f, 1.6f, 8000.0f, 18.0f, 400.0f, 0.30f);
}
inline void dPluck (Mesa& m)
{
    //  La pua: sierra y cuadrada, el filtro cae en cuarenta milesimas. La 4.
    sierras (m, 551, { { 69, 1.0f }, { 57, 0.35f } }, 5, 10.0f, 0.8f, 1.9f,
             [] (float t) { return sube (t, 0.001f) * (0.7f * cae (t, 0.16f) + 0.3f * cae (t, 0.42f)); },
             [] (float t) { return 700.0f + 7800.0f * cae (t, 0.038f) + 900.0f * cae (t, 0.20f); }, 0.3f, 1.3f);
    m.quitaGraves (180.0f);  m.agudos (8000.0f, 1.5f);
    m.sala (1.2f, 1.3f, 7500.0f, 16.0f, 400.0f, 0.22f);
}
inline void dKey (Mesa& m)
{
    //  El piano electrico, una tecla. Mi 4.
    rhodes (m, 64, 1.0f, 1.05f, 1.90f, 0.0f);
    palo (m, 561, 1300.0f, 0.9f, 0.0040f, 0.10f);
    m.satura (1.5f, 0.15f);
    m.agudos (2000.0f, 4.0f);
    //  El tremolo que cruza de lado a lado, que es medio sonido de ese piano.
    const int n = m.n;
    if (! m.mono)
        for (int i = 0; i < n; ++i)
        {
            const float w = 0.16f * std::sin (kTau * 4.6f * (float) i / (float) m.fs);
            m.L[(size_t) i] *= 1.0f + w;  m.R[(size_t) i] *= 1.0f - w;
        }
    m.coro (0.7f, 1.1f, 0.30f);
    m.sala (1.0f, 1.2f, 6000.0f, 12.0f, 300.0f, 0.14f);
}
inline void dOrgan (Mesa& m)
{
    //  Las barras 888 000 001 con su percusion y el altavoz que gira. La 3.
    const float rz[9] = { 0.5f, 1.5f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 8.0f }, g[9] = { 0.8f, 0.55f, 0.9f, 0.45f, 0.10f, 0.12f, 0.0f, 0.0f, 0.10f };
    Osc o[9], pc; const float inc = 220.0f / (float) m.fs;
    m.capa ([&] (float t, float& l, float& r)
    {
        float v = 0;
        for (int i = 0; i < 9; ++i) if (g[i] > 0) v += g[i] * o[i].seno (inc * rz[i]);
        v += 0.7f * pc.seno (inc * 3.0f) * cae (t, 0.11f);
        v *= sube (t, 0.003f) * (t < 0.9f ? 1.0f : cae (t - 0.9f, 0.16f));
        const float gi = std::sin (kTau * 6.4f * t);
        l = v * (1.0f + 0.17f * gi);  r = v * (1.0f - 0.17f * gi);
    });
    palo (m, 571, 2600.0f, 0.8f, 0.0016f, 0.5f);
    m.satura (1.7f, 0.12f);
    m.coro (6.4f, 0.22f, 0.45f);
    m.sala (0.8f, 1.0f, 5000.0f, 8.0f, 300.0f, 0.12f);
}
inline void dBrass (Mesa& m)
{
    //  Metales de sintetizador: el filtro entra tarde y con ganas. Mi 3.
    sierras (m, 581, { { 52, 1.0f }, { 64, 0.45f } }, 5, 12.0f, 0.8f, 0.8f,
             [] (float t) { return sube (t, 0.022f) * (t < 0.55f ? 1.0f - 0.25f * t : 0.86f * cae (t - 0.55f, 0.14f)); },
             [] (float t) { return 420.0f + 3900.0f * sube (t, 0.075f) * (0.45f + 0.55f * cae (t, 0.32f)); }, 0.0f, 1.6f, 7.0f, 0.25f);
    m.quitaGraves (130.0f);  m.campana (1400.0f, 0.9f, 2.0f);
    m.satura (1.4f, 0.08f);
    m.sala (1.2f, 1.3f, 6000.0f, 14.0f, 300.0f, 0.18f);
}
inline void dString (Mesa& m)
{
    //  La seccion de cuerda: ocho arcos por nota, cada uno con su afinacion, el cuerpo de la madera y la sala. Do 4.
    sierras (m, 591, { { 60, 1.0f }, { 72, 0.28f } }, 8, 14.0f, 1.0f, 0.35f,
             [] (float t) { return sube (t, 0.16f); },
             [] (float t) { return 1900.0f + 3600.0f * sube (t, 0.5f); }, 0.0f, 0.9f, 9.0f, 0.2f);
    ruido (m, 592, 2500.0f, 8000.0f, 0.016f, 0.8f, [] (float t) { return sube (t, 0.1f) * (0.5f + 0.5f * cae (t, 0.4f)); });
    m.quitaGraves (170.0f);
    m.campana (320.0f, 1.2f, 2.5f);  m.campana (560.0f, 1.4f, -2.0f);  m.campana (1250.0f, 1.0f, -2.5f);  m.campana (2700.0f, 1.0f, 2.5f);
    m.coro (0.55f, 1.6f, 0.35f);
    m.sala (2.1f, 1.7f, 6500.0f, 18.0f, 260.0f, 0.30f);
    m.funde (0.0f, 0.45f);
}
inline void dFifth (Mesa& m)
{
    //  Quinta de potencia, ancha y saturada. La 2.
    sierras (m, 601, { { 45, 1.0f }, { 52, 0.9f }, { 57, 0.75f }, { 33, 0.5f } }, 5, 15.0f, 0.9f, 0.7f,
             [] (float t) { return sube (t, 0.003f) * (0.4f * cae (t, 0.25f) + 0.6f * cae (t, 0.85f)); },
             [] (float t) { return 900.0f + 4300.0f * cae (t, 0.22f); }, 0.2f, 2.2f);
    m.satura (2.0f, 0.10f);
    m.quitaGraves (60.0f);  m.campana (450.0f, 0.9f, -2.5f);
    m.sala (1.0f, 1.2f, 5500.0f, 10.0f, 250.0f, 0.16f);
    m.ancho (1.0f, 150.0f);
}
inline void dLead (Mesa& m)
{
    //  El solista: sierra y pulso, vibrato que entra tarde y su sala. Do 5.
    sierras (m, 611, { { 72, 1.0f }, { 60, 0.40f } }, 5, 9.0f, 0.65f, 1.3f,
             [] (float t) { return sube (t, 0.006f) * (0.25f * cae (t, 0.12f) + 0.75f * cae (t, 2.6f)); },
             [] (float t) { return 2300.0f + 4200.0f * cae (t, 0.13f); }, 0.4f, 1.6f, 13.0f, 0.28f);
    m.quitaGraves (240.0f);  m.campana (2900.0f, 0.9f, 2.0f);
    m.satura (1.35f, 0.06f);
    m.sala (1.5f, 1.4f, 7000.0f, 24.0f, 450.0f, 0.24f);
    m.funde (0.0f, 0.35f);
}
inline void dArp (Mesa& m)
{
    //  Para correr en semicorcheas: pulso corto, brillante y con aire a los lados. Sol 4.
    sierras (m, 621, { { 67, 1.0f }, { 79, 0.35f } }, 3, 8.0f, 0.9f, 2.1f,
             [] (float t) { return sube (t, 0.0008f) * cae (t, 0.105f); },
             [] (float t) { return 950.0f + 6800.0f * cae (t, 0.045f); }, 1.0f, 1.2f);
    m.quitaGraves (260.0f);
    m.sala (0.9f, 1.1f, 8500.0f, 10.0f, 500.0f, 0.20f);
}

//      nombre          hz  segundos  mono  96 kHz
inline constexpr Sonido kSonidos[64] = {
    { "KICK",       0.00f, 0.70f, true,  true,  aKick },      { "SNARE",      0.00f, 0.75f, false, true,  aSnare },
    { "HAT",        0.00f, 0.22f, false, false, aHat },       { "OPEN",       0.00f, 1.20f, false, false, aOpen },
    { "RIM",        0.00f, 0.50f, false, true,  aRim },       { "TOM LO",    86.00f, 1.40f, false, true,  aTomLo },
    { "TOM MI",   126.00f, 1.20f, false, true,  aTomMi },     { "TOM HI",   178.00f, 1.00f, false, true,  aTomHi },
    { "CLAP",       0.00f, 0.90f, false, false, aClap },      { "RIDE",       0.00f, 2.80f, false, false, aRide },
    { "CRASH",      0.00f, 3.00f, false, false, aCrash },     { "SHAKE",      0.00f, 0.30f, false, false, aShake },
    { "CONGA",    220.00f, 0.70f, false, true,  aConga },     { "COWBELL",     0.00f, 0.60f, false, true,  aCowbell },
    { "TAMB",       0.00f, 0.55f, false, false, aTamb },      { "SPLASH",     0.00f, 1.60f, false, false, aSplash },

    { "BD",         0.00f, 1.70f, true,  true,  bBombo },     { "SD",         0.00f, 0.60f, false, true,  bCaja },
    { "CH",         0.00f, 0.16f, true,  true,  bCh },        { "OH",         0.00f, 0.75f, true,  true,  bOh },
    { "RS",         0.00f, 0.10f, true,  true,  bRs },        { "LT",        73.00f, 1.20f, true,  true,  bLt },
    { "MT",       108.00f, 0.90f, true,  true,  bMt },        { "HT",       158.00f, 0.70f, true,  true,  bHt },
    { "CP",         0.00f, 0.70f, false, true,  bCp },        { "CY",         0.00f, 2.80f, false, true,  bCy },
    { "CB",       540.00f, 0.80f, true,  true,  bCb },        { "CLAVE",   2490.00f, 0.20f, false, false, bClave },
    { "MARACA",     0.00f, 0.09f, true,  false, bMaraca },    { "LC",       171.00f, 0.60f, true,  true,  bLc },
    { "MC",       257.00f, 0.45f, true,  true,  bMc },        { "HC",       389.00f, 0.35f, true,  true,  bHc },

    { "VINYL",      0.00f, 3.00f, false, false, cVinyl },     { "HISS",       0.00f, 3.00f, false, false, cHiss },
    { "RISER",      0.00f, 3.00f, false, true,  cRiser },     { "FALL",       0.00f, 2.60f, false, true,  cFall },
    { "IMPACT",     0.00f, 3.00f, false, true,  cImpact },    { "CLICK",      0.00f, 0.12f, false, false, cClick },
    { "STATIC",     0.00f, 0.60f, false, false, cStatic },    { "WIND",       0.00f, 3.00f, false, false, cWind },
    { "THUMP",      0.00f, 0.75f, true,  true,  cThump },     { "GLITCH",     0.00f, 0.26f, false, true,  cGlitch },
    { "SCRAPE",     0.00f, 0.55f, false, true,  cScrape },    { "BOOM",       0.00f, 3.00f, true,  true,  cBoom },
    { "TICK",       0.00f, 0.05f, true,  false, cTick },      { "SWELL",      0.00f, 2.40f, false, false, cSwell },
    { "CRACKL",     0.00f, 2.00f, false, false, cCrackl },    { "DRONE",      0.00f, 3.00f, false, true,  cDrone },

    { "BASS",      55.00f, 2.20f, true,  true,  dBass },      { "SAW BS",    73.42f, 2.20f, false, true,  dSawBass },
    { "SUB BS",    36.71f, 2.60f, true,  true,  dSubBass },   { "STAB",     220.00f, 1.50f, false, true,  dStab },
    { "CHORD",    130.81f, 3.00f, false, true,  dChord },     { "MINOR",    110.00f, 3.00f, false, true,  dMinor },
    { "PAD",      220.00f, 3.00f, false, true,  dPad },       { "BELL",     659.26f, 2.80f, false, true,  dBell },
    { "PLUCK",    440.00f, 1.60f, false, true,  dPluck },     { "KEY",      329.63f, 2.60f, false, true,  dKey },
    { "ORGAN",    220.00f, 1.60f, false, true,  dOrgan },     { "BRASS",    164.81f, 1.50f, false, true,  dBrass },
    { "STRING",   261.63f, 3.00f, false, true,  dString },    { "FIFTH",    110.00f, 2.20f, false, true,  dFifth },
    { "LEAD",     523.25f, 2.60f, false, true,  dLead },      { "ARP",      392.00f, 1.10f, false, true,  dArp },
};
