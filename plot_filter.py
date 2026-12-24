import numpy as np
import matplotlib.pyplot as plt

FS = 64  # samples per second

raw = np.loadtxt('S1_ppg.csv')
filtered = np.loadtxt('S1_filtered.csv')
hr = np.loadtxt('S1_hr.csv')

# Which 10 seconds to show
start_s, length_s = 60, 10
start, end = start_s * FS, (start_s + length_s) * FS
t = np.arange(end - start) / FS          # time axis in seconds

plt.style.use('dark_background')
fig, (top, bottom) = plt.subplots(2, 1, sharex=True, figsize=(11, 6), layout='constrained')
fig.patch.set_facecolor('#0d1117')

panels = [
    (top,    raw[start:end],      '#8b949e', 'Raw PPG'),
    (bottom, filtered[start:end], '#ff4d6d', 'Filtered PPG  ·  0.5–4 Hz band-pass'),
]

for ax, signal, color, title in panels:
    ax.set_facecolor('#0d1117')
    ax.plot(t, signal, color=color, linewidth=2)
    ax.fill_between(t, signal, 0, color=color, alpha=0.15)   # soft glow under the line
    ax.set_title(title, loc='left', fontsize=12)
    ax.grid(alpha=0.15)
    ax.spines[['top', 'right']].set_visible(False)

bottom.set_xlabel('Time (seconds)')
fig.suptitle(f'Subject 1  ·  wrist PPG  ·  true heart rate ≈ {hr[start_s // 2]:.0f} bpm',
             fontsize=14, fontweight='bold')

plt.savefig('filter_comparison.png', dpi=200, facecolor=fig.get_facecolor())
plt.show()