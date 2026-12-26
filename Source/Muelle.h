#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

// ============================================================================
//  EL MUELLE: un tanque de dos muelles, con su dispersion de verdad.
//
//  Del telefono: «no suena a spring, suena muy metalico, y tampoco se puede
//  controlar como se estira el muelle».
//
//  El modelo es el parametrico de Valimaki, Parker y Abel (JAES 2010). Un muelle
//  helicoidal no deja pasar todo a la misma velocidad: por debajo de su
//  frecuencia de transicion, cuanto mas cerca de ella mas tarda la onda. Un golpe
//  sale por la otra punta como un CHIRRIDO y, como rebota entre los dos extremos
//  y cada viaje vuelve a dispersarlo, el segundo rebote esta mas estirado que el
//  primero y el tercero mas que el segundo. Eso es el «boing».
//
//  Se hace con una cadena LARGA de allpass estirados, (a + z^-K)/(1 + a z^-K)
//  con K = fs / (2 fc), DENTRO del lazo. Larga quiere decir de quince a ciento
//  veinte: con ocho no hay chirrido, hay un peine, y eso es lo metalico.
//
//  EL ESTIRON ES CUANTAS ETAPAS DISPERSAN, no el coeficiente: subir el
//  coeficiente solo junta el retardo contra la transicion y en los medios lo
//  QUITA (a 2 kHz, 4.0 ms con 0.62 y 2.1 con 0.80). Una etapa con a = 0 es un
//  retardo a secas, asi que las que no dispersan siguen en la cadena y se
//  descuentan de la linea: mover el mando no salta ni cambia el largo dos veces.
//
//  Y NO CUESTA CIENTO VEINTE VECES MAS: cada etapa mira K muestras atras, asi que K
//  muestras seguidas no dependen entre si y se hacen de una pasada vectorizada.
//
//  NO SE PUEDE ENGANCHAR. En el lazo solo hay allpass, cortes sin resonancia e
//  interpolacion, todos de ganancia uno o menos, y la vuelta es menor que uno.
//  El transductor satura a la ENTRADA y no dentro.
//
//  Y los dos muelles se ACOPLAN, que en un tanque comparten las dos puntas: la
//  vuelta de cada uno se reparte entre los dos con un giro, que no suma energia,
//  y los rebotes se van llenando en vez de repetirse como dos ecos.
//
//  TIEMPO REAL: se reserva en `prepare`; `procesa` ni reserva ni bloquea.
// ============================================================================
class Muelle
{
public:
    static constexpr int    kMuelles = 2;
    static constexpr int    kEtapas  = 120;
    static constexpr float  kActivas[3] = { 14.0f, 64.0f, 112.0f };   // con el estiron en -1, 0 y 1
    static constexpr float  kRampa   = 16.0f;         // etapas a medio poner
    static constexpr int    kEstMax  = 40;            // K tope: 192 kHz con la transicion mas baja
    static constexpr double kTransHz[kMuelles] = { 3400.0, 3000.0 };
    //  Lo que tarda la ida en graves, en ms: dos muelles que no casan, para que los rebotes no se apilen.
    static constexpr double kIdaMs[kMuelles]   = { 29.0, 35.3 };
    static constexpr float  kAllpass[kMuelles] = { 0.58f, 0.55f };
    static constexpr double kGravesHz = 130.0;        // el transductor no mueve el muelle por debajo
    static constexpr double kTecho = 0.90;            // el paso bajo del lazo, sobre la transicion: por encima, zumba
    static constexpr float  kEmpuje = 1.6f, kCruce = 0.35f, kSalida = 0.9f;
    static constexpr float  kAcoploC = 0.80f, kAcoploS = 0.60f;   // un giro: C^2 + S^2 = 1
    static constexpr float  kTemblorMs = 0.10f;       // cuanto respira el largo

