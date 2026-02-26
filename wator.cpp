/*
 * Wa-Tor Simulation - Lotka-Volterra en la cuadrícula
 * Compilar: g++ -O2 -o wator wator.cpp
 * Ejecutar:  ./wator
 */

#include <iostream>
#include <vector>
#include <algorithm>
#include <random>
#include <chrono>
#include <string>
#include <fstream>
#include <iomanip>
#include <thread>

// ─── Parámetros de simulación ────────────────────────────────────────────────
struct Config {
    int  N            = 50;    // filas
    int  M            = 50;    // columnas
    int  n_peces      = 200;   // peces iniciales
    int  n_tiburones  = 50;    // tiburones iniciales
    int  fish_breed   = 4;     // generaciones para reproducir pez
    int  shark_breed  = 8;     // generaciones para reproducir tiburón
    int  starve_time  = 5;     // energía inicial / máxima del tiburón
    int  T            = 500;   // pasos de tiempo
    bool visualizar   = true;  // mostrar grilla en terminal
    int  delay_ms     = 80;    // ms entre frames
    bool guardar_csv  = true;  // exportar poblaciones a CSV
};

// ─── Constantes de celda ─────────────────────────────────────────────────────
constexpr int VACIO    = 0;
constexpr int PEZ      = 1;
constexpr int TIBURON  = 2;

// ─── Estructura de entidad ───────────────────────────────────────────────────
struct Entidad {
    int tipo;     // PEZ o TIBURON
    int edad;     // generaciones vivas (para reproducción)
    int energia;  // solo tiburones
};

// ─── RNG global ──────────────────────────────────────────────────────────────
std::mt19937 rng(std::chrono::steady_clock::now().time_since_epoch().count());

// ─── Grilla ──────────────────────────────────────────────────────────────────
class Grilla {
public:
    int N, M;
    std::vector<std::vector<int>>      tipo;   // VACIO / PEZ / TIBURON
    std::vector<std::vector<Entidad>>  ent;    // datos de la entidad

    Grilla(int N, int M) : N(N), M(M),
        tipo(N, std::vector<int>(M, VACIO)),
        ent (N, std::vector<Entidad>(M, {VACIO, 0, 0})) {}

    // Vecindad Von Neumann (4 direcciones, toroidal)
    std::vector<std::pair<int,int>> vecinas(int r, int c) const {
        return {
            {(r-1+N)%N, c},
            {(r+1)%N,   c},
            {r, (c-1+M)%M},
            {r, (c+1)%M}
        };
    }

    std::vector<std::pair<int,int>> vecinas_tipo(int r, int c, int t) const {
        auto v = vecinas(r, c);
        std::vector<std::pair<int,int>> res;
        for (auto [nr, nc] : v)
            if (tipo[nr][nc] == t) res.push_back({nr, nc});
        return res;
    }
};

// ─── Inicialización aleatoria ─────────────────────────────────────────────────
void inicializar(Grilla& g, const Config& cfg) {
    // Genera todas las posiciones y baraja
    std::vector<std::pair<int,int>> celdas;
    celdas.reserve(g.N * g.M);
    for (int r = 0; r < g.N; r++)
        for (int c = 0; c < g.M; c++)
            celdas.push_back({r, c});
    std::shuffle(celdas.begin(), celdas.end(), rng);

    int idx = 0;
    for (int i = 0; i < cfg.n_peces && idx < (int)celdas.size(); i++, idx++) {
        auto [r, c] = celdas[idx];
        g.tipo[r][c] = PEZ;
        g.ent [r][c] = {PEZ, 0, 0};
    }
    for (int i = 0; i < cfg.n_tiburones && idx < (int)celdas.size(); i++, idx++) {
        auto [r, c] = celdas[idx];
        g.tipo[r][c] = TIBURON;
        g.ent [r][c] = {TIBURON, 0, cfg.starve_time};
    }
}

