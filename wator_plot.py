"""
Wa-Tor Population Visualizer
Uso: python wator_plot.py [archivo.csv]
     Si no se indica archivo, busca 'wator_poblacion.csv' en el directorio actual.
"""

import sys
import os
import numpy as np
import pandas as pd
import matplotlib.pyplot as plt
import matplotlib.gridspec as gridspec
from matplotlib.patches import FancyArrowPatch
from scipy.signal import find_peaks

# ─── Configuración visual ─────────────────────────────────────────────────────
FISH_COLOR   = "#00d4ff"
SHARK_COLOR  = "#ff4444"
BG_COLOR     = "#0a0f1e"
PANEL_COLOR  = "#111827"
GRID_COLOR   = "#1e2a3a"
TEXT_COLOR   = "#e2e8f0"
ACCENT_COLOR = "#f59e0b"

plt.rcParams.update({
    "font.family":       "monospace",
    "text.color":        TEXT_COLOR,
    "axes.labelcolor":   TEXT_COLOR,
    "xtick.color":       TEXT_COLOR,
    "ytick.color":       TEXT_COLOR,
    "figure.facecolor":  BG_COLOR,
    "axes.facecolor":    PANEL_COLOR,
    "axes.edgecolor":    GRID_COLOR,
    "axes.grid":         True,
    "grid.color":        GRID_COLOR,
    "grid.linewidth":    0.6,
    "grid.alpha":        0.8,
})

# ─── Cargar datos ─────────────────────────────────────────────────────────────
csv_path = sys.argv[1] if len(sys.argv) > 1 else "wator_poblacion.csv"

if not os.path.exists(csv_path):
    print(f"[ERROR] No se encontró '{csv_path}'")
    print("        Ejecuta primero la simulación C++ con guardar_csv=1")
    sys.exit(1)

df = pd.read_csv(csv_path)
t        = df["t"].values
peces    = df["peces"].values
tiburones= df["tiburones"].values
T        = len(t)

print(f"  Datos cargados: {T} pasos de tiempo")
print(f"  Peces     — máx: {peces.max():5d}  mín: {peces.min():5d}  media: {peces.mean():.1f}")
print(f"  Tiburones — máx: {tiburones.max():5d}  mín: {tiburones.min():5d}  media: {tiburones.mean():.1f}")

# ─── Figura principal ─────────────────────────────────────────────────────────
fig = plt.figure(figsize=(16, 10), facecolor=BG_COLOR)
fig.suptitle("🌊  WA-TOR  —  Dinámica Poblacional (Lotka-Volterra Discreto)",
             fontsize=15, fontweight="bold", color=TEXT_COLOR, y=0.98)

gs = gridspec.GridSpec(3, 2, figure=fig,
                       hspace=0.45, wspace=0.35,
                       left=0.07, right=0.97, top=0.93, bottom=0.07)

# ── 1. Serie temporal principal ───────────────────────────────────────────────
ax1 = fig.add_subplot(gs[0, :])
ax1.set_title("Serie Temporal de Población", color=ACCENT_COLOR, fontsize=11, pad=8)

ax1.fill_between(t, peces,    alpha=0.15, color=FISH_COLOR)
ax1.fill_between(t, tiburones,alpha=0.15, color=SHARK_COLOR)
ax1.plot(t, peces,    color=FISH_COLOR,  lw=1.8, label="Peces 🐟")
ax1.plot(t, tiburones,color=SHARK_COLOR, lw=1.8, label="Tiburones 🦈")

# Marcar máximos y mínimos de peces
picos_p, _  = find_peaks(peces,    distance=5)
picos_t, _  = find_peaks(tiburones,distance=5)
valles_p, _ = find_peaks(-peces,   distance=5)

ax1.scatter(t[picos_p], peces[picos_p],    color=FISH_COLOR,  s=25, zorder=5, alpha=0.7)
ax1.scatter(t[picos_t], tiburones[picos_t],color=SHARK_COLOR, s=25, zorder=5, alpha=0.7)

ax1.set_xlabel("Paso de tiempo (t)")
ax1.set_ylabel("Número de individuos")
ax1.legend(loc="upper right", facecolor=PANEL_COLOR, edgecolor=GRID_COLOR,
           labelcolor=TEXT_COLOR, fontsize=10)
ax1.set_xlim(t[0], t[-1])

# ── 2. Diagrama de fase (espacio de estados) ──────────────────────────────────
ax2 = fig.add_subplot(gs[1, 0])
ax2.set_title("Diagrama de Fase", color=ACCENT_COLOR, fontsize=11, pad=8)

# Colorear por tiempo para mostrar la trayectoria
points  = np.array([peces, tiburones]).T.reshape(-1, 1, 2)
segments= np.concatenate([points[:-1], points[1:]], axis=1)

from matplotlib.collections import LineCollection
from matplotlib.cm import get_cmap

norm = plt.Normalize(t.min(), t.max())
lc   = LineCollection(segments, cmap="cool", norm=norm, linewidth=1.2, alpha=0.8)
lc.set_array(t[:-1])
ax2.add_collection(lc)

# Punto de inicio y fin
ax2.scatter(peces[0],  tiburones[0],  color=ACCENT_COLOR, s=60, zorder=6, label="Inicio", marker="o")
ax2.scatter(peces[-1], tiburones[-1], color="white",       s=60, zorder=6, label="Final",  marker="X")