    //  EL ESTIRON, de -1 a 1 y con CERO en el muelle de fabrica. Cero y no 0.5
    //  porque los proyectos ya guardados traen un cero en esa columna.
    //  Mueve las dos cosas que mueve estirar un muelle: cuanto dispersa y cuanto
    //  tarda la onda en ir y volver.
    static float activasDe (float e) noexcept { return e < 0.0f ? kActivas[1] + (kActivas[1] - kActivas[0]) * e : kActivas[1] + (kActivas[2] - kActivas[1]) * e; }
    static float coefDe (int m, int etapa, float activas) noexcept
    { return kAllpass[m] * std::max (0.0f, std::min (1.0f, (activas - (float) etapa) / kRampa + 0.5f)); }
    static double largoDe (float estiron) noexcept { return std::pow (1.55, (double) std::max (-1.0f, std::min (1.0f, estiron))); }
    static constexpr double kLargoMax = 1.56;

    //  Una vuelta entera del lazo a una frecuencia, en segundos: ida, vuelta y lo que retrasa la cadena.
    static double vueltaSeg (float estiron, double hz) noexcept
    {
        double s = 0.0;
        for (int m = 0; m < kMuelles; ++m)
        {
            const double k = 1.0 / (2.0 * kTransHz[m]), c = std::cos (2.0 * 3.14159265358979 * hz * k);
            s += 2.0e-3 * kIdaMs[m] * largoDe (estiron);
            for (int e = 0; e < kEtapas; ++e)
            {
                const double a = coefDe (m, e, activasDe (estiron));
                s += k * ((1.0 - a * a) / (1.0 + a * a + 2.0 * a * c) - (1.0 - a) / (1.0 + a));
            }
        }
        return s / kMuelles;
    }

    void prepare (double sampleRate)
    {
        fs = std::max (8000.0, sampleRate);
        for (int m = 0; m < kMuelles; ++m)
        {
            auto& r = mu[m];
            r.est = std::max (2, std::min (kEstMax, (int) std::lround (fs / (2.0 * kTransHz[m]))));
            r.v.assign ((size_t) (kEtapas * fila (r.est)), 0.0f);
            r.linea.assign ((size_t) std::ceil (2.0 * kIdaMs[m] * 0.001 * kLargoMax * fs) + 4 * kEstMax, 0.0f);
            r.temblorMax = (float) (kTemblorMs * 0.001 * fs);
            r.bajo.pon (fs, kTecho * kTransHz[m], false);
            r.alto.pon (fs, kGravesHz, true);
        }
        pasoEst = (float) (4.0 / fs);   // de punta a punta en medio segundo: se oye estirar
        limpia();
    }

    void limpia() noexcept
    {
        for (auto& r : mu)
        {
            std::fill (r.linea.begin(), r.linea.end(), 0.0f);
            std::fill (r.v.begin(), r.v.end(), 0.0f);
            r.j = r.pos = 0; r.lp = 0.0f; r.temblor = 0.0f; r.meta = 0.0f;
            r.bajo.limpia(); r.alto.limpia();
        }
        estAct = estObj; pico = 0.0f; quedaT = 0;
        for (int m = 0; m < kMuelles; ++m) { ponCoefs (m); mu[m].ida = largoEn (m); mu[m].cad = mu[m].cadena; }
    }

    void ponEstiron (float e) noexcept { estObj = std::isfinite (e) ? std::max (-1.0f, std::min (1.0f, e)) : 0.0f; }

    //  La energia que queda dentro: el mayor valor escrito desde hace una vuelta larga.
    float energia() const noexcept { return pico; }