// ─── Paso de simulación ───────────────────────────────────────────────────────
void paso(Grilla& g, const Config& cfg) {

    // ── Fase peces ────────────────────────────────────────────────────────────
    {
        // Recolectar posiciones de peces en orden aleatorio
        std::vector<std::pair<int,int>> peces;
        for (int r = 0; r < g.N; r++)
            for (int c = 0; c < g.M; c++)
                if (g.tipo[r][c] == PEZ) peces.push_back({r, c});
        std::shuffle(peces.begin(), peces.end(), rng);

        // Marcamos los que ya se movieron para no procesarlos dos veces
        std::vector<std::vector<bool>> movido(g.N, std::vector<bool>(g.M, false));

        for (auto [r, c] : peces) {
            if (movido[r][c]) continue;           // ya procesado (se movió aquí)
            if (g.tipo[r][c] != PEZ) continue;   // podría haber sido comido

            auto vacias = g.vecinas_tipo(r, c, VACIO);
            if (vacias.empty()) {
                g.ent[r][c].edad++;
                continue;
            }

            // Elegir destino aleatorio
            std::uniform_int_distribution<int> dist(0, (int)vacias.size()-1);
            auto [nr, nc] = vacias[dist(rng)];

            int edad_anterior = g.ent[r][c].edad + 1;
            bool reproduced   = (edad_anterior >= cfg.fish_breed);

            // Mover al destino
            g.tipo[nr][nc] = PEZ;
            g.ent [nr][nc] = {PEZ, reproduced ? 0 : edad_anterior, 0};
            movido[nr][nc] = true;

            // Dejar cría o vaciar celda origen
            if (reproduced) {
                g.tipo[r][c] = PEZ;
                g.ent [r][c] = {PEZ, 0, 0};
            } else {
                g.tipo[r][c] = VACIO;
                g.ent [r][c] = {VACIO, 0, 0};
            }
        }
    }

    // ── Fase tiburones ────────────────────────────────────────────────────────
    {
        std::vector<std::pair<int,int>> tiburones;
        for (int r = 0; r < g.N; r++)
            for (int c = 0; c < g.M; c++)
                if (g.tipo[r][c] == TIBURON) tiburones.push_back({r, c});
        std::shuffle(tiburones.begin(), tiburones.end(), rng);

        std::vector<std::vector<bool>> movido(g.N, std::vector<bool>(g.M, false));

        for (auto [r, c] : tiburones) {
            if (movido[r][c]) continue;
            if (g.tipo[r][c] != TIBURON) continue;

            int nr = r, nc = c;
            bool comio = false;

            // Intentar comer
            auto con_pez = g.vecinas_tipo(r, c, PEZ);
            if (!con_pez.empty()) {
                std::uniform_int_distribution<int> dist(0, (int)con_pez.size()-1);
                auto [pr, pc] = con_pez[dist(rng)];
                nr = pr; nc = pc;
                comio = true;
                g.ent[r][c].energia = cfg.starve_time; // se restaura ANTES de mover
            } else {
                // Intentar moverse a vacío
                auto vacias = g.vecinas_tipo(r, c, VACIO);
                if (!vacias.empty()) {
                    std::uniform_int_distribution<int> dist(0, (int)vacias.size()-1);
                    auto [vr, vc] = vacias[dist(rng)];
                    nr = vr; nc = vc;
                }
                g.ent[r][c].energia--;
            }

            // Morir por hambre antes de moverse
            if (g.ent[r][c].energia <= 0) {
                g.tipo[r][c] = VACIO;
                g.ent [r][c] = {VACIO, 0, 0};
                continue;
            }

            int edad_anterior = g.ent[r][c].edad + 1;
            bool reproduced   = (edad_anterior >= cfg.shark_breed);
            int  nueva_energia = g.ent[r][c].energia;

            if (nr == r && nc == c) {
                // No pudo moverse
                g.ent[r][c].edad = edad_anterior;
                continue;
            }

            // Mover tiburón
            g.tipo[nr][nc] = TIBURON;
            g.ent [nr][nc] = {TIBURON, reproduced ? 0 : edad_anterior, nueva_energia};
            movido[nr][nc] = true;

            // Origen: cría o vacío
            if (reproduced) {
                g.tipo[r][c] = TIBURON;
                g.ent [r][c] = {TIBURON, 0, cfg.starve_time};
            } else {
                g.tipo[r][c] = VACIO;
                g.ent [r][c] = {VACIO, 0, 0};
            }
        }
    }
}

