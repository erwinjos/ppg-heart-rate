import numpy as np
import matplotlib.pyplot as plt

hr = np.loadtxt('S1_hr.csv')
est = np.loadtxt('S1_estimates.csv')
n = len(est)
t = np.arange(n) * 2 / 60          # each window is 2 s apart, converted to minutes
mae = np.mean(np.abs(est - hr[:n]))

plt.style.use('dark_background')
fig, ax = plt.subplots(figsize=(12, 5), layout='constrained')
fig.patch.set_facecolor('#0d1117')
ax.set_facecolor('#0d1117')

ax.plot(t, hr[:n], color='white', linewidth=1.5, label='True HR (ECG)')
ax.scatter(t, est, color='#ff4d6d', s=4, alpha=0.6, label='My estimate (PPG)')

ax.set_title(f'Subject 1  ·  + motion removal  ·  MAE {mae:.1f} bpm',
             loc='left', fontsize=14, fontweight='bold')
ax.set_xlabel('Time (minutes)')
ax.set_ylabel('Heart rate (bpm)')
ax.grid(alpha=0.15)
ax.spines[['top', 'right']].set_visible(False)
ax.legend(frameon=False)

plt.savefig('motion_removed_hr.png', dpi=200, facecolor=fig.get_facecolor())
plt.show()