cbar = fig.colorbar(lc, ax=ax2, pad=0.02)
cbar.set_label("Tiempo", color=TEXT_COLOR, fontsize=9)
cbar.ax.yaxis.set_tick_params(color=TEXT_COLOR)
plt.setp(cbar.ax.yaxis.get_ticklabels(), color=TEXT_COLOR, fontsize=8)

ax2.set_xlabel("Peces")
ax2.set_ylabel("Tiburones")
ax2.set_xlim(peces.min()*0.9,    peces.max()*1.05)
ax2.set_ylim(tiburones.min()*0.9, tiburones.max()*1.05)
ax2.legend(facecolor=PANEL_COLOR, edgecolor=GRID_COLOR, labelcolor=TEXT_COLOR, fontsize=9)

# ── 3. Análisis de desfase temporal ──────────────────────────────────────────
ax3 = fig.add_subplot(gs[1, 1])
ax3.set_title("Correlación Cruzada (Peces → Tiburones)", color=ACCENT_COLOR, fontsize=11, pad=8)

# Cross-correlation para detectar el retardo tiburón-pez
max_lag = min(100, T // 4)
lags    = np.arange(-max_lag, max_lag + 1)
p_norm  = (peces     - peces.mean())     / (peces.std()     + 1e-9)
s_norm  = (tiburones - tiburones.mean()) / (tiburones.std() + 1e-9)

corr = np.correlate(s_norm, p_norm, mode="full")
corr = corr[len(corr)//2 - max_lag : len(corr)//2 + max_lag + 1] / T

lag_opt = lags[np.argmax(corr)]

ax3.axvline(0,       color=GRID_COLOR,  lw=1, linestyle="--")
ax3.axvline(lag_opt, color=ACCENT_COLOR,lw=1.5, linestyle="--",
            label=f"Desfase óptimo: {lag_opt} pasos")
ax3.plot(lags, corr, color="#a78bfa", lw=1.8)
ax3.fill_between(lags, corr, alpha=0.15, color="#a78bfa")
ax3.set_xlabel("Lag (pasos)")
ax3.set_ylabel("Correlación")
ax3.legend(facecolor=PANEL_COLOR, edgecolor=GRID_COLOR, labelcolor=TEXT_COLOR, fontsize=9)

# ── 4. Histograma de poblaciones ──────────────────────────────────────────────
ax4 = fig.add_subplot(gs[2, 0])
ax4.set_title("Distribución de Población", color=ACCENT_COLOR, fontsize=11, pad=8)

bins = 30
ax4.hist(peces,    bins=bins, color=FISH_COLOR,  alpha=0.65, label="Peces",    edgecolor="none")
ax4.hist(tiburones,bins=bins, color=SHARK_COLOR, alpha=0.65, label="Tiburones",edgecolor="none")
ax4.axvline(peces.mean(),    color=FISH_COLOR,  lw=2, linestyle="--", alpha=0.9)
ax4.axvline(tiburones.mean(),color=SHARK_COLOR, lw=2, linestyle="--", alpha=0.9)
ax4.set_xlabel("Número de individuos")
ax4.set_ylabel("Frecuencia")
ax4.legend(facecolor=PANEL_COLOR, edgecolor=GRID_COLOR, labelcolor=TEXT_COLOR, fontsize=9)

# ── 5. Estadísticas resumidas (tabla) ─────────────────────────────────────────
ax5 = fig.add_subplot(gs[2, 1])
ax5.set_title("Estadísticas Globales", color=ACCENT_COLOR, fontsize=11, pad=8)
ax5.axis("off")

# Calcular período promedio de oscilación
periodo_p = np.diff(t[picos_p]).mean() if len(picos_p) > 1 else float("nan")
periodo_t = np.diff(t[picos_t]).mean() if len(picos_t) > 1 else float("nan")

stats = [
    ("", "Peces 🐟", "Tiburones 🦈"),
    ("Máximo",   f"{peces.max():,}",        f"{tiburones.max():,}"),
    ("Mínimo",   f"{peces.min():,}",        f"{tiburones.min():,}"),
    ("Media",    f"{peces.mean():.1f}",     f"{tiburones.mean():.1f}"),
    ("Std Dev",  f"{peces.std():.1f}",      f"{tiburones.std():.1f}"),
    ("Período ≈",f"{periodo_p:.1f} pasos",  f"{periodo_t:.1f} pasos"),
    ("Desfase",  f"—",                      f"{lag_opt:+d} pasos"),
]

for i, row in enumerate(stats):
    y_pos = 0.95 - i * 0.13
    header = (i == 0)
    color0 = ACCENT_COLOR if header else TEXT_COLOR
    ax5.text(0.02, y_pos, row[0], transform=ax5.transAxes,
             fontsize=9, color=color0, fontweight="bold" if header else "normal", va="top")
    ax5.text(0.38, y_pos, row[1], transform=ax5.transAxes,
             fontsize=9, color=FISH_COLOR  if not header else ACCENT_COLOR,
             fontweight="bold" if header else "normal", va="top")
    ax5.text(0.70, y_pos, row[2], transform=ax5.transAxes,
             fontsize=9, color=SHARK_COLOR if not header else ACCENT_COLOR,
             fontweight="bold" if header else "normal", va="top")

    # Línea separadora
    if i > 0:
        ax5.axhline(y_pos + 0.07, color=GRID_COLOR, lw=0.5, xmin=0.0, xmax=1.0)

# ─── Guardar y mostrar ────────────────────────────────────────────────────────
out_file = "wator_resultado.png"
plt.savefig(out_file, dpi=150, bbox_inches="tight", facecolor=BG_COLOR)
print(f"\n  ✅ Gráfico guardado en: {out_file}")
plt.show()