// ─── Contadores ───────────────────────────────────────────────────────────────
std::pair<int,int> contar(const Grilla& g) {
    int peces = 0, tiburones = 0;
    for (int r = 0; r < g.N; r++)
        for (int c = 0; c < g.M; c++) {
            if (g.tipo[r][c] == PEZ)     peces++;
            if (g.tipo[r][c] == TIBURON) tiburones++;
        }
    return {peces, tiburones};
}

// ─── Visualización en terminal ────────────────────────────────────────────────
void limpiar_pantalla() {
#ifdef _WIN32
    system("cls");
#else
    std::cout << "\033[2J\033[H";
#endif
}

void visualizar(const Grilla& g, int t, int peces, int tiburones) {
    // Colores ANSI
    const std::string RESET  = "\033[0m";
    const std::string CYAN   = "\033[96m";   // pez
    const std::string RED    = "\033[91m";   // tiburón
    const std::string DARK   = "\033[90m";   // vacío

    limpiar_pantalla();

    // Encabezado
    std::cout << "\033[1;37m╔══════════════════════════════════════╗\033[0m\n";
    std::cout << "\033[1;37m║        🌊  WA-TOR SIMULATION         ║\033[0m\n";
    std::cout << "\033[1;37m╚══════════════════════════════════════╝\033[0m\n";
    std::cout << "  Paso: \033[1;33m" << std::setw(4) << t << RESET
              << "   🐟 Peces: \033[96m" << std::setw(5) << peces << RESET
              << "   🦈 Tiburones: \033[91m" << std::setw(4) << tiburones << RESET << "\n\n";

    // Grilla (limitar visualización a 60x120 si es muy grande)
    int maxR = std::min(g.N, 30);
    int maxC = std::min(g.M, 60);

    for (int r = 0; r < maxR; r++) {
        std::cout << "  ";
        for (int c = 0; c < maxC; c++) {
            switch (g.tipo[r][c]) {
                case PEZ:    std::cout << CYAN << "●" << RESET; break;
                case TIBURON:std::cout << RED  << "▲" << RESET; break;
                default:     std::cout << DARK << "·" << RESET; break;
            }
        }
        std::cout << "\n";
    }
    if (g.N > 30 || g.M > 60)
        std::cout << "  \033[90m[Mostrando " << maxR << "x" << maxC << " de " << g.N << "x" << g.M << "]\033[0m\n";

    // Mini gráfico ASCII de población
    std::cout << "\n  \033[96m●\033[0m Peces   \033[91m▲\033[0m Tiburones   \033[90m·\033[0m Vacío\n";
}

// ─── Mini gráfico de barras ASCII ────────────────────────────────────────────
void grafico_ascii(const std::vector<int>& hist_peces,
                   const std::vector<int>& hist_tiburones) {
    if (hist_peces.empty()) return;
    int max_val = 1;
    for (int v : hist_peces)    max_val = std::max(max_val, v);
    for (int v : hist_tiburones)max_val = std::max(max_val, v);

    const int ALTO  = 10;
    const int ANCHO = std::min((int)hist_peces.size(), 80);
    int start = (int)hist_peces.size() - ANCHO;

    std::cout << "\n\033[1;37m  Historial de Población (últimos " << ANCHO << " pasos)\033[0m\n";
    for (int row = ALTO; row >= 1; row--) {
        std::cout << "  ";
        for (int i = start; i < (int)hist_peces.size(); i++) {
            double p = (double)hist_peces[i]     / max_val * ALTO;
            double s = (double)hist_tiburones[i] / max_val * ALTO;
            if (s >= row)      std::cout << "\033[91m█\033[0m";
            else if (p >= row) std::cout << "\033[96m█\033[0m";
            else               std::cout << "\033[90m░\033[0m";
        }
        std::cout << "\n";
    }
    std::cout << "  ";
    for (int i = 0; i < ANCHO; i++) std::cout << "─";
    std::cout << "\n";
}

// ─── Guardar CSV ──────────────────────────────────────────────────────────────
void guardar_csv(const std::vector<int>& hp, const std::vector<int>& ht,
                 const std::string& nombre = "wator_poblacion.csv") {
    std::ofstream f(nombre);
    f << "t,peces,tiburones\n";
    for (int i = 0; i < (int)hp.size(); i++)
        f << i+1 << "," << hp[i] << "," << ht[i] << "\n";
    std::cout << "\n  ✅ CSV guardado en: " << nombre << "\n";
}

