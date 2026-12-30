#include "Grabados.h"
#include "Kits.h"
#include <atomic>
#include <cmath>
#include <memory>
#include <thread>

namespace Grabados
{
    using Sintes::Preset;
    static constexpr double kSR  = Kits::kRate;
    static constexpr double kPi2 = juce::MathConstants<double>::twoPi;

    namespace
    {
        struct ZonaOgg { int off, pre, vuelta; };
        struct TonoOgg { const char* nombre; int canales, capas, octava; bool sostiene; const ZonaOgg* zonas; };

        #include "GrabadosTabla.inc"

        // --------------------------------------------------------------------
        //  LO QUE CADA MANDO MUEVE. Los cuatro de cada familia salen de esta
        //  lista y entran de 0 a 1; el nombre que se lee esta en
        //  `SintesMandos.inc`, en el mismo orden.
        // --------------------------------------------------------------------
        enum Uso { uGolpe, uCuerpo, uCoro, uSala, uSatura, uGira, uPercu, uVibrato, uSoplo, uChiff, uLengua,
                   uPulso, uMuerte, uBarre, uAlto, uVocal, uZumba, uSimpa, uDron, uOctava, uViento, uCentro, uQ,
                   uDesafine, uFiltro, uReso, uSub, kUsos };

        const Uso* usoDe (Sintes::Forma f) noexcept
        {
            using namespace Sintes;
            static constexpr Uso piano[4] { uGolpe, uCuerpo, uCoro, uSala },   ep[4]    { uGolpe, uSatura, uGira, uCoro },
                                 organo[4]{ uPercu, uGira, uSatura, uCoro },   tubo[4]  { uOctava, uChiff, uViento, uSala },
                                 cuerda[4]{ uCoro, uVibrato, uGolpe, uSala },  cello[4] { uGolpe, uCuerpo, uVibrato, uSala },
                                 metal[4] { uSoplo, uSatura, uCoro, uSala },   flauta[4]{ uSoplo, uVibrato, uChiff, uSala },
                                 cana[4]  { uCuerpo, uSoplo, uLengua, uSala }, guit[4]  { uPulso, uCuerpo, uSatura, uMuerte },
                                 arpa[4]  { uGolpe, uCuerpo, uCoro, uSala },   mazo[4]  { uGolpe, uCuerpo, uGira, uSala },
                                 camp[4]  { uGolpe, uCuerpo, uCoro, uSala },   colch[4] { uCoro, uBarre, uAlto, uSala },
                                 coro[4]  { uVocal, uSoplo, uCoro, uSala },    acor[4]  { uCoro, uLengua, uViento, uSala },
                                 sitar[4] { uZumba, uSimpa, uDron, uSala },    clave[4] { uCentro, uQ, uSatura, uMuerte },
                                 bajo[4]  { uDesafine, uFiltro, uReso, uSub };
            switch (f)
            {
                case fPiano: return piano;     case fEp: return ep;           case fOrgano: return organo;  case fTubo: return tubo;
                case fCuerdas: return cuerda;  case fCello: return cello;     case fMetales: return metal;  case fFlauta: return flauta;
                case fCana: return cana;       case fGuitarra: return guit;   case fArpa: return arpa;      case fMazo: return mazo;
                case fCampana: return camp;    case fColchon: return colch;   case fCoro: return coro;      case fAcordeon: return acor;
                case fSitar: return sitar;     case fClav: return clave;      case fBajo: return bajo;
                case fSub: case fPluck: case fLead: case fFm: case fSync:
                default: return nullptr;
            }
        }

        struct Acabado
        {
            float v[kUsos] {};
            float operator[] (Uso u) const noexcept { return v[u]; }
        };

        Acabado acabadoDe (Sintes::Forma f, const Preset& P) noexcept
        {
            Acabado A;
            //  Lo que la familia no tiene de mando se queda en su reposo.
            A.v[uGolpe] = 0.35f; A.v[uCuerpo] = 0.40f; A.v[uLengua] = 0.35f; A.v[uSala] = 0.12f; A.v[uVocal] = -1.0f; A.v[uCentro] = -1.0f;
            if (const Uso* u = usoDe (f))
                for (int i = 0; i < 4; ++i) A.v[u[i]] = Sintes::valor (P, i);
            return A;
        }

