#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

// ============================================================================
//  Fabrica — COMO SE HACEN LOS SESENTA Y CUATRO SONIDOS DE FABRICA.
//
//  La version anterior era una formula por sonido -un seno que cae, ruido por
//  un filtro, dos operadores de FM- y se oia a eso: «suena a juguete». Un
//  sonido de estudio no es UNA formula, es una MEZCLA: ataque, cuerpo y aire
//  por separado, cada uno con su caida, y despues lo que hace la mesa -ecualizar,
//  comprimir, saturar- y la sala en la que esta. Aqui cada sonido se monta asi.
//
//    capas      ataque / cuerpo / ruido, cada una con su envolvente
//    modos      platillos, parches y campanas: decenas de parciales que se
//               apagan cada uno a su ritmo, no seis cuadradas
//    unisono    las sierras van de cinco a siete por nota, repartidas en el
//               estereo, por un filtro de escalera de cuatro polos
//    mesa       ecualizador, compresor con ataque y saturacion
//    sala       una red de retardos de ocho lineas, corta para la bateria y
//               larga para lo que tiene que respirar
//
//  NO DEPENDE DE JUCE a proposito: se compila sola y se mide fuera de la app.
//  Todo sale de semillas fijas: el mismo sonido en cada arranque y telefono.
//
//  LA TASA DE TRABAJO la elige cada sonido: 96 kHz los que saturan o llevan
//  flancos -el doblado cae fuera y el diezmado se lo lleva- y 48 los lineales.
// ============================================================================
namespace Fabrica
{
    static constexpr double kSalida = 48000.0;
    static constexpr float  kTau    = 6.28318530717958647692f;
    using Tira = std::vector<float>;