// ─── Main ─────────────────────────────────────────────────────────────────────
int main() {
    Config cfg;

    // Menú de configuración interactivo
    std::cout << "\033[1;37m╔══════════════════════════════════════════╗\033[0m\n";
    std::cout << "\033[1;37m║       WA-TOR  —  Configuración           ║\033[0m\n";
    std::cout << "\033[1;37m╚══════════════════════════════════════════╝\033[0m\n";
    std::cout << "\n  Usar configuración por defecto? (s/n): ";
    char resp;
    std::cin >> resp;

    if (resp == 'n' || resp == 'N') {
        std::cout << "  Filas (N) [" << cfg.N << "]: "; std::cin >> cfg.N;
        std::cout << "  Columnas (M) [" << cfg.M << "]: "; std::cin >> cfg.M;
        std::cout << "  Peces iniciales [" << cfg.n_peces << "]: "; std::cin >> cfg.n_peces;
        std::cout << "  Tiburones iniciales [" << cfg.n_tiburones << "]: "; std::cin >> cfg.n_tiburones;
        std::cout << "  fish_breed (generaciones para reproducir pez) [" << cfg.fish_breed << "]: "; std::cin >> cfg.fish_breed;
        std::cout << "  shark_breed (generaciones para reproducir tiburón) [" << cfg.shark_breed << "]: "; std::cin >> cfg.shark_breed;
        std::cout << "  starve_time (energía tiburón) [" << cfg.starve_time << "]: "; std::cin >> cfg.starve_time;
        std::cout << "  Pasos de tiempo T [" << cfg.T << "]: "; std::cin >> cfg.T;
        std::cout << "  Visualizar en terminal? (1/0) [" << cfg.visualizar << "]: "; std::cin >> cfg.visualizar;
        if (cfg.visualizar) {
            std::cout << "  Delay entre frames (ms) [" << cfg.delay_ms << "]: "; std::cin >> cfg.delay_ms;
        }
        std::cout << "  Guardar CSV? (1/0) [" << cfg.guardar_csv << "]: "; std::cin >> cfg.guardar_csv;
    }

    // Validación mínima
    cfg.n_peces     = std::min(cfg.n_peces,     cfg.N*cfg.M - cfg.n_tiburones);
    cfg.n_tiburones = std::min(cfg.n_tiburones, cfg.N*cfg.M - cfg.n_peces);

    Grilla g(cfg.N, cfg.M);
    inicializar(g, cfg);

    std::vector<int> hist_peces, hist_tiburones;
    hist_peces.reserve(cfg.T);
    hist_tiburones.reserve(cfg.T);

    std::cout << "\n  Iniciando simulación...\n";
    std::this_thread::sleep_for(std::chrono::milliseconds(800));

    for (int t = 1; t <= cfg.T; t++) {
        paso(g, cfg);

        auto [np, nt] = contar(g);
        hist_peces.push_back(np);
        hist_tiburones.push_back(nt);

        if (cfg.visualizar) {
            visualizar(g, t, np, nt);
            if (t >= 5) grafico_ascii(hist_peces, hist_tiburones);
            std::this_thread::sleep_for(std::chrono::milliseconds(cfg.delay_ms));
        } else {
            // Progreso simple
            if (t % 50 == 0)
                std::cout << "  t=" << t << "  Peces=" << np << "  Tiburones=" << nt << "\n";
        }

        // Extinción total
        if (np == 0 && nt == 0) {
            std::cout << "\n  ⚠️  Extinción total en t=" << t << "\n";
            break;
        }
    }

    // Resumen final
    if (!cfg.visualizar) {
        std::cout << "\n";
        grafico_ascii(hist_peces, hist_tiburones);
    }

    auto [fp, ft] = contar(g);
    std::cout << "\n\033[1;37m  ─── Resumen Final ───\033[0m\n";
    std::cout << "  Peces finales:     \033[96m" << fp << "\033[0m\n";
    std::cout << "  Tiburones finales: \033[91m" << ft << "\033[0m\n";

    if (cfg.guardar_csv)
        guardar_csv(hist_peces, hist_tiburones);

    std::cout << "\n  Presiona Enter para salir...\n";
    std::cin.ignore(); std::cin.get();
    return 0;
}