        // --------------------------------------------------------------------
        //  Las piezas. Todo a 48 kHz y en los dos canales; lo que se mueve va
        //  cuadrado con el bucle (`hzQ`), que es lo que deja la costura limpia.
        // --------------------------------------------------------------------
        struct Bi                                                          // biquad, forma traspuesta
        {
            double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
            void n (double B0, double B1, double B2, double A0, double A1, double A2) { b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0; }
            static double w (double f) { return kPi2 * juce::jlimit (10.0, 0.47 * kSR, f) / kSR; }
            void pico (double f, double q, double db) { const double A = std::pow (10.0, db / 40.0), W = w (f), c = std::cos (W), al = std::sin (W) / (2 * q); n (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A); }
            void bajo (double f, double q)  { const double W = w (f), c = std::cos (W), al = std::sin (W) / (2 * q); n ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al); }
            void alto (double f, double q)  { const double W = w (f), c = std::cos (W), al = std::sin (W) / (2 * q); n ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al); }
            void banda (double f, double q) { const double W = w (f), c = std::cos (W), al = std::sin (W) / (2 * q); n (al, 0, -al, 1 + al, -2 * c, 1 - al); }
            void estante (double f, double db)                             // agudos
            {
                const double A = std::pow (10.0, db / 40.0), W = w (f), c = std::cos (W), al = std::sin (W) / 2 * std::sqrt (2.0), r = 2 * std::sqrt (A) * al;
                n (A * ((A + 1) + (A - 1) * c + r), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - r), (A + 1) - (A - 1) * c + r, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - r);
            }
            float operator() (float x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return (float) y; }
        };

        struct Zona2                                                       // una zona en marcha
        {
            std::vector<float> c[2];
            int n = 0, pre = 0, vuelta = 0, ch = 2;                        // vuelta 0: se apaga sola
            double hz = 0;                                                 // la que suena, con su octava
            int semilla = 1;
        };

        template <class F> void porCanal (Zona2& Z, F f) { for (int k = 0; k < Z.ch; ++k) f (Z.c[k].data(), k); }
        void filtra (Zona2& Z, const Bi& b) { porCanal (Z, [&] (float* d, int) { Bi q = b; for (int i = 0; i < Z.n; ++i) d[i] = q (d[i]); }); }

        //  La velocidad que el bucle admite: un numero entero de vueltas, y una
        //  como poco. Lo que no da vueltas se mueve a la que se le pida.
        double cuadra (const Zona2& Z, double hz) noexcept
        {
            return Z.vuelta > 0 ? juce::jmax (1.0, std::round (hz * Z.vuelta / kSR)) * kSR / Z.vuelta : hz;
        }
        //  Lo que entra poco a poco tiene que haber entrado del todo antes del
        //  trozo que se funde con el final de la vuelta.
        int entradaDe (const Zona2& Z, double seg) noexcept
        {
            const int t = (int) (seg * kSR);
            return Z.vuelta > 0 ? juce::jlimit (1, juce::jmax (1, Z.pre / 2), t) : juce::jmax (1, t);
        }

        inline float lee (const std::vector<float>& d, double p) noexcept  // cubica
        {
            const int i = (int) p; const float t = (float) (p - i); const int N = (int) d.size();
            auto a = [&] (int k) { return k >= 0 && k < N ? d[(size_t) k] : 0.0f; };
            const float x0 = a (i - 1), x1 = a (i), x2 = a (i + 1), x3 = a (i + 2);
            const float c1 = 0.5f * (x2 - x0), c2 = x0 - 2.5f * x1 + 2.0f * x2 - 0.5f * x3, c3 = 0.5f * (x3 - x0) + 1.5f * (x1 - x2);
            return ((c3 * t + c2) * t + c1) * t + x1;
        }

        //  RUIDO QUE DA LA VUELTA CON EL BUCLE. Se genera un tramo del largo de
        //  la vuelta y se lee en redondo desde el principio de la zona, asi que
        //  la muestra de antes del bucle es la misma que la de antes de volver.
        struct Ruido
        {
            std::vector<float> r; int fase = 0;
            Ruido (const Zona2& Z, int canal, double f0, double f1)
            {
                const int L = Z.vuelta > 0 ? Z.vuelta : juce::jmin (Z.n, (int) kSR);
                r.resize ((size_t) L); fase = Z.vuelta > 0 ? (L - Z.pre % L) % L : 0;
                juce::Random az (Z.semilla * 31 + canal * 7919 + 5);
                std::vector<float> b ((size_t) L); for (auto& x : b) x = az.nextFloat() * 2.0f - 1.0f;
                Bi a, c; a.alto (f0, 0.7); c.bajo (f1, 0.7);
                for (int i = 0; i < 2 * L; ++i) { const float y = c (a (b[(size_t) (i % L)])); if (i >= L) r[(size_t) (i - L)] = y; }
            }
            float operator() (int i) const noexcept { return r[(size_t) ((i + fase) % (int) r.size())]; }
        };

        void nivelDe (const Zona2& Z, std::vector<float>& e)               // la envolvente, para que el aire respire con la nota
        {
            e.resize ((size_t) Z.n); float s = 0;
            const float at = 1.0f - std::exp (-1.0f / (0.004f * (float) kSR)), rel = 1.0f - std::exp (-1.0f / (0.060f * (float) kSR));
            for (int i = 0; i < Z.n; ++i)
            {
                float x = 0; for (int k = 0; k < Z.ch; ++k) x = juce::jmax (x, std::abs (Z.c[k][(size_t) i]));
                s += (x > s ? at : rel) * (x - s); e[(size_t) i] = s;
            }
        }

        void sopla (Zona2& Z, float g, double f0, double f1, double apaga)   // apaga > 0: solo el arranque
        {
            if (g <= 0.0f) return;
            std::vector<float> e; nivelDe (Z, e);
            float tope = 0; for (float x : e) tope = juce::jmax (tope, x);
            porCanal (Z, [&] (float* d, int k)
            {
                const Ruido r (Z, k, f0, f1);
                for (int i = 0; i < Z.n; ++i)
                {
                    float w = e[(size_t) i];
                    if (apaga > 0.0)
                    {
                        const double t = i / kSR; w = tope * (float) (std::exp (-t / apaga) * (1.0 - std::exp (-t / 0.003)));
                        if (w < 1.0e-6f) break;
                    }
                    d[i] += g * w * r (i);
                }
            });
        }

        void golpea (Zona2& Z, float a)                                    // a > 0 pica el arranque, a < 0 lo redondea
        {
            if (std::abs (a) < 0.01f) return;
            porCanal (Z, [&] (float* d, int)
            {
                Bi h; h.alto (1400.0, 0.7);
                const int m = juce::jmin (Z.n, (int) (0.30 * kSR));
                for (int i = 0; i < m; ++i)
                {
                    const float t = (float) i / (float) kSR, hp = h (d[i]);
                    d[i] = d[i] * (1.0f + 0.35f * a * std::exp (-t / 0.030f)) + hp * a * std::exp (-t / 0.045f);
                }
            });
        }

        //  tanh con antiderivada: el pliegue de un recorte suave sin pagar un
        //  sobremuestreo por dieciocho zonas.
        void satura (Zona2& Z, float g)
        {
            if (g <= 0.02f) return;
            double e = 0; porCanal (Z, [&] (float* d, int) { for (int i = 0; i < Z.n; ++i) e = juce::jmax (e, (double) std::abs (d[i])); });
            if (e < 1.0e-6) return;
            const double k = (0.6 + 5.5 * g * g + 1.6 * g) / e, sal = e / std::tanh (0.6 + 5.5 * g * g + 1.6 * g);
            auto F = [] (double x) { const double a = std::abs (x); return a + std::log1p (std::exp (-2.0 * a)); };
            porCanal (Z, [&] (float* d, int)
            {
                double x1 = 0, F1 = F (0);
                for (int i = 0; i < Z.n; ++i)
                {
                    const double x = d[i] * k, Fx = F (x), dx = x - x1;
                    d[i] = (float) (sal * (std::abs (dx) > 1.0e-4 ? (Fx - F1) / dx : std::tanh (0.5 * (x + x1))));
                    x1 = x; F1 = Fx;
                }
            });
        }

        void vibra (Zona2& Z, float cents, double hz)
        {
            if (cents < 0.5f) return;
            const double f = cuadra (Z, hz), D = (std::pow (2.0, cents / 1200.0) - 1.0) * kSR / (kPi2 * f);
            const int ent = entradaDe (Z, 0.35);
            porCanal (Z, [&] (float* d, int k)
            {
                const std::vector<float> x = Z.c[k];
                for (int i = 0; i < Z.n; ++i)
                {
                    const double q = juce::jmin (1.0, (double) i / ent);
                    d[i] = lee (x, juce::jmax (0.0, i - D * q * (1.0 + std::sin (kPi2 * f * i / kSR))));
                }
            });
        }

        //  EL CONJUNTO. Una copia que deriva va igual a los dos lados y es la que
        //  engorda; las otras dos entran por un lado y salen por el otro. Asi la
        //  suma de energias no depende de como caigan las fases -el nivel no
        //  sube y baja dentro de la vuelta- y en un altavoz solo no se cancela
        //  nada de la nota.
        void conjunto (Zona2& Z, float g, double cents)
        {
            if (g <= 0.02f) return;
            static constexpr double ret[3] { 0.0113, 0.0079, 0.0197 }, vel[3] { 0.83, 0.67, 1.31 };
            std::vector<float> x[2]; for (int k = 0; k < Z.ch; ++k) x[k] = Z.c[k];
            std::vector<float> m = x[0]; if (Z.ch == 2) for (int i = 0; i < Z.n; ++i) m[(size_t) i] = 0.5f * (x[0][(size_t) i] + x[1][(size_t) i]);
            const float seco = 1.0f - 0.25f * g, comun = 0.26f * g, lado = Z.ch == 2 ? 0.44f * g : 0.0f;
            porCanal (Z, [&] (float* d, int k)
            {
                for (int i = 0; i < Z.n; ++i) d[i] *= seco;
                for (int v = 0; v < 3; ++v)
                {
                    const float gan = v == 0 ? comun : k == 0 ? lado : -lado;
                    if (std::abs (gan) < 1.0e-6f) continue;
                    const double f = cuadra (Z, vel[v]), D = juce::jmin (ret[v] * 0.8, (std::pow (2.0, cents / 1200.0) - 1.0) / (kPi2 * f)) * kSR;
                    const double w = kPi2 * f / kSR, fi = 2.1 * v;
                    const auto& de = v == 0 ? x[k] : m;
                    for (int i = 0; i < Z.n; ++i)
                    {
                        const double p = i - ret[v] * kSR - D * std::sin (w * i + fi);
                        if (p > 0) d[i] += gan * lee (de, p);
                    }
                }
            });
        }

        //  UN SITIO PARA LO GRABADO CON UN MICROFONO. Cuatro reflejos cortos
        //  que entran por un lado y salen por el otro: abre lo que venia del
        //  centro y, sumado a un solo altavoz, desaparece sin dejar peine.
        void abreLados (Zona2& Z)
        {
            if (Z.ch < 2) return;
            float* l = Z.c[0].data(); float* r = Z.c[1].data(); double M = 0, S = 0;
            for (int i = 0; i < Z.n; ++i) { const double m = l[i] + r[i], s = l[i] - r[i]; M += m * m; S += s * s; }
            if (S > 0.02 * M) return;
            static constexpr int   ret[4] { 211, 463, 761, 1117 };
            static constexpr float gan[4] { 0.20f, -0.17f, 0.13f, -0.10f };
            std::vector<float> m ((size_t) Z.n); Bi h; h.alto (260.0, 0.6);
            for (int i = 0; i < Z.n; ++i) m[(size_t) i] = h (0.5f * (l[i] + r[i]));
            for (int i = 0; i < Z.n; ++i)
            {
                float s = 0; for (int j = 0; j < 4; ++j) if (i >= ret[j]) s += gan[j] * m[(size_t) (i - ret[j])];
                l[i] += s; r[i] -= s;
            }
        }

        //  Y EL TOPE: los lados nunca se llevan mas de decibelio y medio de la
        //  suma, o en un telefono con un altavoz el instrumento se hunde.
        void centra (Zona2& Z)
        {
            if (Z.ch < 2) return;
            float* l = Z.c[0].data(); float* r = Z.c[1].data(); double M = 0, S = 0;
            //  Y ANTES, LOS DOS LADOS PESAN LO MISMO. Un organo de verdad tiene
            //  cada tubo en su sitio y una toma sale ocho decibelios mas fuerte
            //  de un lado: en un teclado eso es la melodia saltando de oido.
            double L = 0, R = 0;
            for (int i = 0; i < Z.n; ++i) { L += l[i] * l[i]; R += r[i] * r[i]; }
            if (L > 1.0e-12 && R > 1.0e-12)
            {
                const float gl = (float) std::pow (juce::jlimit (0.05, 20.0, R / L), 0.25), gr = 1.0f / gl;
                for (int i = 0; i < Z.n; ++i) { l[i] *= gl; r[i] *= gr; }
            }
            for (int i = 0; i < Z.n; ++i) { const double m = l[i] + r[i], s = l[i] - r[i]; M += m * m; S += s * s; }
            if (S <= 0.38 * M) return;
            const float k = (float) std::sqrt (0.38 * M / S);
            for (int i = 0; i < Z.n; ++i) { const float m = 0.5f * (l[i] + r[i]), s = 0.5f * k * (l[i] - r[i]); l[i] = m + s; r[i] = m - s; }
        }

        //  EL PICO DE LA PUA, A RAYA. Un sitar o un bajo de pua tienen el golpe
        //  veinte decibelios por encima del cuerpo: puestos a su sonoridad el
        //  golpe choca con el techo y se dobla. Se baja antes, sin deformar:
        //  una ganancia que ve venir el pico y vuelve en sesenta milesimas.
        template <typename D>
        void domaPico (D& d, int ch, int ini, int n)
        {
            constexpr int H = 48; constexpr float techo = 0.62f;
            for (int pas = 0; pas < 2; ++pas)
            {
                const float g = ch == 2 ? Kits::gananciaSonoridad (d[0] + ini, d[1] + ini, n) : Kits::gananciaSonoridad (d[0] + ini, n);
                std::vector<float> q ((size_t) n, 1.0f); bool hace = false;
                for (int i = 0; i < n; ++i)
                {
                    float p = 0; for (int k = 0; k < ch; ++k) p = juce::jmax (p, std::abs (d[k][ini + i]));
                    if (p * g > techo) { q[(size_t) i] = techo / (p * g); hace = true; }
                }
                if (! hace) return;
                const float vuelve = (float) std::exp (-1.0 / (0.060 * kSR)); float v = 1.0f;
                for (int i = 0; i < n; ++i) { v = juce::jmin (1.0f - (1.0f - v) * vuelve, q[(size_t) i]); q[(size_t) i] = v; }
                for (int i = n - 2; i >= 0; --i) q[(size_t) i] = juce::jmin (q[(size_t) i], q[(size_t) i + 1] + 1.0f / (float) H);
                for (int k = 0; k < ch; ++k) for (int i = 0; i < n; ++i) d[k][ini + i] *= q[(size_t) i];
            }
        }

        void gira (Zona2& Z, float g, double hz)                           // el altavoz que gira, o el tremolo de un lado a otro
        {
            if (g <= 0.02f) return;
            const double f = cuadra (Z, hz), D = 0.00022 * kSR * g;
            porCanal (Z, [&] (float* d, int k)
            {
                const std::vector<float> x = Z.c[k]; Bi lp; lp.bajo (700.0, 0.6);
                const double fi = Z.ch == 2 ? k * juce::MathConstants<double>::pi * 0.72 : 0.0;
                for (int i = 0; i < Z.n; ++i)
                {
                    const double s = std::sin (kPi2 * f * i / kSR + fi);
                    const float y = lee (x, juce::jmax (0.0, i - D * (1.0 + s))), b = lp (y), a = y - b;
                    d[i] = b * (float) (1.0 - 0.22 * g * (0.5 + 0.5 * s)) + a * (float) (1.0 - 0.62 * g * (0.5 + 0.5 * s));
                }
            });
        }

        //  UNA OCTAVA ARRIBA O ABAJO, leyendo la misma nota al doble o a la
        //  mitad. Al doble el bucle cierra solo -vuelve cada media vuelta-; a la
        //  mitad no, y por eso DRON solo existe en lo que se apaga.
        std::vector<float> octava (const Zona2& Z, int k, bool arriba)
        {
            std::vector<float> x = Z.c[k], y ((size_t) Z.n);
            if (arriba)
            {
                Bi a, b; a.bajo (9800.0, 0.54); b.bajo (9800.0, 1.31);
                for (auto& v : x) v = b (a (v));
                for (int i = 0; i < Z.n; ++i)
                {
                    int q = 2 * i;
                    if (Z.vuelta > 0) { if (q >= Z.pre + Z.vuelta) q = Z.pre + (q - Z.pre) % Z.vuelta; }
                    y[(size_t) i] = q < Z.n ? x[(size_t) q] : 0.0f;
                }
            }
            else for (int i = 0; i < Z.n; ++i) y[(size_t) i] = lee (x, 0.5 * i);
            return y;
        }

        //  LA SALA. Ocho lineas cruzadas por una Hadamard, con los agudos
        //  muriendo antes: `g` abre a la vez el nivel y el tamaño, que es como
        //  se aleja uno de un instrumento.
        void sala (Zona2& Z, float g)
        {
            if (g <= 0.01f || Z.ch < 2) return;
            static constexpr int L[8] { 1123, 1361, 1597, 1847, 2089, 2351, 2647, 2927 };
            const double rt = 0.30 + 2.3 * g * g; const float mez = 0.10f + 0.62f * g;
            std::vector<float> lin[8]; float am[8], lp[8] {}; int p[8] {}; const float tam = 0.55f + 0.55f * g;
            for (int j = 0; j < 8; ++j) { const int m = juce::jmax (64, (int) (L[j] * tam)); lin[j].assign ((size_t) m, 0.0f); am[j] = (float) std::pow (10.0, -3.0 * m / (rt * kSR)); }
            const float kl = (float) (1.0 - std::exp (-kPi2 * (6800.0 - 2600.0 * g) / kSR));
            const int pr = (int) (kSR * (0.004 + 0.018 * g)); std::vector<float> pd[2]; for (auto& q : pd) q.assign ((size_t) pr, 0.0f); int pp = 0;
            Bi ha[2]; ha[0].alto (180.0, 0.6); ha[1] = ha[0];
            float* l = Z.c[0].data(); float* r = Z.c[1].data();
            for (int i = 0; i < Z.n; ++i)
            {
                const float xl = pd[0][(size_t) pp], xr = pd[1][(size_t) pp]; pd[0][(size_t) pp] = ha[0] (l[i]); pd[1][(size_t) pp] = ha[1] (r[i]); if (++pp >= pr) pp = 0;
                float o[8]; for (int j = 0; j < 8; ++j) { const float y = lin[j][(size_t) p[j]]; lp[j] += kl * (y - lp[j]); o[j] = lp[j] * am[j]; }
                float h[8]; for (int j = 0; j < 8; ++j) h[j] = o[j];
                for (int s = 1; s < 8; s <<= 1) for (int j = 0; j < 8; ++j) if (! (j & s)) { const float a = h[j], b = h[j | s]; h[j] = a + b; h[j | s] = a - b; }
                for (int j = 0; j < 8; ++j) { lin[j][(size_t) p[j]] = h[j] * 0.35355339f + ((j & 1) ? xr : xl) * ((j & 2) ? -0.5f : 0.5f); if (++p[j] >= (int) lin[j].size()) p[j] = 0; }
                l[i] += mez * (o[0] - o[2] + o[4] + o[7]) * 0.7f; r[i] += mez * (o[1] - o[3] + o[5] - o[6]) * 0.7f;
            }
        }

        //  LA VUELTA NO RESPIRA. Un arco, un coro o un colchon suben y bajan un
        //  par de decibelios por si solos, y eso repetido cada segundo y medio
        //  se oye como una bomba. Se mide la fuerza a lo largo de la vuelta, en
        //  redondo y con una ventana de un cuarto de segundo -un vibrato o un
        //  altavoz girando ni la mueven-, y se deshace.
        void nivela (Zona2& Z)
        {
            const int paso = 480, H = Z.vuelta / paso; if (H < 32) return;
            std::vector<double> e ((size_t) H, 0.0), s ((size_t) H);
            for (int h = 0; h < H; ++h) for (int k = 0; k < Z.ch; ++k) for (int i = 0; i < paso; ++i) { const double x = Z.c[k][(size_t) (Z.pre + h * paso + i)]; e[(size_t) h] += x * x; }
            for (int v = 0; v < 2; ++v)
            {
                for (int h = 0; h < H; ++h) { double a = 0; for (int j = -6; j <= 6; ++j) a += e[(size_t) ((h + j + H) % H)]; s[(size_t) h] = a / 13.0; }
                std::swap (e, s);
            }
            double med = 0; for (double x : e) med += x / H;
            if (med < 1.0e-9) return;
            for (auto& x : e) x = juce::jlimit (0.35, 2.8, std::pow (med / juce::jmax (x, med * 1.0e-3), 0.46));
            auto g = [&] (int i) { const double q = juce::jmin ((double) i * H / Z.vuelta, H - 1.0e-9); const int a = (int) q; return e[(size_t) a] + (q - a) * (e[(size_t) ((a + 1) % H)] - e[(size_t) a]); };
            const int rampa = juce::jmin (Z.pre, (int) (0.25 * kSR)); const double g0 = g (0);
            porCanal (Z, [&] (float* d, int)
            {
                for (int i = 0; i < rampa; ++i) d[Z.pre - rampa + i] *= (float) (1.0 + (g0 - 1.0) * i / rampa);
                for (int i = 0; i < Z.n - Z.pre; ++i) d[Z.pre + i] *= (float) g (i % Z.vuelta);
            });
        }

        void simpatiza (Zona2& Z, float g)                                 // cuerdas al aire que contestan
        {
            if (g <= 0.02f) return;
            static constexpr double raz[2][3] { { 1.0, 1.5, 2.0 }, { 1.0033, 1.3333, 2.0040 } };
            const std::vector<float> x[2] { Z.c[0], Z.c[1] };
            porCanal (Z, [&] (float* d, int k)
            {
                for (double q : raz[k])
                {
                    const double per = kSR / (Z.hz * q); std::vector<float> lin ((size_t) per + 3, 0.0f); int p = 0; const int N = (int) lin.size();
                    const float fb = (float) std::pow (10.0, -3.0 * per / (2.4 * kSR)); float s = 0; Bi h; h.alto (700.0, 0.7);
                    for (int i = 0; i < Z.n; ++i)
                    {
                        double z = p - per; if (z < 0) z += N; const int a = (int) z; const float t = (float) (z - a), y = lin[(size_t) a] * (1 - t) + lin[(size_t) ((a + 1) % N)] * t;
                        s += 0.55f * (y - s); lin[(size_t) p] = 0.06f * h (x[k][(size_t) i]) + s * fb; if (++p >= N) p = 0;
                        d[i] += 1.5f * g * y;
                    }
                }
            });
        }

        // --------------------------------------------------------------------
        //  LA LECTURA. Cada hebra abre el suyo: el lector no se comparte.
        // --------------------------------------------------------------------
        std::unique_ptr<juce::AudioFormatReader> abre (const TonoOgg& T)
        {
            int pesa = 0;
            const auto id = "ins_" + juce::String (T.nombre) + "_ogg";
            const char* datos = BinaryData::getNamedResource (id.toRawUTF8(), pesa);
            jassert (datos != nullptr);
            if (datos == nullptr) return {};
            juce::OggVorbisAudioFormat ogg;
            return std::unique_ptr<juce::AudioFormatReader> (ogg.createReaderFor (new juce::MemoryInputStream (datos, (size_t) pesa, false), true));
        }

        inline const ZonaOgg& zonaOgg (const TonoOgg& T, int raiz, bool fuerte) noexcept
        {
            return T.zonas[(fuerte || T.capas < 2 ? 0 : kRaices) + raiz];
        }

        //  LOS AGUDOS DE UNA ZONA PARA CUALQUIER INCLINACION, DE UNA PASADA. La
        //  inclinacion es `g + k (x - g)`, con `g` lo grave: las dos energias son
        //  parabolas en k y se despejan de seis sumas. Buscar la inclinacion
        //  pasando el sonido entero por el filtro en cada tanteo eran trescientas
        //  pasadas por preset, dos tercios de lo que tardaba en cargar.
        struct Agudos
        {
            double alta[3] {}, todo[3] {};

            Agudos (const float* const* d, int ch, int ini, int fin, float polo)
            {
                for (int c = 0; c < ch; ++c)
                {
                    float lp = 0, gAntes = 0, xAntes = 0;
                    for (int i = ini; i < fin; ++i)
                    {
                        const float x = d[c][i]; lp += polo * (x - lp);
                        const double g = lp, v = x, dg = lp - gAntes, dv = x - xAntes;
                        todo[0] += g * g;   todo[1] += g * v;   todo[2] += v * v;
                        alta[0] += dg * dg; alta[1] += dg * dv; alta[2] += dv * dv;
                        gAntes = lp; xAntes = x;
                    }
                }
            }

            double con (double k = 1.0) const
            {
                const double j = 1.0 - k, a = j * j * alta[0] + 2.0 * j * k * alta[1] + k * k * alta[2],
                             t = j * j * todo[0] + 2.0 * j * k * todo[1] + k * k * todo[2];
                return t > 1.0e-12 ? std::sqrt (juce::jmax (0.0, a) / t) : 0.0;
            }

            //  La inclinacion que da `meta`, entre dos octavas del mando.
            float busca (double meta, double lo, double hi) const
            {
                for (int it = 0; it < 20; ++it) { const double m = 0.5 * (lo + hi); (con (std::pow (2.0, m)) < meta ? lo : hi) = m; }
                return (float) std::pow (2.0, 0.5 * (lo + hi));
            }
        };

        //  Repartir `n` faenas entre los nucleos del aparato, cuatro como mucho.
        template <typename Fn> void enParalelo (int n, Fn&& fn)
        {
            const int hilos = juce::jlimit (1, 4, juce::jmin (n, juce::SystemStats::getNumCpus()));
            std::atomic<int> siguiente { 0 };
            const auto faena = [&] { for (int k = siguiente++; k < n; k = siguiente++) fn (k); };
            std::vector<std::thread> hebras;
            for (int h = 1; h < hilos; ++h) hebras.emplace_back (faena);
            faena();
            for (auto& h : hebras) h.join();
        }
    }

    int  tonoDe  (int f, int p) noexcept { return kTonoDe[juce::jlimit (0, Sintes::kFamilias - 1, f)][juce::jlimit (0, Sintes::kPresets - 1, p)]; }
    bool grabada (int f, int p) noexcept { return tonoDe (f, p) >= 0; }
    int  octavaDe (int f, int p) noexcept { const int t = tonoDe (f, p); return t < 0 ? 0 : kTonos[t].octava; }

    void lfoDeZona (int f, int p, int raiz, double* lfoHz, double* bucleSeg)
    {
        if (lfoHz) *lfoHz = -1.0;
        if (bucleSeg) *bucleSeg = 0.0;
        const int t = tonoDe (f, p);
        if (t < 0 || ! kTonos[t].sostiene) return;
        Zona2 Z; Z.vuelta = zonaOgg (kTonos[t], juce::jlimit (0, kRaices - 1, raiz), true).vuelta;
        if (lfoHz) *lfoHz = cuadra (Z, 5.4);
        if (bucleSeg) *bucleSeg = Z.vuelta / kSR;
    }

    void acaba (int forma, float* l, float* r, int n, int pre, int vuelta, double hz, int semilla)
    {
        struct Fin { float satura, coro; double cents; float sala; };
        const Fin A = forma == Sintes::fBajo  ? Fin { 0.22f, 0.00f,  0.0, 0.00f }
                    : forma == Sintes::fLead  ? Fin { 0.12f, 0.75f, 13.0, 0.24f }
                    : forma == Sintes::fPluck ? Fin { 0.10f, 0.45f,  9.0, 0.32f }
                    : forma == Sintes::fFm    ? Fin { 0.00f, 0.40f,  7.0, 0.28f }
                    : forma == Sintes::fSync  ? Fin { 0.10f, 0.55f, 11.0, 0.24f }
                                              : Fin { 0.00f, 0.00f,  0.0, 0.00f };
        if (A.satura + A.coro + A.sala <= 0.0f) return;
        Zona2 Z; Z.n = n; Z.pre = pre; Z.vuelta = vuelta; Z.ch = r != nullptr ? 2 : 1; Z.hz = hz; Z.semilla = semilla;
        float* c[2] { l, r };
        for (int k = 0; k < Z.ch; ++k) Z.c[k].assign (c[k], c[k] + n);
        satura (Z, A.satura);
        if (Z.ch == 2) { conjunto (Z, A.coro, A.cents); sala (Z, A.sala); centra (Z); if (vuelta > 0) nivela (Z); }
        for (int k = 0; k < Z.ch; ++k) std::copy (Z.c[k].begin(), Z.c[k].end(), c[k]);
    }

    SampleBuffer::Ptr compone (int fi, int pi, const Preset& P, Sintes::Gama g)
    {
        const int t = tonoDe (fi, pi);
        if (t < 0) return nullptr;
        const auto& T = kTonos[t];
        const auto& F = Sintes::tabla()[fi];
        jassert (T.sostiene == F.sostiene);
        if (abre (T) == nullptr) return nullptr;

        const bool mono = F.forma == Sintes::fBajo || ! g.estereo;
        const int  ch   = mono ? 1 : 2;
        const Acabado A = acabadoDe (F.forma, P);
        const int cruce = (int) (0.10 * kSR);

        //  CUANTO DURA CADA ZONA. Lo que sostiene mide lo que mide su bucle, que
        //  ya viene cerrado; si el ataque pedido no cabe delante se le pone una
        //  vuelta mas. Lo que se apaga se corta por gama y por CAIDA.
        int largo[kRaices] {}, pre[kRaices] {}, total = 0;
        const double cuerda = g.cuerpoSeg < 0.9 ? 0.55 : g.cuerpoSeg < 1.2 ? 0.80 : 1.0;
        //  CAIDA: por debajo de tres segundos acorta lo que la cuerda dura.
        const double cae = P.dec < 2.9f ? P.dec * 1.1 / (1.0 - P.dec / 3.0) : 0.0;
        for (int r = 0; r < kRaices; ++r)
        {
            const auto& Q = zonaOgg (T, r, true);
            if (T.sostiene)
            {
                pre[r] = Q.pre;
                while (pre[r] < (int) ((P.atk + 0.02) * kSR) + cruce) pre[r] += Q.vuelta;
                largo[r] = pre[r] + Q.vuelta;
            }
            else
            {
                double s = Q.pre / kSR * cuerda;
                if (cae > 0) s = juce::jmin (s, P.atk + cae * 6.2 + 0.05);
                if (A[uMuerte] > 0.02f) s = juce::jmin (s, 0.35 + 3.0 * (1.0 - A[uMuerte]));
                largo[r] = juce::jmin (Q.pre, (int) (juce::jmax (0.22, s) * kSR));
            }
            total += (largo[r] + Sintes::kGuardas) * kCapas;
        }

        auto sb = new SampleBuffer();
        sb->sourceSampleRate = kSR;
        sb->familia = fi; sb->preset = pi;
        sb->toque.sueltaS = P.rel;   sb->toque.sosten = P.sosten; sb->toque.caeEn = P.caeEn;
        sb->toque.sens    = P.sens;  sb->toque.escala = P.escala;
        sb->buffer.setSize (ch, total); sb->buffer.clear();
        float* dst[2] { sb->buffer.getWritePointer (0), sb->buffer.getWritePointer (ch - 1) };

        for (int r = 0, z = 0, off = 0; r < kRaices; ++r)
            for (int c = 0; c < kCapas; ++c, ++z)
            {
                auto& Z = sb->zonas[(size_t) z];
                Z.raiz = raizDe (r); Z.capa = c; Z.ini = off; Z.fin = off + largo[r];
                Z.bucleIni = T.sostiene ? off + pre[r] : 0; Z.bucleFin = T.sostiene ? Z.fin : 0;
                off += largo[r] + Sintes::kGuardas;
            }
        sb->nZonas = kZonas;

        auto unaZona = [&] (juce::AudioFormatReader& R, int z)
        {
            const int r = z / kCapas; const bool fuerte = z % kCapas == kCapas - 1;
            const auto& Q = zonaOgg (T, r, fuerte);
            const auto& Qf = zonaOgg (T, r, true);
            const int N = largo[r], crudo = Q.pre + (T.sostiene ? Q.vuelta : 0);

            Zona2 Z; Z.n = N; Z.pre = pre[r]; Z.vuelta = T.sostiene ? Qf.vuelta : 0; Z.ch = ch;
            Z.hz = Sintes::kHzRaiz * std::pow (2.0, raizDe (r) / 12.0 + T.octava); Z.semilla = (fi * 97 + pi) * 13 + r + 1;

            juce::AudioBuffer<float> in ((int) R.numChannels, crudo);
            R.read (&in, 0, crudo, Q.off, true, true);
            //  El Vorbis deja su grano distinto a cada lado de la vuelta: cinco
            //  milisegundos de fundido y la costura del fichero no se oye.
            if (T.sostiene)
                for (int k = 0; k < in.getNumChannels(); ++k)
                {
                    float* d = in.getWritePointer (k); const int m = juce::jmin (240, Q.pre / 2);
                    for (int i = 0; i < m; ++i) { float& y = d[crudo - m + i]; y += (float) (i + 1) / (float) m * (d[Q.pre - m + i] - y); }
                }
            const float* il = in.getReadPointer (0); const float* ir = in.getReadPointer (in.getNumChannels() - 1);
            for (int k = 0; k < ch; ++k) Z.c[k].assign ((size_t) N, 0.0f);
            for (int i = 0; i < N; ++i)
            {
                int q = i; if (T.sostiene && q >= Q.pre) q = Q.pre + (q - Q.pre) % Q.vuelta;
                if (q >= crudo) break;
                if (mono) Z.c[0][(size_t) i] = 0.5f * (il[q] + ir[q]);
                else { Z.c[0][(size_t) i] = il[q]; Z.c[1][(size_t) i] = ir[q]; }
            }

            //  --- LA CADENA, en el orden en que pasa de verdad: la cuerda y el
            //  dedo, la caja, el conjunto, el amplificador y por ultimo el sitio.
            if (A[uPulso] > 0.02f)                                         // donde se pulsa la cuerda
            {
                const double ret = kSR / Z.hz * juce::jlimit (0.04, 0.5, (double) A[uPulso] * 0.5);
                porCanal (Z, [&] (float* d, int k) { const std::vector<float> x = Z.c[k]; for (int i = 0; i < N; ++i) if (i > ret) d[i] -= 0.72f * lee (x, i - ret); });
            }
            if (A[uSub] > 0.0f)
            {
                const double f = cuadra (Z, Z.hz); std::vector<float> e; nivelDe (Z, e);
                for (int i = 0; i < N; ++i) Z.c[0][(size_t) i] += 0.9f * A[uSub] * e[(size_t) i] * (float) std::sin (kPi2 * f * i / kSR);
            }
            if (A[uPercu] > 0.02f || A[uOctava] > 0.02f || A[uDron] > 0.02f)
                porCanal (Z, [&] (float* d, int k)
                {
                    if (A[uDron] > 0.02f) { const auto y = octava (Z, k, false); for (int i = 0; i < N; ++i) d[i] += 0.75f * A[uDron] * y[(size_t) i]; return; }
                    const auto y = octava (Z, k, true); const float m = 0.85f * A[uOctava], q = 1.9f * A[uPercu];
                    for (int i = 0; i < N; ++i) d[i] += y[(size_t) i] * (m + (q > 0 ? q * (float) std::exp (-i / (0.11 * kSR)) : 0.0f));
                });
            if (A[uZumba] > 0.02f)                                         // el puente plano del sitar
                porCanal (Z, [&] (float* d, int)
                {
                    Bi h, b; h.alto (1500.0, 0.8); b.bajo (9000.0, 0.7); std::vector<float> e; nivelDe (Z, e);
                    for (int i = 0; i < N; ++i) { const float w = e[(size_t) i] + 1.0e-6f, x = d[i] / w; d[i] += 1.1f * A[uZumba] * w * b (h (x * x * x * 0.8f + std::abs (x) * 0.9f)); }
                });
            if (F.forma == Sintes::fClav || F.forma == Sintes::fGuitarra) golpea (Z, fuerte ? 0.2f : -0.15f);
            else golpea (Z, (A[uGolpe] - 0.35f) * (A[uGolpe] > 0.35f ? 2.6f : 2.2f) + (fuerte ? 0.0f : -0.18f));
            if (A[uChiff] > 0.02f) sopla (Z, 0.95f * A[uChiff], juce::jlimit (700.0, 3000.0, Z.hz * 3.0), 7500.0, 0.030);
            if (A[uSoplo] > 0.02f) sopla (Z, 0.85f * A[uSoplo] * A[uSoplo] + 0.06f * A[uSoplo], juce::jlimit (900.0, 2600.0, Z.hz * 2.0), 8500.0, 0.0);

            { Bi b; if (std::abs (A[uCuerpo] - 0.40f) > 0.02f) { b.pico (210.0, 0.75, (A[uCuerpo] - 0.40) * 15.0); filtra (Z, b); } }
            if (std::abs (A[uLengua] - 0.35f) > 0.02f) { Bi b; b.pico (1500.0, 0.8, (A[uLengua] - 0.35) * 17.0); filtra (Z, b); b.pico (3000.0, 1.0, (A[uLengua] - 0.35) * 11.0); filtra (Z, b); }
            if (A[uCentro] >= 0.0f) { Bi b; b.pico (380.0 * std::pow (9.0, (double) A[uCentro]), 0.8 + 1.8 * A[uQ], 2.0 + 13.0 * A[uQ]); filtra (Z, b); }
            if (A[uVocal] >= 0.0f)                                         // de la A a la U
            {
                const double v = A[uVocal], fa[3] { 730.0, 1150.0, 2700.0 }, fu[3] { 330.0, 760.0, 2300.0 };
                for (int j = 0; j < 3; ++j) { Bi b; b.pico (fa[j] * std::pow (fu[j] / fa[j], v), 1.6, j == 0 ? 6.0 : j == 1 ? 5.0 - 3.0 * v : 3.0 - 8.0 * v); filtra (Z, b); }
            }
            if (A[uAlto] > 0.02f) { Bi b; b.alto (30.0 * std::pow (26.0, (double) A[uAlto]), 0.8); filtra (Z, b); }

            if (F.forma == Sintes::fCuerdas && A[uVibrato] > 0.80f)        // y al fondo del mando, el arco tiembla
            {
                const float w = (A[uVibrato] - 0.80f) * 5.0f; const double f = cuadra (Z, 11.0);
                vibra (Z, 27.0f * (1.0f - w), 5.4);
                porCanal (Z, [&] (float* d, int k)
                {
                    const Ruido cerda (Z, k, 20.0, 60.0);
                    for (int i = 0; i < N; ++i) { const float s = 0.5f - 0.5f * (float) std::cos (kPi2 * f * i / kSR + 0.6 * k); d[i] *= 1.0f - 0.62f * w * s * s + 0.5f * w * cerda (i); }
                });
            }
            else vibra (Z, 34.0f * A[uVibrato], 5.4);
            if (A[uViento] > 0.02f)                                        // el fuelle que respira
            {
                vibra (Z, 9.0f * A[uViento], 4.3); const double f = cuadra (Z, 4.3); const float m = 0.24f * A[uViento];
                porCanal (Z, [&] (float* d, int) { for (int i = 0; i < N; ++i) d[i] *= 1.0f - m * (float) (0.5 + 0.5 * std::sin (kPi2 * f * i / kSR)); });
            }
            conjunto (Z, A[uCoro], F.forma == Sintes::fAcordeon ? 16.0 : F.forma == Sintes::fPiano ? 7.0 : 11.0);
            if (A[uDesafine] > 0.5f) conjunto (Z, juce::jmin (0.8f, A[uDesafine] / 40.0f), 9.0);

            //  BRILLO: por encima de su punto medio abre los agudos y por debajo
            //  los cierra, primero con un estante y luego con un paso bajo.
            const double b = P.brillo * (fuerte ? 1.0 : 0.80);
            { Bi e; e.estante (2200.0, juce::jlimit (-15.0, 10.0, 6.4 * std::log2 (b / 1.2))); filtra (Z, e); }
            if (b < 1.0) { Bi l; l.bajo (juce::jmax (420.0, 15000.0 * std::pow (b, 1.9)), 0.6); filtra (Z, l); }
            if (A[uFiltro] > 0.0f)                                         // el filtro que cae de un bajo
                for (int pas = 0; pas < 1; ++pas)
                {
                    float s1 = 0, s2 = 0; const double q = juce::jlimit (0.5, 8.0, 0.55 + 0.75 * A[uReso]);
                    float* d = Z.c[0].data();
                    for (int i = 0; i < N; ++i)
                    {
                        const double e = std::exp (-i / kSR / juce::jlimit (0.02, 0.09, P.dec * 0.16));
                        const double fc = juce::jlimit (60.0, 17000.0, Z.hz * (4.0 + 5.0 * P.brillo) * (fuerte ? 1.0 : 0.7) * (1.0 + (A[uFiltro] - 1.0) * e));
                        const float G = (float) std::tan (juce::MathConstants<double>::pi * fc / kSR), kq = (float) (1.0 / q), a1 = 1.0f / (1.0f + G * (G + kq)), a2 = G * a1, a3 = G * a2;
                        const float v3 = d[i] - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3; s1 = 2 * v1 - s1; s2 = 2 * v2 - s2; d[i] = v2;
                    }
                }
            if (A[uBarre] > 0.02f)                                         // el filtro que respira con el colchon
            {
                const double f = cuadra (Z, 0.45);
                porCanal (Z, [&] (float* d, int k)
                {
                    float s1 = 0, s2 = 0; const float kq = 1.0f / (0.8f + 1.6f * A[uBarre]);
                    float G = 0, a1 = 0, a2 = 0, a3 = 0;
                    for (int i = 0; i < N; ++i)
                    {
                        if ((i & 15) == 0)
                        {
                            const double fc = juce::jlimit (150.0, 17000.0, 5200.0 * P.brillo * std::pow (2.0, A[uBarre] * (-1.6 + 1.7 * std::sin (kPi2 * f * (i - Z.pre) / kSR + 0.9 * k))));
                            G = (float) std::tan (juce::MathConstants<double>::pi * fc / kSR); a1 = 1.0f / (1.0f + G * (G + kq)); a2 = G * a1; a3 = G * a2;
                        }
                        const float v3 = d[i] - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3; s1 = 2 * v1 - s1; s2 = 2 * v2 - s2; d[i] = v2;
                    }
                });
            }
            if (A[uMuerte] > 0.02f)                                        // la palma sobre las cuerdas
            {
                const double tau = 1.6 * std::pow (0.035, (double) A[uMuerte]); Bi l; l.bajo (16000.0 * std::pow (0.12, (double) A[uMuerte]), 0.6); filtra (Z, l);
                porCanal (Z, [&] (float* d, int) { for (int i = 0; i < N; ++i) d[i] *= (float) std::exp (-i / (kSR * tau)); });
            }
            if (cae > 0 && ! T.sostiene)
                porCanal (Z, [&] (float* d, int) { for (int i = 0; i < N; ++i) d[i] *= (float) std::exp (-i / (kSR * cae)); });

            satura (Z, A[uSatura] * (fuerte ? 1.0f : 0.6f));
            gira (Z, A[uGira], F.forma == Sintes::fOrgano ? 6.3 : 4.6);
            if (A[uSimpa] > 0.02f && ch == 2) simpatiza (Z, A[uSimpa]);
            abreLados (Z);
            sala (Z, A[uSala]);
            centra (Z);

            //  NI CONTINUA NI FILO. Saturar con asimetria deja un desplazamiento
            //  que no se oye y se come el margen, y una pua que ya esta en
            //  marcha en la primera muestra es un chasquido.
            { Bi h; h.alto (20.0, 0.7); filtra (Z, h); }
            porCanal (Z, [&] (float* d, int) { for (int i = 0; i < 32 && i < N; ++i) d[i] *= 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * (float) i / 32.0f); });

            if (P.atk > 0.0125f)
            {
                const int m = juce::jmin (N, (int) (P.atk * kSR));
                porCanal (Z, [&] (float* d, int) { for (int i = 0; i < m; ++i) { const float s = std::sin (0.5f * juce::MathConstants<float>::pi * (float) i / (float) m); d[i] *= s * s; } });
            }

            //  LA VUELTA: el final se funde con lo que hay justo ANTES del
            //  principio del bucle, asi que de la ultima muestra a la primera no
            //  hay union que tapar. Lo que se mueve va cuadrado, y lo unico que
            //  separa los dos lados es la cola del arranque muriendose.
            const auto& Zs = sb->zonas[(size_t) z];
            if (T.sostiene)
            {
                porCanal (Z, [&] (float* d, int) { for (int i = 0; i < cruce; ++i) { const float x = (float) (i + 1) / (float) cruce; float& y = d[N - cruce + i]; y += x * (d[Z.pre - cruce + i] - y); } });
                nivela (Z);
                porCanal (Z, [&] (float* d, int)
                {
                    double s = 0; for (int i = Z.pre; i < N; ++i) s += d[i];
                    const float media = (float) (s / Z.vuelta); for (int i = 0; i < N; ++i) d[i] -= media;
                });
            }
            else                                                           // y lo que se corta antes de morir, se apaga
                porCanal (Z, [&] (float* d, int)
                {
                    const int m = juce::jmax (240, (int) (N * (N < Q.pre ? 0.35 : 0.06)));
                    for (int i = 0; i < m && i < N; ++i) d[N - 1 - i] *= 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * (float) i / (float) m);
                });
            for (int k = 0; k < ch; ++k) std::memcpy (dst[k] + Zs.ini, Z.c[k].data(), sizeof (float) * (size_t) N);
        };

        const int hilos = juce::jlimit (1, 4, juce::SystemStats::getNumCpus());
        std::atomic<int> siguiente { 0 };
        auto faena = [&] { if (auto R = abre (T)) for (int z = siguiente++; z < kZonas; z = siguiente++) unaZona (*R, z); };
        std::vector<std::thread> hebras;
        for (int h = 1; h < hilos; ++h) hebras.emplace_back (faena);
        faena();
        for (auto& h : hebras) h.join();

        //  LO QUE LA CAPA FUERTE TIENE DE MAS, EN TIMBRE. Un tono con una sola
        //  toma saca la suave de la misma cinta, y ahi la distancia se pone: se
        //  mide en cada raiz y se inclina la suave hasta que la fuerte tenga un
        //  tercio mas de agudos. Con dos tomas de verdad solo se corrige si
        //  la grabacion se quedo corta.
        const auto inclina = [&] (const SampleBuffer::Zona& Z, float polo, float k)
        {
            for (int c = 0; c < ch; ++c)
            {
                //  El filtro llega a la vuelta con lo que lleva al final de
                //  ella, o la costura daria un salto.
                float* d = dst[c]; float lpFin = 0, lp = 0;
                if (T.sostiene) for (int i = juce::jmax (Z.bucleIni, Z.fin - 4096); i < Z.fin; ++i) lpFin += polo * (d[i] - lpFin);
                for (int i = Z.ini; i < Z.fin; ++i)
                {
                    if (T.sostiene && i == Z.bucleIni) lp = lpFin;
                    lp += polo * (d[i] - lp); d[i] = lp + k * (d[i] - lp);
                }
            }
        };
        const auto poloDe = [&] (int r) { return (float) (1.0 - std::exp (-kPi2 * juce::jlimit (220.0, 6000.0, 1.6 * Sintes::kHzRaiz * std::pow (2.0, raizDe (r) / 12.0 + T.octava)) / kSR)); };

        //  EL MISMO INSTRUMENTO DE UNA PUNTA A OTRA DEL TECLADO. Cada toma se
        //  grabo un dia: en la guitarra la de +12 traia 2.7 veces mas agudos que
        //  la de +6, y al subir una escala se oia cambiar de guitarra a media
        //  octava. Se ajusta una curva suave al brillo de las nueve raices
        //  -parabola en logaritmos- y cada una se inclina hacia ella, como mucho
        //  siete decibelios arriba y once abajo. Las dos capas con la misma inclinacion.
        {
            double y[kRaices], s0 = 0, s1 = 0, s2 = 0; bool vale = true;
            std::vector<std::unique_ptr<Agudos>> H ((size_t) kRaices);
            enParalelo (kRaices, [&] (int r) { const auto& Z = sb->zonas[(size_t) (r * kCapas + 1)]; H[(size_t) r] = std::make_unique<Agudos> (dst, ch, Z.ini, Z.fin, poloDe (r)); });
            for (int r = 0; r < kRaices; ++r)
            {
                const double a = H[(size_t) r]->con();
                vale = vale && a > 1.0e-6; y[r] = std::log2 (juce::jmax (1.0e-6, a));
                const double u = r - 4.0; s0 += y[r]; s1 += u * y[r]; s2 += u * u * y[r];
            }
            //  Minimos cuadrados en -4..4: sumas 9, 60 y 708.
            const double c2 = (9.0 * s2 - 60.0 * s0) / (9.0 * 708.0 - 3600.0), c1 = s1 / 60.0, c0 = (s0 - 60.0 * c2) / 9.0;
            if (vale) enParalelo (kRaices, [&] (int r)
            {
                const double u = r - 4.0, meta = std::pow (2.0, c0 + c1 * u + c2 * u * u);
                if (std::abs (std::log2 (meta) - y[r]) < 0.08) return;
                const float k = H[(size_t) r]->busca (meta, -1.8, 1.2);
                for (int c = 0; c < kCapas; ++c) inclina (sb->zonas[(size_t) (r * kCapas + c)], poloDe (r), k);
            });
        }
        enParalelo (kRaices, [&] (int r)
        {
            const float polo = poloDe (r);
            const auto& S = sb->zonas[(size_t) (r * kCapas)]; const auto& H = sb->zonas[(size_t) (r * kCapas + 1)];
            const Agudos aS (dst, ch, S.ini, S.fin, polo), aH (dst, ch, H.ini, H.fin, polo);
            const double a = aS.con(), b = aH.con(), obj = T.capas > 1 ? 1.22 : 1.32;
            if (a < 1.0e-9 || b >= a * obj) return;
            const float k = aS.busca (b / obj, -6.0, 0.0);
            inclina (S, polo, k);

            //  Y LO QUE LA SUAVE NO PUEDE DAR LO PONE LA FUERTE. Un arpa o un
            //  bajo son casi un seno: quitados todos los armonicos de la suave
            //  la distancia se queda en un diez por ciento, que es un fader. Lo
            //  que falta se abre en la fuerte, y nunca mas del triple.
            const double a2 = aS.con (k);
            if (b >= a2 * 1.25) return;
            inclina (H, polo, aH.busca (a2 * 1.25, 0.0, 1.6));
        });

        //  Y EL NIVEL: las nueve raices a la misma sonoridad, y entre las dos
        //  capas lo que pida SENS. El motor deshace ese escalon al disparar
        //  (`Zona::fuerza`), que el volumen lo pone la velocidad.
        const float razon = (float) std::pow (10.0, -(3.0 + 6.0 * P.sens) / 20.0);
        enParalelo (kZonas, [&] (int z)
        {
            auto& Z = sb->zonas[(size_t) z]; const int n = Z.fin - Z.ini;
            //  LOS LADOS NO SE LLEVAN MAS DE UN DECIBELIO Y TERCIO al sumarse en el
            //  altavoz de un telefono: lo que pasa de ahi se cierra hacia el centro.
            if (ch == 2)
            {
                double m = 0, s = 0;
                for (int i = Z.ini; i < Z.fin; ++i) { const double a = dst[0][i] + dst[1][i], b = dst[0][i] - dst[1][i]; m += a * a; s += b * b; }
                const float cierra = s > 0.35 * m ? 0.5f * (float) std::sqrt (0.35 * m / s) : 0.5f;
                for (int i = Z.ini; i < Z.fin && cierra < 0.5f; ++i)
                {
                    const float a = 0.5f * (dst[0][i] + dst[1][i]), b = cierra * (dst[0][i] - dst[1][i]);
                    dst[0][i] = a + b; dst[1][i] = a - b;
                }
            }
            if (! T.sostiene) domaPico (dst, ch, Z.ini, n);
        });

        //  DOMAR EL PICO SE COME PARTE DE LO QUE SEPARA LAS CAPAS: en un crotalo
        //  la distancia bajaba del tercio pedido al nueve por ciento. Se vuelve a
        //  mirar con el pico ya domado y lo que falte lo cede la suave.
        if (! T.sostiene) enParalelo (kRaices, [&] (int r)
        {
            const float polo = poloDe (r);
            const auto& S = sb->zonas[(size_t) (r * kCapas)]; const auto& H = sb->zonas[(size_t) (r * kCapas + 1)];
            const Agudos aS (dst, ch, S.ini, S.fin, polo);
            const double meta = Agudos (dst, ch, H.ini, H.fin, polo).con() / 1.22;
            if (aS.con() > meta) inclina (S, polo, aS.busca (meta, -3.0, 0.0));
        });

        enParalelo (kZonas, [&] (int z)
        {
            auto& Z = sb->zonas[(size_t) z]; const int n = Z.fin - Z.ini;
            const float gan = ch == 2 ? Kits::gananciaSonoridad (dst[0] + Z.ini, dst[1] + Z.ini, n) : Kits::gananciaSonoridad (dst[0] + Z.ini, n);
            const float peso = Z.capa == kCapas - 1 ? 1.0f : razon;
            Z.fuerza = peso / std::sqrt (razon);
            for (int k = 0; k < ch; ++k)
            {
                Kits::aplicaGanancia (dst[k] + Z.ini, n, gan * peso, false);
                if (T.sostiene) std::memcpy (dst[k] + Z.fin, dst[k] + Z.bucleIni, sizeof (float) * (size_t) Sintes::kGuardas);
            }
        });
        return SampleBuffer::Ptr (sb);
    }
}