    //  `x` entra en mono; salen los dos lados. `vuelta` 0..<1, `amor` el polo del amortiguado.
    void procesa (const float* x, float* izq, float* der, int num, float vuelta, float amor) noexcept
    {
        const float g = std::max (0.0f, std::min (0.95f, vuelta));
        float picoB = 0.0f;
        for (int hecho = 0; hecho < num;)
        {
            const int n = std::min (kTrozo, num - hecho);
            if (! (estAct >= estObj && estAct <= estObj))
            {
                const float d = pasoEst * (float) n;
                estAct = std::max (estAct - d, std::min (estAct + d, estObj));
                for (int m = 0; m < kMuelles; ++m) ponCoefs (m);
            }
            tiembla (n);

            float ent[kTrozo], sal[kMuelles][kTrozo];
            for (int i = 0; i < n; ++i)
            {
                const float e = satura (kEmpuje * x[hecho + i]) * (1.0f / kEmpuje);
                ent[i] = std::abs (e) <= 4.0f ? e : 0.0f;
            }
            //  Primero se leen las dos lineas y despues se escriben: la ida mas
            //  corta es mas larga que el trozo a cualquier frecuencia.
            float vuel[kMuelles][kTrozo];
            for (int m = 0; m < kMuelles; ++m) leeTramo (m, sal[m], vuel[m], n);
            for (int i = 0; i < n; ++i)
            {
                const float v0 = vuel[0][i], v1 = vuel[1][i];
                vuel[0][i] = ent[i] - g * (kAcoploC * v0 + kAcoploS * v1);
                vuel[1][i] = ent[i] - g * (kAcoploC * v1 - kAcoploS * v0);
            }
            for (int m = 0; m < kMuelles; ++m) picoB = std::max (picoB, tramo (m, vuel[m], n, amor));
            for (int i = 0; i < n; ++i)
            {
                izq[hecho + i] = kSalida * (sal[0][i] + kCruce * sal[1][i]);
                der[hecho + i] = kSalida * (sal[1][i] + kCruce * sal[0][i]);
            }
            hecho += n;
        }
        //  Baja en unos 90 ms: menos de una vuelta callada no es silencio.
        const float cae = std::exp (-(float) num / (float) (0.09 * fs));
        pico = std::max (picoB, pico * cae);
    }

private:
    static constexpr int kTrozo = 64;
    //  Dos polos sin resonancia (Butterworth), en forma transpuesta.
    struct Corte
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void limpia() noexcept { z1 = z2 = 0.0f; }
        void pon (double fs, double hz, bool alto) noexcept
        {
            const double w = 2.0 * 3.14159265358979 * std::min (hz, 0.45 * fs) / fs, c = std::cos (w), al = std::sin (w) * std::sqrt (0.5);
            const double a0 = 1.0 + al, pt = alto ? 1.0 + c : 1.0 - c;
            b0 = b2 = (float) (0.5 * pt / a0); b1 = (float) ((alto ? -pt : pt) / a0);
            a1 = (float) (-2.0 * c / a0); a2 = (float) ((1.0 - al) / a0);
        }
        inline float paso (float x) noexcept
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y;
            return y;
        }
    };
    struct Uno
    {
        std::vector<float> linea;
        std::vector<float> v;   // kEtapas filas de `fila (est)`; fuera del objeto, que hay uno por canal
        float coef[kEtapas] {};
        float cadena = 0.0f, cad = 0.0f, ida = 0.0f;   // lo que retrasa la cadena en graves, y las dos lecturas de ahora
        int est = 6, j = 0, pos = 0;
        float lp = 0.0f, temblor = 0.0f, paso = 0.0f, meta = 0.0f, temblorMax = 0.0f;
        Corte bajo, alto;
    };

    static inline float satura (float x) noexcept
    {
        if (x >  3.0f) return  1.0f;
        if (x < -3.0f) return -1.0f;
        const float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }

    //  Un largo que respira al azar y despacio: sin el, los rebotes caen siempre
    //  en el mismo sitio y la cola canta una nota, que es lo metalico.
    void tiembla (int n) noexcept
    {
        quedaT -= n;
        const bool toca = quedaT <= 0;
        if (toca) quedaT = std::max (1, (int) (0.030 * fs));
        for (auto& r : mu)
        {
            if (toca)
            {
                azar = azar * 1664525u + 1013904223u;
                r.meta = r.temblorMax * ((float) (azar >> 16) / 32768.0f - 1.0f);
            }
            r.paso = (r.meta - r.temblor) * std::min (1.0f, (float) n / (float) (0.030 * fs)) / (float) n;
        }
    }

    static constexpr int fila (int est) noexcept { return (est + 7) & ~7; }
    float largoEn (int m) const noexcept { return (float) (kIdaMs[m] * 0.001 * fs * largoDe (estAct)); }

    void ponCoefs (int m) noexcept
    {
        auto& r = mu[m];
        const float act = activasDe (estAct);
        float suma = 0.0f;
        for (int e = 0; e < kEtapas; ++e)
        {
            const float a = coefDe (m, e, act);
            r.coef[e] = a;
            suma += (1.0f - a) / (1.0f + a);
        }
        r.cadena = suma * (float) r.est;
    }

    void leeTramo (int m, float* punta, float* vuelta, int n) noexcept
    {
        auto& r = mu[m];
        const int tam = (int) r.linea.size();
        const float* ln = r.linea.data();
        const float dIda = (largoEn (m) - r.ida) / (float) n, dCad = (r.cadena - r.cad) / (float) n;
        auto lee = [ln, tam] (float p) noexcept
        {
            if (p < 0.0f) p += (float) tam;
            int k = (int) p;
            const float f = p - (float) k;
            if (k >= tam) k -= tam;
            const int k1 = k + 1 < tam ? k + 1 : 0;
            return ln[k] + f * (ln[k1] - ln[k]);
        };
        for (int i = 0; i < n; ++i)
        {
            r.temblor += r.paso;
            r.ida += dIda; r.cad += dCad;
            //  Y nunca mas cerca que un trozo: lo de despues aun no se ha escrito.
            const float p = (float) (r.pos + i) - r.temblor;
            punta[i]  = lee (p - std::max ((float) kTrozo + 2.0f, r.ida - r.cad));
            vuelta[i] = lee (p - std::max ((float) kTrozo + 2.0f, 2.0f * r.ida - r.cad));
        }
    }

    float tramo (int m, float* t, int n, float amor) noexcept
    {
        auto& r = mu[m];
        float pk = 0.0f;   // lo que entra tambien cuenta: la cadena tarda en soltarlo
        for (int i = 0; i < n; ++i) pk = std::max (pk, std::abs (t[i]));
        for (int i = 0; i < n;)
        {
            const int c = std::min (r.est - r.j, n - i), ancho = fila (r.est);
            if (c == r.est)
            {
                //  La vuelta entera, que es casi siempre: de ocho en ocho con el
                //  largo fijo, y lo que sobra de la fila son ceros.
                float w8[kEstMax] {};
                std::copy (t + i, t + i + c, w8);
                for (int e = 0; e < kEtapas; ++e)
                {
                    const float a = r.coef[e];
                    float* z = r.v.data() + e * ancho;
                    for (int o = 0; o < ancho; o += 8)
                        for (int q = o; q < o + 8; ++q)
                        {
                            const float viejo = z[q], w = w8[q] - a * viejo;
                            w8[q] = a * w + viejo;
                            z[q] = w;
                        }
                }
                std::copy (w8, w8 + c, t + i);
                i += c;
                continue;
            }
            float* u = t + i;
            for (int e = 0; e < kEtapas; ++e)
            {
                const float a = r.coef[e];
                float* z = r.v.data() + e * ancho + r.j;
                for (int q = 0; q < c; ++q)
                {
                    const float w = u[q] - a * z[q];
                    u[q] = a * w + z[q];
                    z[q] = w;
                }
            }
            r.j += c; if (r.j >= r.est) r.j = 0;
            i += c;
        }
        const int tam = (int) r.linea.size();
        float* ln = r.linea.data();
        for (int i = 0; i < n; ++i)
        {
            const float y = r.alto.paso (r.bajo.paso (t[i]));
            r.lp += amor * (y - r.lp);
            ln[r.pos] = r.lp;
            pk = std::max (pk, std::abs (r.lp));
            if (++r.pos >= tam) r.pos = 0;
        }
        return pk;
    }

    Uno mu[kMuelles];
    double fs = 44100.0;
    float estAct = 0.0f, estObj = 0.0f, pasoEst = 0.0001f, pico = 0.0f;
    int quedaT = 0;
    unsigned azar = 0x2545F491u;
};