    struct Azar
    {
        uint32_t s;
        explicit Azar (uint32_t semilla) : s (semilla * 2654435761u ^ 0x9E3779B9u) { if (s == 0) s = 1; for (int i = 0; i < 4; ++i) u(); }
        float u() noexcept { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.0f / 16777216.0f); }
        float operator()() noexcept { return u() * 2.0f - 1.0f; }
        float entre (float a, float b) noexcept { return a + (b - a) * u(); }
    };

    inline float cae (float t, float tau) noexcept { return t <= 0.0f ? 1.0f : std::exp (-t / tau); }
    //  Subida en coseno: ni un clic ni una rampa que se oiga.
    inline float sube (float t, float dur) noexcept
    {
        if (t <= 0.0f) return 0.0f;
        if (t >= dur)  return 1.0f;
        return 0.5f - 0.5f * std::cos (kTau * 0.5f * t / dur);
    }
    inline float tanhR (float x) noexcept
    {
        if (x >  3.0f) return  1.0f;
        if (x < -3.0f) return -1.0f;
        const float q = x * x;
        return x * (27.0f + q) / (27.0f + 9.0f * q);
    }
    inline float nota (float midi) noexcept { return 440.0f * std::pow (2.0f, (midi - 69.0f) / 12.0f); }
    inline float cents (float c) noexcept   { return std::pow (2.0f, c / 1200.0f); }
    inline void  reparte (float pan, float& l, float& r) noexcept   // potencia constante; en medio, 1 y 1
    {
        const float a = (std::max (-1.0f, std::min (1.0f, pan)) + 1.0f) * kTau * 0.125f;
        l = std::cos (a) * 1.41421356f;  r = std::sin (a) * 1.41421356f;
    }

    // ------------------------------------------------------------------ filtros
    struct Svf   // dos polos, topologia TPT
    {
        float ic1 = 0, ic2 = 0, k = 2, a1 = 0, a2 = 0, a3 = 0;
        void pon (double fs, float hz, float q) noexcept
        {
            const float f = std::max (15.0f, std::min ((float) (fs * 0.47), hz));
            const float g = std::tan (kTau * 0.5f * f / (float) fs);
            k = 1.0f / std::max (0.05f, q);
            a1 = 1.0f / (1.0f + g * (g + k));  a2 = g * a1;  a3 = g * a2;
        }
        void pasa (float x, float& lo, float& bp, float& hi) noexcept
        {
            const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1 + 1.0e-20f;  ic2 = 2.0f * v2 - ic2;
            lo = v2;  bp = v1 * k;  hi = x - k * v1 - v2;   // la banda, a ganancia uno en el centro
        }
        float bajo  (float x) noexcept { float l, b, h; pasa (x, l, b, h); return l; }
        float banda (float x) noexcept { float l, b, h; pasa (x, l, b, h); return b; }
        float alto  (float x) noexcept { float l, b, h; pasa (x, l, b, h); return h; }
    };

    struct Polo
    {
        float z = 0, a = 1;
        void pon (double fs, float hz) noexcept { a = 1.0f - std::exp (-kTau * hz / (float) fs); }
        float bajo (float x) noexcept { z += a * (x - z) + 1.0e-20f; return z; }
        float alto (float x) noexcept { return x - bajo (x); }
    };

    //  EL FILTRO DE ESCALERA: cuatro polos con la realimentacion resuelta y saturada. Es lo que le da cuerpo a una sierra.
    struct Escalera
    {
        float s[4] {}, G = 0, k = 0, div = 1;
        void pon (double fs, float hz, float reso) noexcept
        {
            const float f = std::max (20.0f, std::min ((float) (fs * 0.45), hz));
            const float g = std::tan (kTau * 0.5f * f / (float) fs);
            G = g / (1.0f + g);  k = reso;  div = 1.0f / (1.0f + g);
        }
        float operator() (float x) noexcept
        {
            const float sig = (((s[0] * G + s[1]) * G + s[2]) * G + s[3]) * div;
            float v = tanhR ((x * (1.0f + 0.5f * k) - k * sig) / (1.0f + k * G * G * G * G));
            for (float& e : s) { const float d = (v - e) * G; v = d + e; e = v + d + 1.0e-20f; }
            return v;
        }
    };

    struct Biq   // ecualizador de la norma RBJ
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        float operator() (float x) noexcept
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2 + 1.0e-20f;  z2 = b2 * x - a2 * y;
            return y;
        }
        static Biq hecho (float b0, float b1, float b2, float a0, float a1, float a2)
        { Biq q; q.b0 = b0 / a0; q.b1 = b1 / a0; q.b2 = b2 / a0; q.a1 = a1 / a0; q.a2 = a2 / a0; return q; }
        static Biq campana (double fs, float hz, float q, float db)
        {
            const float A = std::pow (10.0f, db / 40.0f), w = kTau * hz / (float) fs, al = std::sin (w) / (2.0f * q), c = std::cos (w);
            return hecho (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
        }
        static Biq repisa (double fs, float hz, float db, bool agudos)
        {
            const float A = std::pow (10.0f, db / 40.0f), w = kTau * hz / (float) fs, c = std::cos (w), al = std::sin (w) * 0.70710678f;
            const float r = 2.0f * std::sqrt (A) * al, s = agudos ? 1.0f : -1.0f;
            return hecho (A * ((A + 1) + s * (A - 1) * c + r), -s * 2 * A * ((A - 1) + s * (A + 1) * c), A * ((A + 1) + s * (A - 1) * c - r),
                          (A + 1) - s * (A - 1) * c + r, s * 2 * ((A - 1) - s * (A + 1) * c), (A + 1) - s * (A - 1) * c - r);
        }
        static Biq corte (double fs, float hz, bool alto, float q = 0.7071f)
        {
            const float w = kTau * hz / (float) fs, al = std::sin (w) / (2.0f * q), c = std::cos (w);
            return alto ? hecho ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al)
                        : hecho ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
        }
    };

    // ---------------------------------------------------------------- osciladores
    inline float blep (float t, float dt) noexcept
    {
        if (t < dt)        { const float x = t / dt;         return x + x - x * x - 1.0f; }
        if (t > 1.0f - dt) { const float x = (t - 1.0f) / dt; return x * x + x + x + 1.0f; }
        return 0.0f;
    }
    struct Osc
    {
        float f = 0;   // fase 0..1
        float sierra (float inc) noexcept  { f += inc; if (f >= 1.0f) f -= 1.0f; return 2.0f * f - 1.0f - blep (f, inc); }
        float pulso (float inc, float ancho) noexcept
        {
            f += inc; if (f >= 1.0f) f -= 1.0f;
            float g = f - ancho; if (g < 0.0f) g += 1.0f;
            return (f < ancho ? 1.0f : -1.0f) + blep (f, inc) - blep (g, inc) - (2.0f * ancho - 1.0f);
        }
        float seno (float inc) noexcept    { f += inc; if (f >= 1.0f) f -= 1.0f; return std::sin (kTau * f); }
        float triangulo (float inc) noexcept { f += inc; if (f >= 1.0f) f -= 1.0f; return 4.0f * std::abs (f - 0.5f) - 1.0f; }
    };

    // ------------------------------------------------------------------ la mesa
    struct Mesa
    {
        double fs;
        int n;
        bool mono;
        Tira L, R;

        Mesa (float segundos, bool unCanal, bool doble)
            : fs (doble ? 96000.0 : 48000.0), n ((int) (segundos * (float) fs)), mono (unCanal),
              L ((size_t) n, 0.0f), R (unCanal ? 0 : (size_t) n, 0.0f) {}

        //  UNA CAPA: f (t, l, r) suma en los dos canales. En mono se dobla a uno.
        template <typename F> void capa (F&& f, float desde = 0.0f, float hasta = 100.0f)
        {
            const int a = std::max (0, (int) (desde * (float) fs)), b = std::min (n, (int) (hasta * (float) fs));
            const float dt = 1.0f / (float) fs;
            for (int i = a; i < b; ++i)
            {
                float l = 0.0f, r = 0.0f;
                f ((float) (i - a) * dt, l, r);
                if (mono) L[(size_t) i] += 0.5f * (l + r);
                else    { L[(size_t) i] += l;  R[(size_t) i] += r; }
            }
        }

        //  UN PARCIAL que se apaga solo: una rotacion compleja, cuatro productos por muestra.
        void parcial (float hz, float amp, float tau, float pan, float fase, float desde = 0.0f, float ataque = 0.0f)
        {
            if (hz >= (float) fs * 0.45f || std::abs (amp) < 1.0e-9f) return;
            const float w = kTau * hz / (float) fs, c = std::cos (w), s = std::sin (w);
            const float d = std::exp (-1.0f / (tau * (float) fs));
            float x = std::cos (fase), y = std::sin (fase), gl, gr;
            reparte (mono ? 0.0f : pan, gl, gr);
            const int a = (int) (desde * (float) fs);
            const int b = std::min (n, a + (int) (tau * 9.2f * (float) fs));   // -80 dB
            const float dA = ataque > 0.0f ? 1.0f / (ataque * (float) fs) : 1.0f;
            float sub = ataque > 0.0f ? 0.0f : 1.0f, e = amp;
            for (int i = std::max (0, a); i < b; ++i)
            {
                const float nx = c * x - s * y;  y = s * x + c * y;  x = nx;
                if (sub < 1.0f) sub = std::min (1.0f, sub + dA);
                const float v = y * e * sub;
                L[(size_t) i] += v * gl;
                if (! mono) R[(size_t) i] += v * gr;
                e *= d;
            }
        }

        template <typename F> void cada (F&& f)    // proceso canal a canal
        { f (L); if (! mono) f (R); }

        void eq (Biq q) { cada ([q] (Tira& t) { auto b = q; for (auto& v : t) v = b (v); }); }
        void campana (float hz, float q, float db) { eq (Biq::campana (fs, hz, q, db)); }
        void agudos (float hz, float db)           { eq (Biq::repisa (fs, hz, db, true)); }
        void graves (float hz, float db)           { eq (Biq::repisa (fs, hz, db, false)); }
        void quitaGraves (float hz, float q = 0.7071f) { eq (Biq::corte (fs, hz, true, q)); }
        void quitaAgudos (float hz, float q = 0.7071f) { eq (Biq::corte (fs, hz, false, q)); }

        float pico() const
        {
            float p = 1.0e-9f;
            for (auto v : L) p = std::max (p, std::abs (v));
            for (auto v : R) p = std::max (p, std::abs (v));
            return p;
        }
        void ganancia (float g) { cada ([g] (Tira& t) { for (auto& v : t) v *= g; }); }
        void aPico (float p)    { ganancia (p / pico()); }

        //  SATURAR: primero se lleva a pico uno, para que el empuje diga lo mismo en todos. `par` mete armonicos pares.
        void satura (float empuje, float par = 0.0f, float mezcla = 1.0f)
        {
            aPico (1.0f);
            const float cero = std::tanh (par), nor = 1.0f / std::tanh (empuje);
            cada ([=] (Tira& t) { for (auto& v : t) { const float h = (std::tanh (empuje * v + par) - cero) * nor; v += mezcla * (h - v); } });
        }

        //  COMPRESOR de mesa, enlazado: el ataque deja pasar el golpe y sujeta el cuerpo, que es lo que se oye como pegada.
        void aprieta (float umbralDb, float ratio, float ataqueMs, float sueltaMs)
        {
            aPico (1.0f);
            const float aA = std::exp (-1.0f / (ataqueMs * 0.001f * (float) fs)), aS = std::exp (-1.0f / (sueltaMs * 0.001f * (float) fs));
            const float umbral = std::pow (10.0f, umbralDb / 20.0f), exp1 = 1.0f / ratio - 1.0f;
            float e = 0.0f, g = 1.0f;
            for (int i = 0; i < n; ++i)
            {
                const float x = std::max (std::abs (L[(size_t) i]), mono ? 0.0f : std::abs (R[(size_t) i]));
                e = x > e ? aA * e + (1.0f - aA) * x : aS * e + (1.0f - aS) * x;
                if ((i & 7) == 0) g = e > umbral ? std::pow (e / umbral, exp1) : 1.0f;
                L[(size_t) i] *= g;
                if (! mono) R[(size_t) i] *= g;
            }
        }

        //  LA SALA. Rebotes tempranos y ocho lineas que se realimentan por una matriz de Householder, con los agudos
        //  cayendo antes que los graves y una modulacion lenta que le quita el timbre metalico a la cola.
        void sala (float rt, float tam, float brillo, float previo, float quita, float mezcla, uint32_t semilla = 7)
        {
            static constexpr float ms[8] = { 23.3f, 27.1f, 31.7f, 37.9f, 41.3f, 47.7f, 53.9f, 59.3f };
            Azar az (semilla);
            const int nl = 8;
            std::vector<Tira> lin ((size_t) nl);
            int   pos[8];   float g[8], largo[8], lfo[8], inc[8];   Polo damp[8];
            for (int i = 0; i < nl; ++i)
            {
                largo[i] = ms[i] * tam * 0.001f * (float) fs;
                lin[(size_t) i].assign ((size_t) (largo[i] + 64.0f), 0.0f);
                pos[i] = 0;
                g[i]   = std::pow (10.0f, -3.0f * largo[i] / (float) fs / rt);
                damp[i].pon (fs, brillo);
                lfo[i] = az.u();  inc[i] = az.entre (0.25f, 0.9f) / (float) fs;
            }
            struct Difusor
            {
                Tira b; int p = 0; float g = 0.62f;
                float operator() (float x) noexcept
                {
                    float& z = b[(size_t) p];  const float y = z - g * x;  z = x + g * y;
                    if (++p >= (int) b.size()) p = 0;
                    return y;
                }
            };
            Difusor difL[3], difR[3];
            static constexpr float dms[3] = { 2.9f, 5.3f, 8.9f };
            for (int i = 0; i < 3; ++i)
            {
                difL[i].b.assign ((size_t) (dms[i] * tam * 0.001f * (float) fs) + 1, 0.0f);
                difR[i].b.assign ((size_t) (dms[i] * 1.13f * tam * 0.001f * (float) fs) + 1, 0.0f);
            }
            static constexpr float et[6] = { 4.7f, 9.1f, 13.3f, 19.7f, 26.3f, 33.1f };
            const int pre = (int) (previo * 0.001f * (float) fs);
            Polo qL, qR; qL.pon (fs, quita); qR.pon (fs, quita);
            Polo q2L, q2R; q2L.pon (fs, quita); q2R.pon (fs, quita);
            const float norm = std::sqrt (std::max (0.05f, 1.0f - g[3] * g[3]));   // misma energia con cola corta que larga
            Tira oL ((size_t) n, 0.0f), oR (mono ? 0 : (size_t) n, 0.0f);
            float desp[8] {};
            for (int i = 0; i < n; ++i)
            {
                const int j = i - pre;
                float xl = j >= 0 ? L[(size_t) j] : 0.0f, xr = j >= 0 ? (mono ? xl : R[(size_t) j]) : 0.0f;
                xl = q2L.alto (qL.alto (xl));  xr = q2R.alto (qR.alto (xr));
                float temL = 0.0f, temR = 0.0f;
                for (int e = 0; e < 6; ++e)
                {
                    const int r = j - (int) (et[e] * tam * 0.001f * (float) fs);
                    if (r < 0) break;
                    const float a = 0.55f * std::pow (0.82f, (float) e);
                    const float il = L[(size_t) r], ir = mono ? il : R[(size_t) r];
                    if (e & 1) { temL += a * il; temR += a * 0.6f * il; } else { temR += a * ir; temL += a * 0.6f * ir; }
                }
                for (auto& d : difL) xl = d (xl);
                for (auto& d : difR) xr = d (xr);
                float s[8], suma = 0.0f;
                for (int k = 0; k < nl; ++k)
                {
                    if ((i & 15) == 0) { lfo[k] += inc[k] * 16.0f; if (lfo[k] >= 1.0f) lfo[k] -= 1.0f; desp[k] = largo[k] + 6.0f * std::sin (kTau * lfo[k]); }
                    const int   tamL = (int) lin[(size_t) k].size();
                    float       p = (float) pos[k] - desp[k];  if (p < 0.0f) p += (float) tamL;
                    const int   a = (int) p, b = a + 1 >= tamL ? 0 : a + 1;
                    const float fr = p - (float) a;
                    s[k] = damp[k].bajo ((lin[(size_t) k][(size_t) a] * (1.0f - fr) + lin[(size_t) k][(size_t) b] * fr) * g[k]);
                    suma += s[k];
                }
                suma *= 0.25f;
                for (int k = 0; k < nl; ++k)
                {
                    lin[(size_t) k][(size_t) pos[k]] = s[k] - suma + ((k & 1) ? xr : xl) * 0.5f;
                    if (++pos[k] >= (int) lin[(size_t) k].size()) pos[k] = 0;
                }
                const float yl = (s[0] - s[2] + s[4] - s[6]) * norm + (s[1] + s[5]) * 0.4f * norm + 0.30f * temL;
                const float yr = (s[1] - s[3] + s[5] - s[7]) * norm + (s[0] + s[4]) * 0.4f * norm + 0.30f * temR;
                if (mono) oL[(size_t) i] = 0.5f * (yl + yr);
                else    { oL[(size_t) i] = yl; oR[(size_t) i] = yr; }
            }
            for (int i = 0; i < n; ++i)
            {
                L[(size_t) i] += mezcla * oL[(size_t) i];
                if (! mono) R[(size_t) i] += mezcla * oR[(size_t) i];
            }
        }

        //  CORO de tres voces: ancho sin sacar nada del centro.
        void coro (float hz, float fondoMs, float mezcla)
        {
            if (mono) return;
            Tira l = L, r = R;
            float f = 0.0f;
            for (int i = 0; i < n; ++i)
            {
                f += hz / (float) fs; if (f >= 1.0f) f -= 1.0f;
                float yl = 0.0f, yr = 0.0f;
                for (int v = 0; v < 3; ++v)
                {
                    const float m = std::sin (kTau * (f + (float) v / 3.0f));
                    const float d = (9.0f + 3.0f * (float) v + fondoMs * m) * 0.001f * (float) fs;
                    const float p = (float) i - d;
                    if (p < 0.0f) continue;
                    const int a = (int) p; const float fr = p - (float) a;
                    const float vl = l[(size_t) a] * (1 - fr) + l[(size_t) std::min (a + 1, n - 1)] * fr;
                    const float vr = r[(size_t) a] * (1 - fr) + r[(size_t) std::min (a + 1, n - 1)] * fr;
                    if (v == 0) { yl += vl; yr += 0.3f * vr; } else if (v == 1) { yl += 0.6f * vl; yr += 0.6f * vr; } else { yr += vr; yl += 0.3f * vl; }
                }
                L[(size_t) i] += mezcla * (yl * 0.6f);
                R[(size_t) i] += mezcla * (yr * 0.6f);
            }
        }

        //  ESTRECHAR: 0 es mono, 1 lo deja como estaba. Los graves, siempre al centro.
        void ancho (float a, float gravesHz = 0.0f)
        {
            if (mono) return;
            Polo q, q2; if (gravesHz > 0.0f) { q.pon (fs, gravesHz); q2.pon (fs, gravesHz); }
            for (int i = 0; i < n; ++i)
            {
                const float m = 0.5f * (L[(size_t) i] + R[(size_t) i]);
                float s = 0.5f * (L[(size_t) i] - R[(size_t) i]) * a;
                if (gravesHz > 0.0f) s = q2.alto (q.alto (s));
                L[(size_t) i] = m + s;  R[(size_t) i] = m - s;
            }
        }

        void alReves() { cada ([] (Tira& t) { std::reverse (t.begin(), t.end()); }); }

        void funde (float entrada, float salida)
        {
            const int a = (int) (entrada * (float) fs), b = (int) (salida * (float) fs);
            cada ([=] (Tira& t)
            {
                for (int i = 0; i < a && i < n; ++i) t[(size_t) i] *= sube ((float) i, (float) a);
                for (int i = 0; i < b && i < n; ++i) t[(size_t) (n - 1 - i)] *= sube ((float) i, (float) b);
            });
        }
    };

    // ------------------------------------------------------- piezas que se repiten
    //  RUIDO por una banda, con su parte comun y su parte propia de cada canal.
    template <typename Env>
    inline void ruido (Mesa& m, uint32_t semilla, float hzAlto, float hzBajo, float amp, float anchura, Env&& env,
                       float desde = 0.0f, float hasta = 100.0f, float q = 0.7071f)
    {
        Azar c (semilla), a (semilla + 101), b (semilla + 211);
        Svf hl, hr, bl, br;
        if (hzAlto > 0) { hl.pon (m.fs, hzAlto, q); hr = hl; }
        if (hzBajo > 0) { bl.pon (m.fs, hzBajo, q); br = bl; }
        const float comun = std::sqrt (1.0f - anchura), propio = std::sqrt (anchura);
        m.capa ([&] (float t, float& l, float& r)
        {
            const float x = c(), e = amp * env (t);
            l = comun * x + propio * a();  r = comun * x + propio * b();
            if (hzAlto > 0) { l = hl.alto (l); r = hr.alto (r); }
            if (hzBajo > 0) { l = bl.bajo (l); r = br.bajo (r); }
            l *= e;  r *= e;
        }, desde, hasta);
    }
    //  UN DISCO DE LATON: parciales sin relacion entre si, mas juntos segun suben, cada uno con su caida y su sitio.
    inline void disco (Mesa& m, uint32_t semilla, int cuantos, float grave, float agudo, float tauGrave, float tauAgudo,
                       float amp, float inclina, float anchura, float florece, float desde = 0.0f)
    {
        Azar a (semilla);
        for (int i = 0; i < cuantos; ++i)
        {
            const float x  = ((float) i + a.u()) / (float) cuantos;
            const float hz = grave * std::pow (agudo / grave, std::pow (x, 0.72f));
            const float oct = std::log2 (hz / grave) / std::log2 (agudo / grave);
            const float tau = tauGrave * std::pow (tauAgudo / tauGrave, oct) * a.entre (0.6f, 1.45f);
            const float g   = amp * std::pow (10.0f, inclina * std::log2 (hz / 3000.0f) / 20.0f) * a.entre (0.35f, 1.0f) / std::sqrt ((float) cuantos);
            m.parcial (hz, g, tau, a() * anchura, a.u() * kTau, desde, florece * a.entre (0.3f, 1.2f) * (0.3f + oct));
        }
    }
    //  UN PARCHE: el fundamental cae un poco y los modos de arriba se van antes.
    inline void parche (Mesa& m, float hz, float cuanto, float tauCae, float tau, float amp, const float* razon, const float* nivel,
                        const float* vida, int modos)
    {
        std::vector<Osc> o ((size_t) modos);
        const float inc = 1.0f / (float) m.fs;
        m.capa ([&] (float t, float& l, float& r)
        {
            const float f = hz * (1.0f + cuanto * cae (t, tauCae));
            float v = 0.0f;
            for (int i = 0; i < modos; ++i)
            {
                const float e = cae (t, tau * vida[i]);
                if (e > 1.0e-4f) v += nivel[i] * e * o[(size_t) i].seno (f * razon[i] * inc);
            }
            l = r = amp * v * sube (t, 0.0006f);
        });
    }
    //  EL PALO: un chasquido de ruido con su banda, de pocas milesimas.
    inline void palo (Mesa& m, uint32_t semilla, float hz, float q, float tau, float amp, float desde = 0.0f, float pan = 0.0f)
    {
        Azar a (semilla); Svf f; f.pon (m.fs, hz, q);
        float gl, gr; reparte (pan, gl, gr);
        m.capa ([&] (float t, float& l, float& r) { const float v = amp * f.banda (a()) * cae (t, tau) * sube (t, 0.0002f); l = v * gl; r = v * gr; },
                desde, desde + tau * 10.0f);
    }
    //  LAS SIERRAS EN UNISONO de una nota, repartidas de lado a lado, por dos escaleras (una por canal).
    struct Voz { float midi, nivel; };
    template <typename Amp, typename Corte>
    inline void sierras (Mesa& m, uint32_t semilla, const std::vector<Voz>& notas, int unisono, float desafina, float anchura,
                         float reso, Amp&& amp, Corte&& corte, float cuadrada = 0.0f, float empuje = 1.0f, float vibrato = 0.0f, float vibraEn = 0.3f)
    {
        struct Uno { Osc o; float inc, gl, gr; bool cuad; };
        std::vector<Uno> us;
        Azar a (semilla);
        float suma = 0.0f;
        for (const auto& nt : notas)
            for (int u = 0; u < unisono; ++u)
            {
                const float x = unisono == 1 ? 0.0f : 2.0f * (float) u / (float) (unisono - 1) - 1.0f;
                Uno v; v.o.f = a.u();
                v.inc = nota (nt.midi) * cents (desafina * (x + 0.18f * a())) / (float) m.fs;
                const float g = nt.nivel * (1.0f - 0.35f * std::abs (x));
                reparte (((u & 1) ? -x : x) * anchura, v.gl, v.gr);
                v.gl *= g;  v.gr *= g;  suma += g * g;
                v.cuad = a.u() < cuadrada;
                us.push_back (v);
            }
        const float nor = 0.55f * empuje / std::sqrt (suma);
        Escalera fl, fr;
        int cont = 0;
        float mod = 1.0f;
        m.capa ([&] (float t, float& l, float& r)
        {
            if ((cont++ & 15) == 0)
            {
                const float hz = corte (t);
                fl.pon (m.fs, hz, reso);  fr.pon (m.fs, hz, reso);
                if (vibrato > 0.0f) mod = cents (vibrato * sube (t - vibraEn, 0.5f) * std::sin (kTau * 5.3f * t));
            }
            for (auto& u : us)
            {
                const float v = u.cuad ? 0.8f * u.o.pulso (u.inc * mod, 0.42f) : u.o.sierra (u.inc * mod);
                l += v * u.gl;  r += v * u.gr;
            }
            const float e = amp (t);
            l = fl (l * nor) * e;
            r = m.mono ? l : fr (r * nor) * e;
        });
    }

    //  EL PIANO ELECTRICO: portadora con su modulador y la lengueta catorce veces arriba, que es el «tin» del ataque.
    inline void rhodes (Mesa& m, float midi, float nivel, float tau, float dureza, float pan)
    {
        Osc p, q, lp, lq, s;
        const float hz = nota (midi), i1 = hz / (float) m.fs;
        float gl, gr; reparte (pan, gl, gr);
        m.capa ([&] (float t, float& l, float& r)
        {
            const float ind = dureza * (0.35f + 0.65f * cae (t, 0.22f)) * cae (t, tau * 1.3f);
            const float x = std::sin (kTau * p.f + ind * q.seno (i1 * 1.0005f));  p.f += i1; if (p.f >= 1.0f) p.f -= 1.0f;
            const float tin = std::sin (kTau * lp.f + 0.9f * cae (t, 0.03f) * lq.seno (i1 * 14.0f)); lp.f += i1 * 7.0f; if (lp.f >= 1.0f) lp.f -= 1.0f;
            const float v = nivel * sube (t, 0.0012f) * (x * cae (t, tau) + 0.11f * dureza * tin * cae (t, 0.055f) + 0.22f * s.seno (i1 * 2.0f) * cae (t, tau * 0.5f));
            l = v * gl;  r = v * gr;
        });
    }

    #include "FabricaSonidos.h"

    // ------------------------------------------------------------------ la salida
    //  De 96 a 48 con un paso bajo de 63 coeficientes: por encima de 24 kHz, -80 dB.
    inline Tira mitad (const Tira& x)
    {
        static const std::vector<float> h = []
        {
            const int N = 63, c = N / 2;
            std::vector<float> k ((size_t) N);
            double s = 0;
            for (int i = 0; i < N; ++i)
            {
                const double y = i - c, w = 0.42 + 0.5 * std::cos (M_PI * y / (c + 1)) + 0.08 * std::cos (2 * M_PI * y / (c + 1));
                const double v = (i == c ? 0.46 : std::sin (M_PI * 0.46 * y) / (M_PI * y)) * w;
                k[(size_t) i] = (float) v;  s += v;
            }
            for (auto& v : k) v = (float) (v / s);
            return k;
        }();
        const int N = (int) h.size(), c = N / 2, n = (int) x.size() / 2;
        Tira y ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            float v = 0;
            const int o = 2 * i - c;
            const int a = std::max (0, -o), b = std::min (N, (int) x.size() - o);
            for (int j = a; j < b; ++j) v += h[(size_t) j] * x[(size_t) (o + j)];
            y[(size_t) i] = v;
        }
        return y;
    }

    //  EL SONIDO, a 48 kHz y a pico uno. `R` vacia si nace en un solo canal. El nivel lo pone Kits::render.
    inline void rinde (int indice, bool estereo, Tira& L, Tira& R)
    {
        const auto& s = kSonidos[std::max (0, std::min (63, indice))];
        Mesa m (s.segundos, s.mono || ! estereo, s.doble);
        s.hace (m);
        m.quitaGraves (22.0f);
        m.aPico (1.0f);
        L = s.doble ? mitad (m.L) : std::move (m.L);
        R = m.mono ? Tira() : s.doble ? mitad (m.R) : std::move (m.R);

        //  LA COLA QUE YA NO SE OYE NO SE GUARDA: por debajo de -64 dB hasta el final, fuera. Y se cierra a cero.
        int fin = (int) L.size();
        const float suelo = 6.0e-4f;
        while (fin > 2400 && std::abs (L[(size_t) (fin - 1)]) < suelo && (R.empty() || std::abs (R[(size_t) (fin - 1)]) < suelo)) --fin;
        fin = std::min ((int) L.size(), fin + 240);
        L.resize ((size_t) fin);  if (! R.empty()) R.resize ((size_t) fin);
        //  Y si a la cola le quedaba voz, se apaga en vez de cortarse. Lo que acaba arriba -una subida, un plato al
        //  reves- no se toca: acabar en seco es lo suyo.
        double todo = 1.0e-12, fondo = 0.0;
        const int v = std::min (fin, 960);
        for (int i = 0; i < fin; ++i) { const double e = (double) L[(size_t) i] * L[(size_t) i]; todo = std::max (todo, e); if (i >= fin - v) fondo += e / v; }
        const bool viva = fondo > 1.0e-6 * todo && fondo < 0.02 * todo;
        const int cola = std::min (fin / 4, viva ? 24000 : 960);
        for (int i = 0; i < cola; ++i)
        {
            const float w = sube ((float) i, (float) cola);
            L[(size_t) (fin - 1 - i)] *= w;
            if (! R.empty()) R[(size_t) (fin - 1 - i)] *= w;
        }
    }
}
